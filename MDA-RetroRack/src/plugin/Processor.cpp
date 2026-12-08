#include "Processor.hpp"
#include "../ProjectLoopState.hpp"
#include "../ParameterText.hpp"
#include <algorithm>
#include <bit>
#include <bitset>
#include <chrono>
#include <thread>

namespace mda_rack::plugin {
namespace {
constexpr int wireId=0x3152444d;


std::uint32_t crc32(std::span<const std::uint8_t> bytes) noexcept {
    std::uint32_t crc=0xffffffff;
    for (auto byte:bytes) {
        crc^=byte;
        for (int bit=0;bit<8;++bit)
            crc=(crc>>1)^(0xedb88320u & (0u-(crc&1)));
    }
    return ~crc;
}

bool normalized(float value) noexcept { return std::isfinite(value)&&value>=0.f&&value<=1.f; }

juce::String parameterName(unsigned index) {
    if(index==masterIndex)return "Master Mix";
    if(index==trimIndex)return "Output Trim";
    if(index==bypassIndex)return "Host Bypass";
    const auto slot=(index-2)/controlsPerBank+1, knob=(index-2)%controlsPerBank;
    const auto prefix="Slot "+juce::String(slot)+" ";
    return prefix+(knob==controls?"Bypass":"P"+juce::String(knob+1));
}
}

class Processor::Parameter final : public juce::RangedAudioParameter {
    const unsigned lane;
    std::atomic<unsigned>& liveEpoch;
    ParameterBank& bank;
    mutable std::atomic<float> lastRead;
    const float initialValue;
    const juce::NormalisableRange<float> range;
public:
    Parameter(unsigned index,std::atomic<unsigned>& active,ParameterBank& storage,bool toggle)
        :RangedAudioParameter({"mda.v1."+juce::String(index),1},parameterName(index)),
         lane(index),liveEpoch(active),bank(storage),lastRead((index==masterIndex||index==trimIndex)?1.f:0.f),
         initialValue((index==masterIndex||index==trimIndex)?1.f:0.f), range(0.f,1.f,toggle?1.f:0.f) {}
    float getValue() const override {
        float v=0;
        if(bank.readLane(lane,v,32)){lastRead.store(v,std::memory_order_relaxed);return v;}
        // JUCE's scalar getter has no failure result. Only the presentation
        // path may fall back; DSP, recall and saving read coherent banks.
        return lastRead.load(std::memory_order_relaxed);
    }
    bool isDiscrete() const override { return range.interval>0.f; }
    bool isBoolean() const override { return isDiscrete(); }
    float getDefaultValue() const override { return initialValue; }
    const juce::NormalisableRange<float>& getNormalisableRange() const override { return range; }
    juce::String getText(float v,int n) const override {
        const auto text=range.interval>0.f?(v>=.5f?juce::String("On"):juce::String("Off"))
                                          :juce::String(v*100.f,1)+"%";
        return n>0?text.substring(0,n):text;
    }
    float getValueForText(const juce::String& text) const override {
        if(range.interval>0.f){
            const auto v=text.trim();
            if(v.equalsIgnoreCase("On")||v=="1")return 1.f;
            if(v.equalsIgnoreCase("Off")||v=="0")return 0.f;
            return getValue();
        }
        const auto parsed=parameter_text::percent(text.toStdString());
        return parsed?static_cast<float>(*parsed*.01):getValue();
    }
    bool setTagged(float v,unsigned tag,bool* modified=nullptr) noexcept {
        if(!normalized(v)||liveEpoch.load(std::memory_order_acquire)!=tag)return false;
        if(range.interval>0.f)v=v>=.5f?1.f:0.f;
        return bank.set(tag,lane,v,32,modified)==ParameterBank::Result::committed;
    }
    void setValue(float v) override { setTagged(v,liveEpoch.load(std::memory_order_acquire)); }

};

struct Processor::Instance {
    RowInfo info;
    std::unique_ptr<BeatBoxCapture> beatBoxCapture;
    RackKernel dsp;
    const unsigned parameterCount;
    const float preparedRate;
    std::atomic<bool> fault{};
    voc_seed::Mirror vocMirror;
    std::atomic<bool> appliedSetterHistory{false};
    std::array<std::atomic<float>,26> bands{};
    voc_seed::Controls vocControls() const noexcept {
        voc_seed::Controls p{};
        std::copy_n(dsp.p.begin(),p.size(),p.begin());return p;
    }
    void publishVocSeed() noexcept {
        if(info.type==Fx::VocInput)vocMirror.publish(vocControls(),dsp.configurationSeed());
        if(setter_history::applies(static_cast<unsigned>(info.type)))appliedSetterHistory.store(dsp.setterHistory(),std::memory_order_release);
    }
    float appliedBypass{};
    struct BypassSmoother : juce::SmoothedValue<float> {
        std::size_t remaining() const noexcept {return static_cast<std::size_t>(this->countdown);}
    } wet;

