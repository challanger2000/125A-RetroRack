#include "Plugin.hpp"
#include "Editor.hpp"
#include "GuiPresentation.hpp"
namespace retrorack::plugin {
// Stable, generic host-facing IDs. Assignment is explicit in the editor.
// A custom parameter avoids a second unsynchronised JUCE value cache.
class Processor::LaneParameter final:public juce::RangedAudioParameter {
    std::shared_ptr<HostLaneBus> bus_;
    std::size_t lane_;
    const juce::NormalisableRange<float> range_{0.f,1.f};
    std::atomic<bool> writeFailed_{false};
public:
    LaneParameter(std::shared_ptr<HostLaneBus> bus,std::size_t lane)
        :juce::RangedAudioParameter(juce::ParameterID{"rr_automation_"+juce::String(static_cast<int>(lane+1)).paddedLeft('0',3),1},
          "Automation "+juce::String(static_cast<int>(lane+1)).paddedLeft('0',3),juce::AudioProcessorParameterWithIDAttributes().withLabel("%")),
          bus_(std::move(bus)),lane_(lane){}
    float getValue()const override{return bus_->get(lane_);}
    void setValue(float normalized)override{if(!bus_->setHostValue(lane_,normalized))writeFailed_.store(true,std::memory_order_release);}
    float getDefaultValue()const override{return 0;}
    const juce::NormalisableRange<float>& getNormalisableRange()const override{return range_;}
    juce::String getText(float value,int maxLength)const override{
        auto text=juce::String(value*100.f,2)+" %";return maxLength>0?text.substring(0,maxLength):text;
    }
    float getValueForText(const juce::String& text)const override{
        auto parsed=presentation::parseValue(text.toStdString(),"%",0,100);
        return parsed?static_cast<float>(*parsed/100):getValue();
    }
    bool setFromGui(float normalized){if(!bus_->setControlValue(lane_,normalized))return false;sendValueChangedMessageToListeners(normalized);return true;}
    bool consumeWriteFailure()noexcept{return writeFailed_.exchange(false,std::memory_order_acq_rel);}
};
// Same public VST3 IDs, ranges, defaults and boolean step metadata. Both
// global values now participate in the SAME coherent host transaction as
// the effect lanes (including direct host/controller and GUI writes).
class Processor::GlobalParameter final:public juce::RangedAudioParameter {
    std::shared_ptr<HostLaneBus> bus_;
    bool bypass_;
    std::atomic<bool> writeFailed_{false};
    const juce::NormalisableRange<float> range_;
    std::size_t slot()const noexcept{return bypass_?HostLaneBus::bypassSlot:HostLaneBus::masterSlot;}
public:
    GlobalParameter(std::shared_ptr<HostLaneBus> bus,bool bypass)
      :juce::RangedAudioParameter(juce::ParameterID{bypass?"host_bypass":"master_mix",1},bypass?"Host Bypass":"Master Mix",juce::AudioProcessorParameterWithIDAttributes().withLabel(bypass?"":"%")),
       bus_(std::move(bus)),bypass_(bypass),range_(0.f,bypass?1.f:100.f,bypass?1.f:0.f){}
    float getValue()const override{return bus_->get(slot());}
    void setValue(float normalized)override{if(!bus_->setHostValue(slot(),normalized))writeFailed_.store(true,std::memory_order_release);}
    bool setFromGui(float normalized){if(!bus_->setControlValue(slot(),normalized))return false;sendValueChangedMessageToListeners(normalized);return true;}
    bool consumeWriteFailure()noexcept{return writeFailed_.exchange(false,std::memory_order_acq_rel);}
    float getDefaultValue()const override{return bypass_?0.f:1.f;}
    int getNumSteps()const override{return bypass_?2:juce::AudioProcessorParameterWithID::getNumSteps();}
    bool isDiscrete()const override{return bypass_;}
    bool isBoolean()const override{return bypass_;}
    const juce::NormalisableRange<float>& getNormalisableRange()const override{return range_;}
    juce::String getText(float value,int maxLength)const override{
        if(bypass_)return value>=.5f?TRANS("On"):TRANS("Off");
        auto text=juce::String(convertFrom0to1(value),7);return maxLength>0?text.substring(0,maxLength):text;
    }
    float getValueForText(const juce::String& text)const override{
        if(bypass_){const auto t=text.toLowerCase();if(t==TRANS("on")||t==TRANS("yes")||t==TRANS("true"))return 1.f;if(t==TRANS("off")||t==TRANS("no")||t==TRANS("false"))return 0.f;return text.getIntValue()!=0?1.f:0.f;}
        auto parsed=presentation::parseValue(text.toStdString(),"%",0,100);return parsed?static_cast<float>(*parsed/100):getValue();
    }
};
Processor::Processor():Processor(createBackend()){}
Processor::Processor(std::unique_ptr<Backend> backend):AudioProcessor(BusesProperties().withInput("Input",juce::AudioChannelSet::stereo(),true).withOutput("Output",juce::AudioChannelSet::stereo(),true)),backend_(std::move(backend)),runtime_(std::make_unique<HostRuntime>(*backend_,48000,automationBus_.get())){
    master_=new GlobalParameter(automationBus_,false);
    addParameter(master_);
    bypass_=new GlobalParameter(automationBus_,true);
    addParameter(bypass_);
    for(std::size_t i=0;i<laneParameters_.size();++i){laneParameters_[i]=new LaneParameter(automationBus_,i);addParameter(laneParameters_[i]);}
    // Publish the initial empty graph/routing generation before the first edit.
    refreshAutomationLocked();
    setLatencySamples(static_cast<int>(QuantumStream::frames));startTimerHz(20);
}
Processor::~Processor(){stopTimer();}
void Processor::timerCallback(){
    bool refresh=false,dirty=false;
    {
    const juce::ScopedLock l(control_);
    if(runtime_){runtime_->collect();if(runtime_->consumeTriggerFailure())status_="Original trigger rejected";
        if(runtime_->consumeParameterFailure())status_="Original parameter rejected; previous value retained";
        if(runtime_->consumeSaveRollback())status_="Unconfirmed parameter rejected during save; previous value saved";
        if(runtime_->consumeSaveDeferred())status_="Parameter validation unavailable; requested state preserved for retry";
    }
    if(timedError_.exchange(false))status_="Host automation queue or binding transition rejected";
    if(static_cast<GlobalParameter*>(master_)->consumeWriteFailure()||static_cast<GlobalParameter*>(bypass_)->consumeWriteFailure()){status_="Global parameter write rejected";hostRefreshPending_=true;}
    for(std::size_t i=0;i<laneParameters_.size();++i){
        if(laneParameters_[i]->consumeWriteFailure()){status_="Automation value rejected during binding transition";hostRefreshPending_=true;}
        const bool correction=automationBus_->consumeCorrection(i);
        if(std::exchange(automationNotify_[i],false)||correction)hostRefreshPending_=true;
    }
    refresh=std::exchange(hostRefreshPending_,false);dirty=std::exchange(dirtyPending_,false);
    }
    if(refresh||dirty){
        // Synchronous JUCE notification, distinguished by the wrapper from
        // a real user gesture. The VST3 controller refreshes its cache without
        // writing back to the processor or emitting performEdit.
        const auto* previous=hostRefreshOwner_;if(refresh)hostRefreshOwner_=this;
        updateHostDisplay(juce::AudioProcessorListener::ChangeDetails{}.withNonParameterStateChanged(dirty));
        hostRefreshOwner_=previous;
    }
}
void Processor::disableAutomationLocked() noexcept {
    std::array<float,AutomationLanes::capacity> before{};
    for(std::size_t i=0;i<before.size();++i)before[i]=automationBus_->get(i);
    automationBus_->publish({},false,false,HostLaneBus::Globals{master_->getValue(),bypass_->getValue()});
    for(std::size_t i=0;i<before.size();++i)automationNotify_[i]|=before[i]!=automationBus_->get(i);
}
bool Processor::refreshAutomationLocked(bool preserveRecoveryWrites,bool preserveAcrossEpoch,std::optional<HostLaneBus::Globals> resetGlobals){
    if(!runtime_||pendingProject_.getSize()!=0){disableAutomationLocked();return false;}
    RackState state;if(!runtime_->bindingSnapshot(state)){runtime_->rollbackPrepared();status_="Automation routing unavailable";return false;}
    auto candidate=automationLanes_;candidate.retireMissing(state);
    std::array<float,AutomationLanes::capacity> before{};
    for(std::size_t i=0;i<before.size();++i)before[i]=automationBus_->get(i);
    if(!runtime_->syncAutomationBindings(candidate,state,preserveRecoveryWrites,preserveAcrossEpoch,resetGlobals)){status_="Automation routing rejected";return false;}
    automationLanes_=candidate;
    for(std::size_t i=0;i<before.size();++i)automationNotify_[i]|=before[i]!=automationBus_->get(i);
    return true;
}
std::optional<std::size_t> Processor::automationLane(const ModuleState& m,std::uint32_t key,std::optional<unsigned> expected){
    const juce::ScopedLock l(control_);if(!currentUiEpoch(expected))return {};return automationLanes_.find(laneIdentity(m,key));
}
juce::AudioProcessorParameter* Processor::automationParameter(const ModuleState& m,std::uint32_t key,std::optional<unsigned> expected){
    const juce::ScopedLock l(control_);if(!currentUiEpoch(expected))return nullptr;auto lane=automationLanes_.find(laneIdentity(m,key));
    return lane&&pendingProject_.getSize()==0?laneParameters_[*lane]:nullptr;
}
bool Processor::bindAutomation(const ModuleState& m,std::uint32_t key,std::optional<unsigned> expected){
    const juce::ScopedLock l(control_);if(!currentUiEpoch(expected))return false;if(!runtime_||pendingProject_.getSize()!=0)return false;
    const auto identity=laneIdentity(m,key);if(!runtime_->resolveAutomation(identity))return false;
    RackState state;if(!runtime_->bindingSnapshotFor(identity,state)){status_="Parameter not yet confirmed - start playback and retry assignment";return false;}
    auto candidate=automationLanes_;auto lane=candidate.bind(identity,state);
    if(!lane){status_="No unused automation lanes remain in this project";return false;}
    if(!runtime_->syncAutomationBindings(candidate,state)){status_="Automation assignment rejected";return false;}
    automationLanes_=candidate;automationNotify_[*lane]=true;dirtyPending_=true;status_.clear();return true;
}
Processor::Result Processor::setModuleParameter(const ModuleState& m,std::uint32_t key,float value,juce::AudioProcessorParameter* openGesture,std::optional<unsigned> expected){
    const juce::ScopedLock l(control_);if(!currentUiEpoch(expected))return Result::invalid;if(!runtime_||pendingProject_.getSize()!=0)return Result::factoryFailed;
    const auto identity=laneIdentity(m,key);auto route=runtime_->resolveAutomation(identity);if(!route)return Result::invalid;
    auto normalized=route->domain.toNormalized(value);if(!normalized)return Result::invalid;
    if(auto lane=automationLanes_.find(identity)){
        auto* parameter=laneParameters_[*lane];const bool oneShot=openGesture!=parameter;
        const auto generation=uiEpoch_.load();const auto revision=automationBus_->bindingRevision(*lane);
        if(oneShot)parameter->beginChangeGesture();
        // Synchronous host gesture callbacks may recall or replace the rack.
        const bool sameTarget=currentUiEpoch(generation)&&pendingProject_.getSize()==0&&automationLanes_.find(identity)==lane&&automationBus_->bindingRevision(*lane)==revision;
        const bool ok=sameTarget&&parameter->setFromGui(static_cast<float>(*normalized));
        if(oneShot)parameter->endChangeGesture();
        if(!sameTarget)return Result::invalid;
        if(currentUiEpoch(generation))status_=ok?juce::String{}:juce::String("Automation value rejected");return ok?Result::accepted:Result::busy;
    }
    auto result=runtime_->parameter(m.id,key,value);
    status_=result==Result::accepted?juce::String{}:juce::String("Change rejected; previous value retained");if(result==Result::accepted)dirtyPending_=true;return result;
}
bool Processor::setControllerParameter(int index,float normalized)noexcept {
    if(index<0||static_cast<std::size_t>(index)>=TimedHostBlock::capacity)return false;
    // VST3 controller UI-thread entry only; the audio queue never calls this.
    const juce::ScopedLock l(control_);
    return automationBus_->setControlValue(hostSlot(static_cast<std::size_t>(index)),normalized);
}
bool Processor::setMasterFromGui(float normalized,unsigned expected,bool openGesture){
    const juce::ScopedLock l(control_);if(!currentUiEpoch(expected)||pendingProject_.getSize()!=0)return false;
    if(!openGesture)master_->beginChangeGesture();
    const bool ok=currentUiEpoch(expected)&&pendingProject_.getSize()==0&&static_cast<GlobalParameter*>(master_)->setFromGui(normalized);
    if(!openGesture)master_->endChangeGesture();
    if(ok)projectEstablished_=true;
    return ok;
}
void Processor::prepareToPlay(double sampleRate,int maxBlock){
    const juce::ScopedLock l(control_);ready_=false;reset();setLatencySamples(static_cast<int>(QuantumStream::frames));
    if(!timedBlock_.configure(maxBlock)){status_="Unsupported host block maximum - delayed dry";return;}
    if(!std::isfinite(sampleRate)||sampleRate<1||sampleRate>384000||std::floor(sampleRate)!=sampleRate||!backend_->supportsRate(static_cast<int>(sampleRate))){status_="Unsupported sample rate - delayed dry";return;}
    try{
        std::vector<std::uint8_t> bytes;HostLaneBus::Globals globals;
        if(!runtime_||!runtime_->save(bytes,{},&globals)){status_="Cannot save previous rack";return;}
        auto candidate=std::make_unique<HostRuntime>(*backend_,static_cast<int>(sampleRate),automationBus_.get());
        if(candidate->restore(bytes)!=Result::accepted){status_="Original rack could not be prepared - delayed dry";return;}
        RackState model;if(!candidate->bindingSnapshot(model)){status_="Cannot snapshot prepared rack - delayed dry";return;}
        auto lanes=automationLanes_;const bool pending=pendingProject_.getSize()!=0;
        if(pending)lanes={};else lanes.retireMissing(model);
        std::array<float,AutomationLanes::capacity> before{};for(std::size_t i=0;i<before.size();++i)before[i]=automationBus_->get(i);
        const bool rejected=runtime_->consumeSaveRollback(),deferred=runtime_->consumeSaveDeferred();
        // Publish the prepared graph and matching routes BEFORE destroying the
        // previous runtime. The host has quiesced process via the lifecycle gate.
        if(!candidate->syncAutomationBindings(lanes,model,!pending,!pending)){status_="Automation migration rejected - delayed dry";return;}
        runtime_.swap(candidate);automationLanes_=lanes;ready_=true;
        for(std::size_t i=0;i<before.size();++i)automationNotify_[i]|=before[i]!=automationBus_->get(i);
        if(pending){auto incoming=pendingProject_;applyProjectLocked(incoming.getData(),static_cast<int>(incoming.getSize()));}
        else if(deferred)status_="Deferred parameter state restored";
        else if(rejected)status_="Unconfirmed parameter rejected; previous value restored";
        else status_.clear();
    }catch(...){ready_=false;status_="Prepare failed - delayed dry";}
}
void Processor::reset() noexcept {
    // VST3 setProcessing(false) holds the component call gate. This is a
    // bounded audio-owner reset, not a control-thread graph reconstruction.
    discardVst3Block();timedInput_={};timedCapture_={};timedInputValid_=false;
    timedSeen_.fill(false);timedPrior_.fill(0.0);timedPriorRevision_.fill(0);
    fallback_.reset();if(runtime_)runtime_->resetAudioTimeline();
}
void Processor::releaseResources(){const juce::ScopedLock l(control_);ready_=false;reset();if(runtime_)runtime_->collect();}
void Processor::beginVst3Block(int frames)noexcept {
    timedCaptureValid_=timedValidated_=false;timedSeen_.fill(false);
    timedBlockFailed_=!timedBlock_.begin(frames,ready_&&runtime_?runtime_->remainingFrames():fallback_.remainingFrames());
    // BEFORE the host's queue enumeration/read callbacks: old queues must
    // never acquire a fresh binding revision after a concurrent recall.
    timedInputValid_=automationBus_->captureInput(timedInput_);
}
bool Processor::registerVst3Queue(int parameter,TimedHostBlock::Queue queue)noexcept {
    if(parameter<0||static_cast<std::size_t>(parameter)>=TimedHostBlock::capacity)return false;
    const auto index=static_cast<std::size_t>(parameter),slot=hostSlot(index);
    if(timedSeen_[slot]||!timedInputValid_){timedBlockFailed_=true;return false;}
    timedSeen_[slot]=true;
    const auto current=timedInput_.values[slot];
    const double initial=timedPriorRevision_[slot]==timedInput_.revisions[slot]&&static_cast<float>(timedPrior_[slot])==current?timedPrior_[slot]:static_cast<double>(current);
    if(!timedBlock_.add(index,queue,initial)){timedBlockFailed_=true;return false;}
    return true;
}
bool Processor::validateVst3Block()noexcept {
    if(timedValidated_)return !timedBlockFailed_;
    timedValidated_=true;
    if(timedBlockFailed_)return false;
    if(!timedBlock_.hasPoints())return true;
    HostLaneBus::Input now{};
    if(!automationBus_->captureInput(now)){timedBlockFailed_=true;return false;}
    if(now.revisions[HostLaneBus::masterSlot]!=timedInput_.revisions[HostLaneBus::masterSlot]){timedBlockFailed_=true;return false;}
    return true;
}
bool Processor::applyTimedChanges(std::span<const TimedHostBlock::Change> changes)noexcept {
    std::array<HostLaneBus::Write,HostLaneBus::hostCapacity> writes{};std::size_t count=0;
    for(auto c:changes){if(c.parameter>=TimedHostBlock::capacity)return false;const auto slot=hostSlot(c.parameter);writes[count++]={slot,c.normalized,timedInput_.revisions[slot]};}
    timedCaptureValid_=false;
    auto* capture=ready_&&runtime_&&runtime_->remainingFrames()==QuantumStream::frames?&timedCapture_:nullptr;
    std::array<bool,HostLaneBus::hostCapacity> applied{};
    const auto result=automationBus_->commitAudio(std::span(writes).first(count),capture,timedInput_.revisions[HostLaneBus::masterSlot],&applied);
    // A project/route change AFTER validation cancels the obsolete group.
    // Do not return an ABI process failure after audio has already advanced.
    // A valid current-generation group never loses arbitration to control.
    if(result==HostLaneBus::Commit::stale){timedError_.store(true);return true;}
    if(result!=HostLaneBus::Commit::accepted&&result!=HostLaneBus::Commit::partial)return false;
    timedCaptureValid_=capture!=nullptr;
    for(auto c:changes){const auto slot=hostSlot(c.parameter);if(applied[slot]){timedPrior_[slot]=c.precise;timedPriorRevision_[slot]=timedInput_.revisions[slot];}}
    return true;
}
bool Processor::finishVst3Block()noexcept {
    if(!validateVst3Block())timedBlockFailed_=true;
    if(timedBlockFailed_)timedBlock_.reset();
    if(!timedBlock_.finish([this](std::span<const TimedHostBlock::Change> changes)noexcept{return applyTimedChanges(changes);}))timedBlockFailed_=true;
    const bool ok=!timedBlockFailed_;
    if(!ok)timedError_.store(true);
    discardVst3Block();return ok;
}
void Processor::acceptVst3FlushTempo(double bpm)noexcept {
    // The wrapper calls this only after a successful zero-frame transaction.
    // No audio or automation advances; RackStream latches valid BPM for the
    // next input quantum, including when a partial quantum is outstanding.
    if(ready_&&runtime_&&RackCore::validTempo(bpm))runtime_->processHost(nullptr,nullptr,0,bpm);
}
void Processor::render(juce::AudioBuffer<float>& b,bool forceBypass) noexcept{
    juce::ScopedNoDenormals noDenormals;
    if(b.getNumChannels()!=2){b.clear();return;}const auto n=b.getNumSamples();std::optional<double> bpm;
    if(auto* ph=getPlayHead())if(auto pos=ph->getPosition())if(auto tempo=pos->getBpm())bpm=*tempo;
    auto* l=b.getWritePointer(0);auto* r=b.getWritePointer(1);
    auto processPart=[&](int start,int frames)noexcept {
        if(ready_&&runtime_){const auto* capture=timedCaptureValid_?&timedCapture_:nullptr;timedCaptureValid_=false;runtime_->processHost(l+start,r+start,static_cast<std::size_t>(frames),bpm,forceBypass,capture);return;}
        QuantumStream::Block scratch{};for(int offset=0;offset<frames;){const auto count=std::min(frames-offset,static_cast<int>(QuantumStream::frames));
            for(int i=0;i<count;++i){const auto k=static_cast<std::size_t>(2*i);scratch[k]=l[start+offset+i];scratch[k+1]=r[start+offset+i];}
            fallback_.process(std::span(scratch).first(static_cast<std::size_t>(count)*2),[](QuantumStream::Block&)noexcept{});
            for(int i=0;i<count;++i){const auto k=static_cast<std::size_t>(2*i);l[start+offset+i]=scratch[k];r[start+offset+i]=scratch[k+1];}offset+=count;
        }
    };
    // Reject malformed/stale-before-render blocks before consuming input.
    if(timedBlock_.active()&&!validateVst3Block())return;
    if(timedBlockFailed_)return;
    if(timedBlock_.hasPoints()){
        auto remaining=[this]()noexcept{return ready_&&runtime_?runtime_->remainingFrames():fallback_.remainingFrames();};
        auto apply=[this](std::span<const TimedHostBlock::Change> changes)noexcept{return applyTimedChanges(changes);};
        if(timedBlock_.frames()!=n){timedBlockFailed_=true;timedBlock_.reset();return;}
        if(!timedBlock_.run(n,remaining,processPart,apply))timedBlockFailed_=true;
    }else processPart(0,n);
}
void Processor::setEditorSize(int w,int h,unsigned expectedRecall,bool userResize){
    const juce::ScopedLock l(control_);if(recallEpoch.load()!=expectedRecall||pendingProject_.getSize()!=0)return;
    if(width.load()!=w||height.load()!=h){width.store(w);height.store(h);if(userResize){projectEstablished_=true;dirtyPending_=true;}}
}
bool Processor::snapshot(RackState& s,juce::String& status,unsigned* epoch){const juce::ScopedLock l(control_);status=pendingProject_.getSize()!=0?juce::String("Project recovery required - saved rack preserved"):runtime_&&runtime_->hasRenderFailure()?juce::String("Original effect failed - dry fallback; Recover"):status_.isEmpty()?juce::String::fromUTF8(backend_->diagnostic()):status_;if(!runtime_||!runtime_->snapshot(s))return false;if(epoch)*epoch=uiEpoch_.load();return true;}
bool Processor::chainSave(juce::MemoryBlock& dest,std::optional<unsigned> expected,HostLaneBus::Globals* globals){const juce::ScopedLock l(control_);if(!currentUiEpoch(expected)||pendingProject_.getSize()!=0)return false;std::vector<std::uint8_t> bytes;HostLaneBus::Globals captured;if(!runtime_||!runtime_->save(bytes,{},&captured))return false;if(runtime_->consumeSaveRollback())status_="Unconfirmed parameter rejected during save; previous value saved";if(runtime_->consumeSaveDeferred())status_="Parameter validation unavailable; requested state preserved for retry";dest.replaceAll(bytes.data(),bytes.size());if(globals)*globals=captured;return true;}
bool Processor::loadLocked(const void* ptr,std::size_t n,float& master){
    if(!ptr||!n||n>65536||!runtime_)return false;
    auto bytes=std::span(static_cast<const std::uint8_t*>(ptr),n);RackState candidate;
    if(!RackStateCodec::decode(bytes,[this](const ModuleState& m){return backend_->validates(m);},candidate)||runtime_->restore(bytes)!=Result::accepted){status_="Chain rejected; previous rack preserved";return false;}
    master=candidate.masterWet;status_.clear();return true;
}
bool Processor::chainLoad(const void* ptr,std::size_t n,std::optional<unsigned> expected){const juce::ScopedLock l(control_);
    float master=1.f;if(!currentUiEpoch(expected)||pendingProject_.getSize()!=0||!loadLocked(ptr,n,master))return false;
    auto priorLanes=automationLanes_;automationLanes_.retireAll();if(!refreshAutomationLocked(false,false,HostLaneBus::Globals{master,bypass_->getValue()})){automationLanes_=priorLanes;return false;}projectEstablished_=true;hostRefreshPending_=true;uiEpoch_.fetch_add(1);dirtyPending_=true;projectChanges.sendChangeMessage();return true;
}
void Processor::getStateInformation(juce::MemoryBlock& dest){
    const juce::ScopedLock l(control_);if(pendingProject_.getSize()!=0){dest=pendingProject_;return;}
    juce::MemoryBlock rack;HostLaneBus::Globals globals;if(!chainSave(rack,{},&globals)){status_="Coherent project save unavailable; no state emitted";return;}
    std::vector<std::uint8_t> bytes;
    if(!ProjectCodec::encode(width.load(),height.load(),globals.bypass>=.5f,std::span(static_cast<const std::uint8_t*>(rack.getData()),rack.getSize()),automationLanes_,bytes)){
        status_="Project automation state could not be saved";return;
    }
    juce::MemoryBlock candidate(bytes.data(),bytes.size());dest.swapWith(candidate);
}
bool Processor::applyProjectLocked(const void* ptr,int n){
    if(!ptr||n<16||static_cast<std::size_t>(n)>ProjectCodec::maxBytes)return false;
    ProjectState project;if(!ProjectCodec::decode(std::span(static_cast<const std::uint8_t*>(ptr),static_cast<std::size_t>(n)),project))return false;
    juce::MemoryBlock incoming(ptr,static_cast<std::size_t>(n));
    float master=1.f;if(!loadLocked(project.rackBytes.data(),project.rackBytes.size(),master)){
        // A failed recall is not a new project. Only a pristine instance may
        // retain an initial unresolved project for recovery; an existing rack
        // (even an intentionally empty one) or an earlier pending project wins.
        if(!projectEstablished_&&pendingProject_.isEmpty()){
            pendingProject_.swapWith(incoming);uiEpoch_.fetch_add(1);dirtyPending_=false;
            status_="Project recovery required - saved rack preserved";
        }else if(pendingProject_.isEmpty())status_="Project rejected; previous rack preserved";
        return false;
    }
    // Routing publication is the commit boundary. Keep prior control state
    // until the prepared graph and its lanes have been published together.
    const auto priorLanes=automationLanes_;juce::MemoryBlock priorPending;priorPending.swapWith(pendingProject_);
    automationLanes_=project.lanes;
    if(!refreshAutomationLocked(false,false,HostLaneBus::Globals{master,project.bypass?1.f:0.f})){
        automationLanes_=priorLanes;pendingProject_.swapWith(priorPending);return false;
    }
    projectEstablished_=true;
    width.store(project.width);height.store(project.height);recalledWidth.store(project.width);recallEpoch.fetch_add(1,std::memory_order_release);
    uiEpoch_.fetch_add(1);dirtyPending_=false;hostRefreshPending_=true;projectChanges.sendChangeMessage();return true;
}
bool Processor::restoreProjectState(const void* ptr,int n){const juce::ScopedLock l(control_);return applyProjectLocked(ptr,n);}
void Processor::setStateInformation(const void* ptr,int n){(void)restoreProjectState(ptr,n);}
bool Processor::needsRecovery(){const juce::ScopedLock l(control_);return pendingProject_.getSize()!=0||(runtime_&&runtime_->hasRenderFailure());}
bool Processor::projectRecoveryPending(){const juce::ScopedLock l(control_);return pendingProject_.getSize()!=0;}
void Processor::retryRecovery(){
    const juce::ScopedLock l(control_);
    if(pendingProject_.getSize()!=0){auto saved=pendingProject_;applyProjectLocked(saved.getData(),static_cast<int>(saved.getSize()));return;}
    if(runtime_&&runtime_->hasRenderFailure()){auto r=runtime_->recoverFailures();status_=r==Result::accepted?juce::String("Recovery requested"):juce::String("Recovery failed - rack preserved");if(r==Result::accepted)refreshAutomationLocked(true);}
}
juce::AudioProcessorEditor* Processor::createEditor(){return new Editor(*this);}
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new retrorack::plugin::Processor;}
