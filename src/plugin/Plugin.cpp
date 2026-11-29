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
    void setValue(float normalized)override{if(!bus_->set(lane_,normalized))writeFailed_.store(true,std::memory_order_release);}
    float getDefaultValue()const override{return 0;}
    const juce::NormalisableRange<float>& getNormalisableRange()const override{return range_;}
    juce::String getText(float value,int maxLength)const override{
        auto text=juce::String(value*100.f,2)+" %";return maxLength>0?text.substring(0,maxLength):text;
    }
    float getValueForText(const juce::String& text)const override{
        auto parsed=presentation::parseValue(text.toStdString(),"%",0,100);
        return parsed?static_cast<float>(*parsed/100):getValue();
    }
    bool setFromGui(float normalized){if(!bus_->set(lane_,normalized))return false;sendValueChangedMessageToListeners(normalized);return true;}
    bool consumeWriteFailure()noexcept{return writeFailed_.exchange(false,std::memory_order_acq_rel);}
};
Processor::Processor():Processor(createBackend()){}
Processor::Processor(std::unique_ptr<Backend> backend):AudioProcessor(BusesProperties().withInput("Input",juce::AudioChannelSet::stereo(),true).withOutput("Output",juce::AudioChannelSet::stereo(),true)),backend_(std::move(backend)),runtime_(std::make_unique<HostRuntime>(*backend_,48000,automationBus_.get())){
    master_=new juce::AudioParameterFloat(juce::ParameterID{"master_mix",1},"Master Mix",juce::NormalisableRange<float>(0,100),100,juce::AudioParameterFloatAttributes().withLabel("%"));
    addParameter(master_);
    bypass_=new juce::AudioParameterBool(juce::ParameterID{"host_bypass",1},"Host Bypass",false);
    addParameter(bypass_);
    for(std::size_t i=0;i<laneParameters_.size();++i){laneParameters_[i]=new LaneParameter(automationBus_,i);addParameter(laneParameters_[i]);}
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
    for(std::size_t i=0;i<laneParameters_.size();++i){
        if(laneParameters_[i]->consumeWriteFailure())status_="Automation value rejected during binding transition";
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
    automationBus_->publish({});
    for(std::size_t i=0;i<before.size();++i)automationNotify_[i]|=before[i]!=automationBus_->get(i);
}
bool Processor::refreshAutomationLocked(bool preserveRecoveryWrites){
    if(!runtime_||pendingProject_.getSize()!=0){disableAutomationLocked();return false;}
    RackState state;if(!runtime_->bindingSnapshot(state)){status_="Automation routing unavailable";return false;}
    auto candidate=automationLanes_;candidate.retireMissing(state);
    std::array<float,AutomationLanes::capacity> before{};
    for(std::size_t i=0;i<before.size();++i)before[i]=automationBus_->get(i);
    if(!runtime_->syncAutomationBindings(candidate,state,preserveRecoveryWrites)){status_="Automation routing rejected";return false;}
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
        if(oneShot)parameter->beginChangeGesture();
        const bool ok=parameter->setFromGui(static_cast<float>(*normalized));
        if(oneShot)parameter->endChangeGesture();
        status_=ok?juce::String{}:juce::String("Automation value rejected");return ok?Result::accepted:Result::busy;
    }
    auto result=runtime_->parameter(m.id,key,value);
    status_=result==Result::accepted?juce::String{}:juce::String("Change rejected; previous value retained");if(result==Result::accepted)dirtyPending_=true;return result;
}
void Processor::prepareToPlay(double sampleRate,int){const juce::ScopedLock l(control_);ready_=false;fallback_.reset();setLatencySamples(static_cast<int>(QuantumStream::frames));
    if(!std::isfinite(sampleRate)||sampleRate<1||sampleRate>384000||std::floor(sampleRate)!=sampleRate||!backend_->supportsRate(static_cast<int>(sampleRate))){status_="Unsupported sample rate - delayed dry";return;}
    try{std::vector<std::uint8_t> bytes;if(!runtime_||!runtime_->save(bytes,master_->get()/100.f)){status_="Cannot save previous rack";return;}auto candidate=std::make_unique<HostRuntime>(*backend_,static_cast<int>(sampleRate),automationBus_.get());if(candidate->restore(bytes)!=Result::accepted){status_="Original rack could not be prepared - delayed dry";return;}const bool rejected=runtime_->consumeSaveRollback(),deferred=runtime_->consumeSaveDeferred();runtime_=std::move(candidate);ready_=true;if(pendingProject_.getSize()!=0){auto pending=pendingProject_;applyProjectLocked(pending.getData(),static_cast<int>(pending.getSize()));}else{if(deferred)status_="Deferred parameter state restored";else if(rejected)status_="Unconfirmed parameter rejected; previous value restored";else status_.clear();refreshAutomationLocked();}}catch(...){status_="Prepare failed - delayed dry";}
}
void Processor::releaseResources(){const juce::ScopedLock l(control_);ready_=false;fallback_.reset();if(runtime_)runtime_->collect();}
bool Processor::registerVst3Queue(int parameter,TimedHostBlock::Queue queue)noexcept {
    if(parameter<0||static_cast<std::size_t>(parameter)>=TimedHostBlock::capacity)return false;
    const auto index=static_cast<std::size_t>(parameter);
    if(!timedBlock_.add(index,queue)){timedError_.store(true);return true;}
    if(index>=2)timedRevisions_[index-2]=automationBus_->bindingRevision(index-2);
    return true; // recognized, never fall back to JUCE's final-point-only path
}
bool Processor::applyTimedChanges(std::span<const TimedHostBlock::Change> changes)noexcept {
    std::array<HostLaneBus::Write,HostLaneBus::capacity> writes{};std::size_t count=0;
    for(auto c:changes){
        // Host-originated values are not echoed through JUCE listeners in the
        // audio callback. The editor reads the current master on its timer.
        if(c.parameter<2){auto* p=c.parameter==0?static_cast<juce::AudioProcessorParameter*>(master_):static_cast<juce::AudioProcessorParameter*>(bypass_);p->setValue(c.normalized);}
        else if(c.parameter<TimedHostBlock::capacity){const auto lane=c.parameter-2;writes[count++]={lane,c.normalized,timedRevisions_[lane]};}
        else return false;
    }
    return !count||automationBus_->setBatch(std::span(writes).first(count));
}
void Processor::finishVst3Block()noexcept {
    if(!timedBlock_.finish([this](std::span<const TimedHostBlock::Change> changes)noexcept{return applyTimedChanges(changes);}))timedError_.store(true);
}
void Processor::render(juce::AudioBuffer<float>& b,bool forceBypass) noexcept{
    juce::ScopedNoDenormals noDenormals;
    if(b.getNumChannels()!=2){b.clear();return;}const auto n=b.getNumSamples();std::optional<double> bpm;
    if(auto* ph=getPlayHead())if(auto pos=ph->getPosition())if(auto tempo=pos->getBpm())bpm=*tempo;
    auto* l=b.getWritePointer(0);auto* r=b.getWritePointer(1);
    auto processPart=[&](int start,int frames)noexcept {
        if(ready_&&runtime_){runtime_->process(l+start,r+start,static_cast<std::size_t>(frames),bpm,forceBypass||bypass_->get(),master_->get()/100.f);return;}
        QuantumStream::Block scratch{};for(int offset=0;offset<frames;){const auto count=std::min(frames-offset,static_cast<int>(QuantumStream::frames));
            for(int i=0;i<count;++i){const auto k=static_cast<std::size_t>(2*i);scratch[k]=l[start+offset+i];scratch[k+1]=r[start+offset+i];}
            fallback_.process(std::span(scratch).first(static_cast<std::size_t>(count)*2),[](QuantumStream::Block&)noexcept{});
            for(int i=0;i<count;++i){const auto k=static_cast<std::size_t>(2*i);l[start+offset+i]=scratch[k];r[start+offset+i]=scratch[k+1];}offset+=count;
        }
    };
    if(timedBlock_.hasPoints()){
        auto remaining=[this]()noexcept{return ready_&&runtime_?runtime_->remainingFrames():fallback_.remainingFrames();};
        auto apply=[this](std::span<const TimedHostBlock::Change> changes)noexcept{return applyTimedChanges(changes);};
        if(timedBlock_.frames()!=n){timedError_.store(true);timedBlock_.reset();processPart(0,n);return;}
        if(!timedBlock_.run(n,remaining,processPart,apply))timedError_.store(true);
    }else processPart(0,n);
}
void Processor::setEditorSize(int w,int h,unsigned expectedRecall,bool userResize){
    const juce::ScopedLock l(control_);if(recallEpoch.load()!=expectedRecall||pendingProject_.getSize()!=0)return;
    if(width.load()!=w||height.load()!=h){width.store(w);height.store(h);if(userResize)dirtyPending_=true;}
}
bool Processor::snapshot(RackState& s,juce::String& status,unsigned* epoch){const juce::ScopedLock l(control_);status=pendingProject_.getSize()!=0?juce::String("Project recovery required - saved rack preserved"):runtime_&&runtime_->hasRenderFailure()?juce::String("Original effect failed - dry fallback; Recover"):status_.isEmpty()?juce::String::fromUTF8(backend_->diagnostic()):status_;if(!runtime_||!runtime_->snapshot(s))return false;s.masterWet=master_->get()/100.f;if(epoch)*epoch=uiEpoch_.load();return true;}
bool Processor::chainSave(juce::MemoryBlock& dest,std::optional<unsigned> expected){const juce::ScopedLock l(control_);if(!currentUiEpoch(expected)||pendingProject_.getSize()!=0)return false;std::vector<std::uint8_t> bytes;if(!runtime_||!runtime_->save(bytes,master_->get()/100.f))return false;if(runtime_->consumeSaveRollback())status_="Unconfirmed parameter rejected during save; previous value saved";if(runtime_->consumeSaveDeferred())status_="Parameter validation unavailable; requested state preserved for retry";dest.replaceAll(bytes.data(),bytes.size());return true;}
bool Processor::loadLocked(const void* ptr,std::size_t n){
    if(!ptr||!n||n>65536||!runtime_)return false;
    auto bytes=std::span(static_cast<const std::uint8_t*>(ptr),n);RackState candidate;
    if(!RackStateCodec::decode(bytes,[this](const ModuleState& m){return backend_->validates(m);},candidate)||runtime_->restore(bytes)!=Result::accepted){status_="Chain rejected; previous rack preserved";return false;}
    static_cast<juce::AudioProcessorParameter*>(master_)->setValue(candidate.masterWet);hostRefreshPending_=true;status_.clear();return true;
}
bool Processor::chainLoad(const void* ptr,std::size_t n,std::optional<unsigned> expected){const juce::ScopedLock l(control_);
    if(!currentUiEpoch(expected)||pendingProject_.getSize()!=0||!loadLocked(ptr,n))return false;
    automationLanes_.retireAll();refreshAutomationLocked();uiEpoch_.fetch_add(1);dirtyPending_=true;projectChanges.sendChangeMessage();return true;
}
void Processor::getStateInformation(juce::MemoryBlock& dest){
    const juce::ScopedLock l(control_);if(pendingProject_.getSize()!=0){dest=pendingProject_;return;}
    juce::MemoryBlock rack;if(!chainSave(rack)){status_="Coherent project save unavailable; no state emitted";return;}
    std::vector<std::uint8_t> bytes;
    if(!ProjectCodec::encode(width.load(),height.load(),bypass_->get(),std::span(static_cast<const std::uint8_t*>(rack.getData()),rack.getSize()),automationLanes_,bytes)){
        status_="Project automation state could not be saved";return;
    }
    juce::MemoryBlock candidate(bytes.data(),bytes.size());dest.swapWith(candidate);
}
bool Processor::applyProjectLocked(const void* ptr,int n){
    if(!ptr||n<16||static_cast<std::size_t>(n)>ProjectCodec::maxBytes)return false;
    ProjectState project;if(!ProjectCodec::decode(std::span(static_cast<const std::uint8_t*>(ptr),static_cast<std::size_t>(n)),project))return false;
    juce::MemoryBlock incoming(ptr,static_cast<std::size_t>(n));
    if(!loadLocked(project.rackBytes.data(),project.rackBytes.size())){
        pendingProject_.swapWith(incoming);disableAutomationLocked();uiEpoch_.fetch_add(1);dirtyPending_=false;hostRefreshPending_=true;status_="Project recovery required - saved rack preserved";return false;
    }
    automationLanes_=project.lanes;pendingProject_.reset();refreshAutomationLocked();
    width.store(project.width);height.store(project.height);recalledWidth.store(project.width);recallEpoch.fetch_add(1,std::memory_order_release);
    static_cast<juce::AudioProcessorParameter*>(bypass_)->setValue(project.bypass?1.f:0.f);uiEpoch_.fetch_add(1);dirtyPending_=false;hostRefreshPending_=true;projectChanges.sendChangeMessage();return true;
}
void Processor::setStateInformation(const void* ptr,int n){const juce::ScopedLock l(control_);applyProjectLocked(ptr,n);}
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