    Instance(Fx type,unsigned bank,float rate)
        :info{type,bank,{}},dsp(type),parameterCount(static_cast<unsigned>(dsp.count())),preparedRate(rate) {
        if(!dsp.prepare(rate))throw std::bad_alloc{};
        if(auto* box=dsp.beatBox()){
            beatBoxCapture=std::make_unique<BeatBoxCapture>();
            box->attachCapture(*beatBoxCapture);
        }
        info.defaults=dsp.p;
        wet.reset(rate,.005);
        wet.setCurrentAndTargetValue(1.f);
    }
};

struct Processor::Graph {
    std::array<std::shared_ptr<Instance>,banks> nodes{};
    std::bitset<banks> reserved;
    std::size_t count{};
    unsigned epoch{1};
    float initialMaster=1.f,initialTrim=1.f;
    bool initialBypass=false;
};

static_assert(std::atomic<std::uint64_t>::is_always_lock_free);
static_assert(std::atomic<void*>::is_always_lock_free);

Processor::Processor()
    :AudioProcessor(BusesProperties().withInput("Input",juce::AudioChannelSet::stereo(),true)
                                     .withOutput("Output",juce::AudioChannelSet::stereo(),true)) {
    for(unsigned i=0;i<parameters.size();++i) {
        const bool toggle=i==bypassIndex||(i>=2&&(i-2)%controlsPerBank==controls);
        auto parameter=std::make_unique<Parameter>(i,epoch,parameterBank,toggle);
        parameters[i]=parameter.get();
        addParameter(parameter.release());
    }
    current=displayed=new Graph;
    master.setCurrentAndTargetValue(1.f);
    trim.setCurrentAndTargetValue(1.f);
}

Processor::~Processor() {
    delete pending.exchange(nullptr);
    collect();
    delete current;
}

void Processor::collect() noexcept {
    auto read=retireRead.load(std::memory_order_relaxed);
    const auto end=retireWrite.load(std::memory_order_acquire);
    while(read!=end) delete retired[read++%retired.size()];
    retireRead.store(read,std::memory_order_release);
}

void Processor::publish(std::unique_ptr<Graph> replacement) noexcept {
    collect();
    displayed=replacement.release();
    delete pending.exchange(displayed,std::memory_order_acq_rel);
    revision.fetch_add(1,std::memory_order_release);
}

void Processor::adopt() noexcept {
    auto write=retireWrite.load(std::memory_order_relaxed);
    if(write-retireRead.load(std::memory_order_acquire)==retired.size())
        return;
    if(auto* incoming=pending.exchange(nullptr,std::memory_order_acq_rel)) {
        retired[write%retired.size()]=current;
        if(incoming->epoch!=current->epoch){
            activeMaster=incoming->initialMaster;
            // A new project must not inherit the previous project's mix ramp.
            master.setCurrentAndTargetValue(activeMaster);
            activeTrim=incoming->initialTrim;
            trim.setCurrentAndTargetValue(output_trim::gain(activeTrim));
            activeBypass=incoming->initialBypass;
        }
        current=incoming;
        retireWrite.store(write+1,std::memory_order_release);
    }
}

bool Processor::isBusesLayoutSupported(const BusesLayout& layout) const {
    return layout.getMainInputChannelSet()==juce::AudioChannelSet::stereo()
        && layout.getMainOutputChannelSet()==juce::AudioChannelSet::stereo();
}

juce::AudioProcessorParameter* Processor::getBypassParameter() const { return parameters[bypassIndex]; }
juce::RangedAudioParameter& Processor::parameter(unsigned index) noexcept { return *parameters[index]; }

void Processor::prepareToPlay(double rate,int) {
    prepared.store(false,std::memory_order_release);
    if(!std::isfinite(rate)||rate<44100.||rate>96000.)return;
    std::scoped_lock lock(control);
    try {
        ParameterBank::State state;
        if(!parameterBank.snapshot(state,32)||state.epoch!=displayed->epoch||
           !rebuildState(static_cast<float>(rate),state.values))return;
        master.reset(rate,.005);
        trim.reset(rate,.005);
        activeTrim=state.values[trimIndex];
        trim.setCurrentAndTargetValue(output_trim::gain(activeTrim));
        activeMaster=state.values[masterIndex];
        activeBypass=state.values[bypassIndex]>=.5f;
        master.setCurrentAndTargetValue(activeMaster);
        prepared.store(true,std::memory_order_release);
    } catch (const std::bad_alloc&) {}
}

bool Processor::rebuildState(float rate,const std::array<float,parameterCount>& values) {
    auto replacement=std::make_unique<Graph>(*displayed);
    for(std::size_t i=0;i<replacement->count;++i) {
        const auto& row=displayed->nodes[i]->info;
        // The VST3 lifecycle owns audio exclusively here. Recorded content
        // belongs to the project, not to an activation cycle.
        if(row.type==Fx::Looplex&&rate==displayed->nodes[i]->preparedRate)continue;
        auto instance=std::make_shared<Instance>(row.type,row.bank,rate);
        for(unsigned k=0;k<instance->dsp.count();++k) {
            const auto v=values[parameterIndex(row.bank,k)];
            if(v!=instance->dsp.p[k])instance->dsp.set(k,v);
        }
        if(setter_history::applies(static_cast<unsigned>(row.type))){
            if(displayed->nodes[i]->appliedSetterHistory.load(std::memory_order_acquire)&&
               !instance->dsp.restoreSetterHistory())return false;
            instance->publishVocSeed();
        }
        instance->appliedBypass=values[parameterIndex(row.bank,controls)];
        instance->wet.setCurrentAndTargetValue(1.f-instance->appliedBypass);
        instance->dsp.finishRecall();
        if(row.type==Fx::VocInput){
            float seed{};
            if(!displayed->nodes[i]->vocMirror.saved(instance->vocControls(),seed)||
               !instance->dsp.restoreConfigurationSeed(seed))return false;
            instance->publishVocSeed();
        }
        // Lifecycle is quiescent. Stage the migrated PCM before publication;
        // never discard the previous graph on a failed conversion.
        if(auto* loop=instance->dsp.looplex()){
            auto* previous=displayed->nodes[i]->dsp.looplex();
            if(!previous||!project_loops::migrateQuiescent(*previous,*loop))return false;
        }
        if(auto* box=instance->dsp.beatBox()){
            auto* previous=displayed->nodes[i]->dsp.beatBox();
            if(!previous)return false;
            if(rate==displayed->nodes[i]->preparedRate){
                if(!box->copyKitFrom(*previous))return false;
            }else if(!beatbox_rate::restoreAtRate(previous->kit(),*box)){
                return false;
            }
        }
        replacement->nodes[i]=std::move(instance);
    }
    // Do not touch the retained instances until all new allocations succeed.
    for(std::size_t i=0;i<replacement->count;++i)
        if(replacement->nodes[i]==displayed->nodes[i])
            if(auto* loop=replacement->nodes[i]->dsp.looplex()){
                loop->restartPlayback();
                auto& node=*replacement->nodes[i];
                node.appliedBypass=values[parameterIndex(node.info.bank,controls)];
                node.wet.setCurrentAndTargetValue(1.f-node.appliedBypass);
                node.fault.store(false,std::memory_order_relaxed);
            }
    sampleRate=rate;
    // A recall followed by stopped edits and activation must adopt the
    // coherent activation snapshot, not the earlier recall's mix.
    replacement->initialMaster=values[masterIndex];
    replacement->initialTrim=values[trimIndex];
    replacement->initialBypass=values[bypassIndex]>=.5f;
    publish(std::move(replacement));
    return true;
}

bool Processor::captureSaveValues(bool requireIdle) noexcept {
    ParameterBank::State state;
    auto read=[&]{return parameterBank.snapshot(state,32)&&state.epoch==epoch.load(std::memory_order_acquire);};
    // Ordinary parameter-only projects can save any immutable published bank.
    // DSP-owned recordings/history still require the audio boundary.
    if(!(requireIdle?hostParameterGroup.stable(read):read()))return false;
    std::array<float,banks> seeds{};seeds.fill(-1.f);
    for(const auto& owner:saveOwners)if(owner&&owner->info.type==Fx::VocInput){
        const auto bank=owner->info.bank;
        voc_seed::Controls desired{};
        std::copy_n(state.values.begin()+parameterIndex(bank,0),desired.size(),desired.begin());
        if(!owner->vocMirror.saved(desired,seeds[bank]))return false;
    }
    std::bitset<banks> histories;
    for(const auto& owner:saveOwners)if(owner&&setter_history::applies(static_cast<unsigned>(owner->info.type))){
        const auto bank=owner->info.bank;
        const auto desired=std::span(state.values).subspan(parameterIndex(bank,0),5);
        // Non-default controls already reconstruct the setter branch.
        // Persist an extra bit only when the history is otherwise ambiguous.
        histories[bank]=setter_history::defaultValues(static_cast<unsigned>(owner->info.type),desired)
            &&owner->appliedSetterHistory.load(std::memory_order_acquire);
    }
    saveHistory=histories;saveSeeds=seeds;saveValues=state.values;return true;
}

void Processor::serviceProjectCapture() noexcept {
    saveCapture.service([this]() noexcept {
        // Published with the mailbox ready phase, not accessed by the
        // control reader before that acquire. Abandoned writes stay owned.
        saveValuesValid=captureSaveValues();
    });
}

void Processor::render(juce::AudioBuffer<float>& buffer,bool forcedBypass) noexcept {
    // Includes bypass/zero-frame callbacks and all ordinary returns. Capture
    // runs only at a boundary, after DSP changes made by this callback.
    audioEpoch.begin();
    struct OnReturn {Processor& p; ~OnReturn(){p.serviceProjectCapture();p.audioEpoch.end();}} captureOnReturn{*this};
    adopt();
    if(buffer.getNumChannels()!=2) { buffer.clear(); return; }
    ParameterBank::State state;
    const bool coherent=parameterBank.snapshot(state,8)&&state.epoch==current->epoch;
    // A rare bounded read conflict retains already-applied DSP controls,
    // rather than sampling a mixed parameter bank or dropping audio.
    renderSegment(buffer,forcedBypass,0,static_cast<std::size_t>(buffer.getNumSamples()),coherent?&state.values:nullptr);
    measureOutput(buffer);
}

void Processor::measureOutput(const juce::AudioBuffer<float>& buffer) noexcept {
    if(buffer.getNumChannels()!=2||buffer.getNumSamples()<=0)return;
    const auto n=static_cast<std::size_t>(buffer.getNumSamples());
    outputPeak.observe({buffer.getReadPointer(0),n},{buffer.getReadPointer(1),n});
}

Processor::HostBlock::HostBlock(Processor& processor,int n) noexcept
    :p(processor),group(p.hostParameterGroup.begin()),frames(n) {
    if(!group)return;
    p.audioEpoch.begin();
    p.adopt();
    tag=p.current->epoch;
    if(!current()||!p.hostPlan.begin(n))return;
    ParameterBank::State state;
    if(!p.parameterBank.snapshot(state,8)||state.epoch!=tag)return;
    initial=state.values;
    for(unsigned i=0;i<parameterCount;++i)discrete.set(i,p.parameters[i]->isDiscrete());
    valid=current();
}

Processor::HostBlock::~HostBlock(){
    if(group){
        group.finish();
        p.serviceProjectCapture();
        p.audioEpoch.end();
    }
}

bool Processor::HostBlock::current() const noexcept {
    return p.epoch.load(std::memory_order_acquire)==tag;
}

bool Processor::HostBlock::addQueue(unsigned lane,automation::QueueReader reader,int points) noexcept {
    if(!valid||!current()||lane>=parameterCount)return valid=false;
    valid=p.hostPlan.add(lane,reader,points,initial[lane],discrete.test(lane))&&current();
    return valid;
}

bool Processor::HostBlock::run(juce::AudioBuffer<float>* buffer){
    if(!valid||(buffer&&(buffer->getNumChannels()!=2||buffer->getNumSamples()!=frames)))return false;
    valid=false;
    const juce::ScopedNoDenormals noDenormals;
    std::array<automation::StageLanes,banks+2> stages{};
    std::size_t stageCount=0;
    const bool renderAudio=buffer&&p.prepared.load(std::memory_order_acquire);
    if(renderAudio){
        for(std::size_t i=0;i<p.current->count;++i){
            const auto& node=*p.current->nodes[i];
            stages[stageCount++]={{{parameterIndex(node.info.bank,0),node.parameterCount},
                                    {parameterIndex(node.info.bank,controls),1}}};
        }
        stages[stageCount++]={{{masterIndex,1},{0,0}}};
        stages[stageCount++]={{{trimIndex,1},{0,0}}};
    }
    const bool success=automation::executeStages(p.hostPlan,frames,int(p.dry[0].size()),initial,discrete,bypassIndex,
        std::span(stages).first(stageCount),[this]{return current();},
        [this,buffer,renderAudio](int first,int count,bool bypassed){
            if(!buffer)return true;
            for(unsigned channel=0;channel<2;++channel){
                auto* samples=buffer->getWritePointer(int(channel))+first;
                for(int i=0;i<count;++i)if(!std::isfinite(samples[i]))samples[i]=0.f;
                if(renderAudio&&!bypassed)std::copy_n(samples,count,p.dry[channel].begin());
            }
            if(renderAudio)p.activeBypass=bypassed;
            return current();
        },
        [this,buffer](std::size_t stage,int chunk,int at,int count,const auto& values){
            auto l=std::span(buffer->getWritePointer(0)+at,std::size_t(count));
            auto r=std::span(buffer->getWritePointer(1)+at,std::size_t(count));
            if(stage<p.current->count){
                auto& node=*p.current->nodes[stage];
                bool changed=false;
                for(unsigned k=0;k<node.parameterCount;++k){
                    const auto next=values[parameterIndex(node.info.bank,k)];
                    if(next!=node.dsp.p[k]){node.dsp.set(k,next);changed=true;}
                }
                if(changed)node.publishVocSeed();
                node.appliedBypass=values[parameterIndex(node.info.bank,controls)];
                node.wet.setTargetValue(1.f-node.appliedBypass);
                p.renderEffect(node,l,r);
            }else if(stage==p.current->count){
                p.activeMaster=values[masterIndex];
                p.master.setTargetValue(p.activeMaster);
                p.renderMasterMix(l,r,std::size_t(at-chunk));
            }else{
                p.activeTrim=values[trimIndex];
                p.trim.setTargetValue(output_trim::gain(p.activeTrim));
                p.renderOutputTrim(l,r);
            }
            return current();
        },
        // VST3 automation is inbound. The wrapper suppresses its echo via
        // inParameterChangedCallback, and the editor reads the published bank.
        // JUCE's listener notification takes a blocking lock shared with GUI
        // gestures and host performEdit. Do not call it from the audio thread.
        [this](const auto&,const auto&){return current();},
        [this](const auto& values,const auto& queued){
            // One publication before any DSP work, after complete preflight.
            // Independent edits after this linearization point win normally.
            return queued.none()||p.parameterBank.group(tag,values,queued,8)==ParameterBank::Result::committed;
        });
    if(success&&buffer)p.measureOutput(*buffer);
    return success;
}

void Processor::renderSegment(juce::AudioBuffer<float>& buffer,bool forcedBypass,std::size_t firstFrame,std::size_t frames,
                              const std::array<float,parameterCount>* values) noexcept {
    const juce::ScopedNoDenormals noDenormals;
    const auto read=[&](unsigned index,float fallback){
        return values?(*values)[index]:fallback;
    };
    if(frames==0)return;
    for(unsigned channel=0;channel<2;++channel) {
        auto* samples=buffer.getWritePointer(int(channel))+firstFrame;
        for(std::size_t i=0;i<frames;++i)if(!std::isfinite(samples[i]))samples[i]=0.f;
    }
    if(!prepared.load(std::memory_order_acquire))return;

    activeMaster=read(masterIndex,activeMaster);
    activeBypass=read(bypassIndex,activeBypass?1.f:0.f)>=.5f;
    if(forcedBypass||activeBypass)return;
    master.setTargetValue(activeMaster);
    activeTrim=read(trimIndex,activeTrim);
    trim.setTargetValue(output_trim::gain(activeTrim));

    for(std::size_t position=0;position<current->count;++position) {
        auto& instance=*current->nodes[position];
        bool changed=false;
        for(unsigned k=0;k<instance.dsp.count();++k) {
            const auto old=instance.dsp.p[k];
            const auto next=read(parameterIndex(instance.info.bank,k),old);
            if(next!=old){instance.dsp.set(k,next);changed=true;}
        }
        if(changed)instance.publishVocSeed();
        instance.appliedBypass=read(parameterIndex(instance.info.bank,controls),instance.appliedBypass);
        instance.wet.setTargetValue(1.f-instance.appliedBypass);
    }
    for(std::size_t first=0;first<frames;) {
        const auto n=std::min(dry[0].size(),frames-first);
        auto l=std::span(buffer.getWritePointer(0)+firstFrame+first,n);
        auto r=std::span(buffer.getWritePointer(1)+firstFrame+first,n);
        std::copy(l.begin(),l.end(),dry[0].begin());
        std::copy(r.begin(),r.end(),dry[1].begin());

        for(std::size_t position=0;position<current->count;++position)
            renderEffect(*current->nodes[position],l,r);
        renderMasterMix(l,r,0);
        renderOutputTrim(l,r);
        first+=n;
    }
}

void Processor::renderEffect(Instance& instance,std::span<float> l,std::span<float> r) noexcept {
    if(instance.fault.load(std::memory_order_relaxed))return;
    const auto n=instance.wet.getTargetValue()==0.f
        ?std::min(l.size(),instance.wet.remaining()):l.size();
    if(n==0)return;
    // Freeze DSP at the exact end of the fade, not at a host block boundary.
    l=l.first(n);r=r.first(n);
    auto a=std::span(scratch[0]).first(n), b=std::span(scratch[1]).first(n);
    const auto good=instance.dsp.process(l,r,a,b) && instance.dsp.finite()
                 && std::all_of(a.begin(),a.end(),[](float v){return std::isfinite(v);})
                 && std::all_of(b.begin(),b.end(),[](float v){return std::isfinite(v);});
    if(!good) {
        instance.fault.store(true,std::memory_order_relaxed);
        return;
    }
    if(const auto* values=instance.dsp.spectrum())
        for(unsigned channel=0;channel<2;++channel)
            for(unsigned band=0;band<13;++band)
                instance.bands[channel*13+band].store(values->channels[channel].bands[band],std::memory_order_relaxed);
    for(std::size_t i=0;i<n;++i) {
        const auto wet=instance.wet.getNextValue();
        if(wet==1.f) { l[i]=a[i]; r[i]=b[i]; }
        else if(wet!=0.f) {
            l[i]=std::lerp(l[i],a[i],wet);
            r[i]=std::lerp(r[i],b[i],wet);
        }
    }

}

void Processor::renderMasterMix(std::span<float> l,std::span<float> r,std::size_t dryOffset) noexcept {
    const auto n=l.size();
    for(std::size_t i=0;i<n;++i) {
        const auto wet=master.getNextValue();
        if(wet==0.f) { l[i]=dry[0][dryOffset+i]; r[i]=dry[1][dryOffset+i]; }
        else if(wet!=1.f) {
            l[i]=std::lerp(dry[0][dryOffset+i],l[i],wet);
            r[i]=std::lerp(dry[1][dryOffset+i],r[i],wet);
        }
    }
}

void Processor::renderOutputTrim(std::span<float> l,std::span<float> r) noexcept {
    if(trim.getCurrentValue()==1.f&&!trim.isSmoothing())return;
    for(std::size_t i=0;i<l.size();++i){
        const auto g=trim.getNextValue();
        if(g==0.f)l[i]=r[i]=0.f;
        else if(g!=1.f){l[i]*=g;r[i]*=g;}
    }
}

bool Processor::add(Fx type,unsigned expected) {
    {
        std::scoped_lock lock(control);
        if(!describe(type)||displayed->epoch!=expected||displayed->count>=banks)return false;
        unsigned bank=0;
        while(bank<banks&&displayed->reserved[bank])++bank;
        if(bank==banks)return false;
        try {
            auto next=std::make_unique<Graph>(*displayed);
            auto instance=std::make_shared<Instance>(type,bank,sampleRate);
            std::array<float,parameterCount> values{};
            std::bitset<parameterCount> lanes;
            for(unsigned k=0;k<controlsPerBank;++k){
                const auto index=parameterIndex(bank,k);lanes.set(index);
                if(k<controls)values[index]=instance->info.defaults[k];
            }
            if(parameterBank.group(next->epoch,values,lanes,32)!=ParameterBank::Result::committed)return false;
            next->nodes[next->count++]=std::move(instance);
            next->reserved.set(bank);
            publish(std::move(next));
        } catch(const std::bad_alloc&) { return false; }
    }
    updateHostDisplay(ChangeDetails{}.withNonParameterStateChanged(true).withParameterInfoChanged(true));
    return true;
}

bool Processor::remove(unsigned bank,unsigned expected) {
    {
        std::scoped_lock lock(control);
        if(displayed->epoch!=expected)return false;
        auto i=std::size_t{};
        for(;i<displayed->count;++i)if(displayed->nodes[i]->info.bank==bank)break;
        if(i==displayed->count)return false;
        auto next=std::unique_ptr<Graph>(new(std::nothrow) Graph(*displayed));
        if(!next)return false;
        while(i+1<next->count) {next->nodes[i]=std::move(next->nodes[i+1]);++i;}
        next->nodes[--next->count].reset();
        publish(std::move(next));
    }
    updateHostDisplay(ChangeDetails{}.withNonParameterStateChanged(true));
    return true;
}

bool Processor::move(unsigned bank,int direction,unsigned expected) {
    {
        std::scoped_lock lock(control);
        if(displayed->epoch!=expected||(direction!=-1&&direction!=1))return false;
        int i=0, count=static_cast<int>(displayed->count);
        for(;i<count;++i)if(displayed->nodes[static_cast<std::size_t>(i)]->info.bank==bank)break;
        if(i==count||i+direction<0||i+direction>=count)return false;
        auto next=std::unique_ptr<Graph>(new(std::nothrow) Graph(*displayed));
        if(!next)return false;
        std::swap(next->nodes[static_cast<std::size_t>(i)],next->nodes[static_cast<std::size_t>(i+direction)]);
        publish(std::move(next));
    }
    updateHostDisplay(ChangeDetails{}.withNonParameterStateChanged(true));
    return true;
}

bool Processor::moveTo(unsigned bank,unsigned targetBank,unsigned expected,unsigned expectedRevision) {
    {
        std::scoped_lock lock(control);
        if(displayed->epoch!=expected||revision.load()!=expectedRevision)return false;
        const auto count=displayed->count;
        std::size_t from=count,to=count;
        for(std::size_t i=0;i<count;++i){
            if(displayed->nodes[i]->info.bank==bank)from=i;
            if(displayed->nodes[i]->info.bank==targetBank)to=i;
        }
        if(from==count||to==count)return false;
        if(from==to)return true;
        auto next=std::unique_ptr<Graph>(new(std::nothrow) Graph(*displayed));
        if(!next)return false;
        auto begin=next->nodes.begin();
        if(from<to)std::rotate(begin+from,begin+from+1,begin+to+1);
        else std::rotate(begin+to,begin+from,begin+from+1);
        publish(std::move(next));
    }
    updateHostDisplay(ChangeDetails{}.withNonParameterStateChanged(true));
    return true;
}

View Processor::view() {
    std::scoped_lock lock(control);
    collect();
    View result{{},displayed->count,revision.load(),displayed->epoch,width.load()};
    for(std::size_t i=0;i<result.count;++i)result.rows[i]=displayed->nodes[i]->info;
    return result;
}

bool Processor::copyParameterValues(std::array<float,parameterCount>& values) noexcept {
    ParameterBank::State state;
    if(!parameterBank.snapshot(state,32)||state.epoch!=parameterEpoch())return false;
    values=state.values;return true;
}

bool Processor::editParameter(unsigned index,unsigned expected,float value) noexcept {
    if(!normalized(value)||index>=parameters.size()||epoch.load()!=expected)return false;
    auto& p=*parameters[index];
    if(!p.setTagged(value,expected))return false;
    if(epoch.load(std::memory_order_acquire)!=expected)return false;
    p.sendValueChangedMessageToListeners(p.getValue());
    return true;
}

bool Processor::captureEffectPreset(Fx type,unsigned bank,unsigned expected,effect_preset::Values& out) {
    std::scoped_lock lock(control);
    if(displayed->epoch!=expected||bank>=banks)return false;
    for(std::size_t i=0;i<displayed->count;++i){
        const auto& row=displayed->nodes[i]->info;
        if(row.bank!=bank||row.type!=type)continue;
        ParameterBank::State state;
        if(!parameterBank.snapshot(state,32)||state.epoch!=expected)return false;
        out={};
        for(unsigned k=0;k<controls;++k)if(effect_preset::lane(type,k))out[k]=state.values[parameterIndex(bank,k)];
        return effect_preset::valid(type,out);
    }
    return false;
}

bool Processor::applyEffectPreset(Fx type,unsigned bank,unsigned expected,const effect_preset::Values& preset) {
    if(bank>=banks||!effect_preset::valid(type,preset))return false;
    std::array<float,parameterCount> values{};
    std::bitset<parameterCount> lanes;
    for(unsigned k=0;k<controls;++k)if(effect_preset::lane(type,k)){
        const auto index=parameterIndex(bank,k);
        values[index]=preset[k];lanes.set(index);
    }
    bool committed=false;
    // Listener callbacks are outside graph control lock.
    // Validate before issuing host gestures; revalidate after callbacks.
    effect_preset::Values before{};
    if(!captureEffectPreset(type,bank,expected,before))return false;
    for(unsigned k=0;k<controls;++k)if(lanes[parameterIndex(bank,k)])parameters[parameterIndex(bank,k)]->beginChangeGesture();
    {
        std::scoped_lock lock(control);
        if(displayed->epoch==expected)
            for(std::size_t i=0;i<displayed->count;++i){
                const auto& row=displayed->nodes[i]->info;
                if(row.bank==bank&&row.type==type){
                    committed=parameterBank.group(expected,values,lanes,32)==ParameterBank::Result::committed;
                    break;
                }
            }
    }
    for(unsigned k=0;k<controls;++k)if(lanes[parameterIndex(bank,k)]){
        auto& p=*parameters[parameterIndex(bank,k)];
        if(committed&&parameterEpoch()==expected)p.sendValueChangedMessageToListeners(p.getValue());
        p.endChangeGesture();
    }
    return committed;
}

bool Processor::setSizeFromEditor(int value,unsigned expected) noexcept {
    std::scoped_lock lock(control);
    if(epoch.load()!=expected||value<minWidth||value>maxWidth)return false;
    width.store(value);
    return true;
}

bool Processor::failed(unsigned bank) {
    std::scoped_lock lock(control);
    for(std::size_t i=0;i<displayed->count;++i)
        if(displayed->nodes[i]->info.bank==bank)return displayed->nodes[i]->fault.load();
    return false;
}

std::array<float,26> Processor::meter(unsigned bank) {
    std::scoped_lock lock(control);
    std::array<float,26> reading{};
    for(std::size_t i=0;i<displayed->count;++i) {
        const auto& node=*displayed->nodes[i];
        if(node.info.bank==bank&&node.info.type==Fx::SpecMeter)
            for(unsigned bin=0;bin<reading.size();++bin)reading[bin]=node.bands[bin].load();
    }
    return reading;
}

bool Processor::saveProjectState(juce::MemoryBlock& state) {
    // Reject reentrant mid-group saves before waiting for a control owner.
    if(hostParameterGroup.ownedByCurrentThread())return false;
    std::scoped_lock lock(control);
    collect();
    if(!saveCapture.idle())return false;
    saveValuesValid=false;
    saveOwners.fill(nullptr);
    // Keep owners alive even if the control request is cancelled while audio
    // is acknowledging it. Destruction happens only on the control owner.
    struct Cleanup {
        Processor& p;
        ~Cleanup(){p.saveCapture.cancel();if(p.saveCapture.idle())p.saveOwners.fill(nullptr);}
    } cleanup{*this};
    std::array<project_loops::Entry,banks> rows{};
    std::size_t loopCount=0;
    bool hasVoc=false,hasHistoryOwner=false;
    bool idleCopy=false;
    uint64_t idleEpoch=0;
    for(std::size_t i=0;i<displayed->count;++i){
        auto& node=*displayed->nodes[i];
        auto* loop=node.dsp.looplex();
        auto* box=node.beatBoxCapture.get();
        const bool voc=node.info.type==Fx::VocInput;
        const bool history=setter_history::applies(static_cast<unsigned>(node.info.type));
        if(loop||box||voc||history)saveOwners[node.info.bank]=displayed->nodes[i];
        hasVoc|=voc;hasHistoryOwner|=history;
        if(loop||box)rows[loopCount++]={node.info.bank,loop,box};
    }
    if(loopCount||hasVoc||hasHistoryOwner){
        if(!saveCapture.begin(std::span(rows).first(loopCount),hasVoc||hasHistoryOwner))return false;
        // An inactive VST3 lifecycle has no DSP rendering owner. Active hosts
        // must service at a real callback boundary; no audio lock or waiting.
        if(!prepared.load(std::memory_order_acquire))serviceProjectCapture();
        else {
            const auto deadline=std::chrono::steady_clock::now()+std::chrono::milliseconds(250);
            while(saveCapture.waiting()&&std::chrono::steady_clock::now()<deadline)
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        if(!saveCapture.ready()){
            // A host can remain active while transport is stopped and no
            // process callbacks arrive. Cancel the mailbox and attempt an
            // atomic, optimistic copy. Reject if a callback overlaps it.
            saveCapture.cancel();
            if(!saveCapture.idle())return false;
            idleEpoch=audioEpoch.read();
            if(idleEpoch&1)return false;
            idleCopy=true;
            if(!captureSaveValues())return false;
        }else if(!saveValuesValid)return false;
    }else{
        if(!captureSaveValues(false))return false;
    }
    static_assert(banks==project_pcm::banks&&2+4*controlsPerBank==project_pcm::configRow);
    static_assert(static_cast<unsigned>(Fx::Looplex)==project_pcm::looplexType);
    static_assert(static_cast<unsigned>(Fx::BeatBox)==project_pcm::beatboxType);
    // Build the exact legacy configuration without any unchecked stream writes.
    std::array<std::uint8_t,project_pcm::configHeader+banks*project_pcm::configRow+8> config{};
    using recorded_pcm::put32;
    static_assert(static_cast<unsigned>(Fx::VocInput)==voc_seed::effectType);
    const bool trimmed=saveValues[trimIndex]!=1.f;
    put32(config.data(),project_pcm::configMagic(hasVoc,trimmed,saveHistory.any()));put32(config.data()+4,static_cast<std::uint32_t>(width.load()));
    put32(config.data()+8,std::bit_cast<std::uint32_t>(saveValues[masterIndex]));
    put32(config.data()+12,std::bit_cast<std::uint32_t>(saveValues[bypassIndex]));
    put32(config.data()+16,static_cast<std::uint32_t>(displayed->reserved.to_ulong()));
    put32(config.data()+20,static_cast<std::uint32_t>(displayed->count));
    for(std::size_t i=0;i<displayed->count;++i){
        const auto& node=*displayed->nodes[i];const auto& row=node.info;
        auto* dest=config.data()+project_pcm::configHeader+i*project_pcm::configRow;
        dest[0]=static_cast<std::uint8_t>(row.type);dest[1]=static_cast<std::uint8_t>(row.bank);
        for(unsigned k=0;k<controlsPerBank;++k){
            const auto value=row.type==Fx::VocInput&&k==voc_seed::seedLane?saveSeeds[row.bank]:
                setter_history::applies(static_cast<unsigned>(row.type))&&k==setter_history::lane?
                    (saveHistory[row.bank]?1.f:0.f):
                k<node.parameterCount||k==controls?saveValues[parameterIndex(row.bank,k)]:0.f;
            put32(dest+2+4*k,std::bit_cast<std::uint32_t>(value));
        }
    }
    auto length=project_pcm::configHeader+displayed->count*project_pcm::configRow;
    if(trimmed){put32(config.data()+length,std::bit_cast<std::uint32_t>(saveValues[trimIndex]));length+=4;}
    put32(config.data()+length,crc32(std::span(config).first(length)));
    const auto bytes=std::span(config).first(length+4);
    try {
        if(loopCount){
            std::vector<std::uint8_t> encoded;
            const bool ok=idleCopy
                ?project_loops::encodeLiveIfUnchanged(bytes,std::span(rows).first(loopCount),maximumProjectBytes,audioEpoch,idleEpoch,encoded)
                :saveCapture.encode(bytes,maximumProjectBytes,encoded);
            if(!ok)return false;
            state=juce::MemoryBlock(encoded.data(),encoded.size());
        }else{
            if(idleCopy&&!audioEpoch.unchanged(idleEpoch))return false;
            state=juce::MemoryBlock(bytes.data(),bytes.size());
        }
        return true;
    }catch(const std::bad_alloc&){return false;}
}

void Processor::getStateInformation(juce::MemoryBlock& state) {
    if(!saveProjectState(state))state.reset();
}

project_recall::Order::Ticket Processor::beginProjectRecall() {
    std::scoped_lock lock(control);
    return recallOrder.begin();
}

project_recall::Order::Ticket Processor::beginPresetRecall(unsigned expected) {
    std::scoped_lock lock(control);
    return displayed->epoch==expected?recallOrder.begin():0;
}

bool Processor::restore(const void* data,int size,bool keepWindow,project_recall::Order::Ticket ticket) {
    constexpr int header=24, row=2+4*controlsPerBank, crc=4;
    if(!ticket||!data||size<header+crc||size>maximumProjectBytes)return false;
    project_pcm::View project;
    if(!project_pcm::inspect({static_cast<const std::uint8_t*>(data),static_cast<std::size_t>(size)},maximumProjectBytes,project))return false;
    data=project.configuration.data();size=static_cast<int>(project.configuration.size());
    juce::MemoryInputStream in(data,static_cast<std::size_t>(size),false);
    const auto configVersion=static_cast<std::uint32_t>(in.readInt());
    const bool seeded=project_pcm::hasSeed(configVersion),trimmed=project_pcm::hasTrim(configVersion);
    if(!project_pcm::configVersion(configVersion))return false;
    const auto savedWidth=in.readInt();
    const float mix=in.readFloat(),bypass=in.readFloat();
    const auto reserved=static_cast<std::uint32_t>(in.readInt());
    const auto count=in.readInt();
    if(savedWidth<minWidth||savedWidth>maxWidth||!normalized(mix)||(bypass!=0.f&&bypass!=1.f)
       ||count<0||count>static_cast<int>(banks)||size!=header+count*row+crc+(trimmed?4:0))return false;
    const float savedTrim=trimmed?std::bit_cast<float>(recorded_pcm::get32(static_cast<const std::uint8_t*>(data)+size-8)):1.f;
    if(!normalized(savedTrim))return false;
    const auto raw=std::span(static_cast<const std::uint8_t*>(data),static_cast<std::size_t>(size)-crc);
    juce::MemoryInputStream tail(raw.data()+raw.size(),crc,false);
    if(static_cast<std::uint32_t>(tail.readInt())!=crc32(raw))return false;
    {
        std::scoped_lock lock(control);
        if(!recallOrder.current(ticket)||displayed->epoch==std::numeric_limits<unsigned>::max())return false;
        try {
            auto next=std::make_unique<Graph>();
            next->epoch=displayed->epoch+1;
            next->reserved=std::bitset<banks>(reserved);
            next->count=static_cast<std::size_t>(count);
            std::bitset<banks> seen;
            std::array<float,parameterCount> values{};
            values[masterIndex]=mix;
            values[bypassIndex]=bypass;
            values[trimIndex]=savedTrim;
            for(std::size_t i=0;i<next->count;++i) {
                const auto type=static_cast<Fx>(static_cast<unsigned char>(in.readByte()));
                const auto bank=static_cast<unsigned char>(in.readByte());
                if(!describe(type)||bank>=banks||!next->reserved[bank]||seen[bank])return false;
                seen.set(bank);
                float stagingRate=sampleRate;
                if(type==Fx::Looplex&&!project_loops::preparationRate(project,bank,sampleRate,prepared.load(std::memory_order_acquire),stagingRate))return false;
                if(type==Fx::BeatBox&&!project_loops::beatBoxPreparationRate(project,bank,sampleRate,prepared.load(std::memory_order_acquire),stagingRate))return false;
                auto node=std::make_shared<Instance>(type,bank,stagingRate);
                float vocSeed=-1.f;bool setterMarker=false;
                for(unsigned k=0;k<controlsPerBank;++k) {
                    const auto v=in.readFloat();
                    if(seeded&&type==Fx::VocInput&&k==voc_seed::seedLane){vocSeed=v;continue;}
                    if(project_pcm::hasHistory(configVersion)&&setter_history::applies(static_cast<unsigned>(type))&&k==setter_history::lane){
                        if(v!=0.f&&v!=1.f)return false;
                        setterMarker=v==1.f;continue;
                    }
                    if(!normalized(v)||(k==controls&&v!=0.f&&v!=1.f)
                         ||(k>=node->dsp.count()&&k<controls&&v!=0.f))return false;
                    values[parameterIndex(bank,k)]=v;
                    if(k<node->dsp.count()&&v!=node->dsp.p[k])node->dsp.set(k,v);
                    if(k==controls){node->appliedBypass=v;node->wet.setCurrentAndTargetValue(1.f-v);}
                }
                if(setterMarker&&(!setter_history::defaultValues(static_cast<unsigned>(type),node->dsp.p)
                    ||!node->dsp.restoreSetterHistory()))return false;
                node->dsp.finishRecall();
                if(setter_history::applies(static_cast<unsigned>(type)))node->publishVocSeed();
                if(type==Fx::VocInput){
                    if(seeded&&!node->dsp.restoreConfigurationSeed(vocSeed))return false;
                    node->publishVocSeed();
                }
                if(auto* loop=node->dsp.looplex())
                    if(!project_loops::restoreStaged(project,bank,*loop))return false;
                if(auto* box=node->dsp.beatBox())
                    if(!project_loops::restoreBeatBoxStaged(project,bank,*box))return false;
                next->nodes[i]=std::move(node);
            }
            ParameterBank::State replacement;
            replacement.epoch=next->epoch;replacement.values=values;
            if(parameterBank.recall(displayed->epoch,replacement,32)!=ParameterBank::Result::committed)return false;
            next->initialMaster=mix;next->initialTrim=savedTrim;next->initialBypass=bypass>=.5f;
            epoch.store(next->epoch,std::memory_order_release);
            if(!keepWindow)width.store(savedWidth);
            publish(std::move(next));
        } catch(const std::bad_alloc&) { return false; }
    }
    if(keepWindow)updateHostDisplay(ChangeDetails{}.withNonParameterStateChanged(true));
    return true;
}
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new mda_rack::plugin::Processor; }
