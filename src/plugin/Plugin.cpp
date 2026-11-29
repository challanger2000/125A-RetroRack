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
    const juce::ScopedLock l(control_);
    if(runtime_){runtime_->collect();if(runtime_->consumeTriggerFailure())status_="Original trigger rejected";
        if(runtime_->consumeParameterFailure())status_="Original parameter rejected; previous value retained";
        if(runtime_->consumeSaveRollback())status_="Unconfirmed parameter rejected during save; previous value saved";
        if(runtime_->consumeSaveDeferred())status_="Parameter validation unavailable; requested state preserved for retry";
    }
    for(std::size_t i=0;i<laneParameters_.size();++i){
        if(laneParameters_[i]->consumeWriteFailure())status_="Automation value rejected during binding transition";
        const bool correction=automationBus_->consumeCorrection(i);
        if(std::exchange(automationNotify_[i],false)||correction)laneParameters_[i]->sendValueChangedMessageToListeners(laneParameters_[i]->getValue());
    }
}
void Processor::disableAutomationLocked() noexcept {
    std::array<float,AutomationLanes::capacity> before{};
    for(std::size_t i=0;i<before.size();++i)before[i]=automationBus_->get(i);
    automationBus_->publish({});
    for(std::size_t i=0;i<before.size();++i)automationNotify_[i]|=before[i]!=automationBus_->get(i);
}
bool Processor::refreshAutomationLocked(){
    if(!runtime_||pendingProject_.getSize()!=0){disableAutomationLocked();return false;}
    RackState state;if(!runtime_->snapshot(state)){disableAutomationLocked();status_="Automation routing unavailable";return false;}
    auto candidate=automationLanes_;candidate.retireMissing(state);
    std::array<float,AutomationLanes::capacity> before{};
    for(std::size_t i=0;i<before.size();++i)before[i]=automationBus_->get(i);
    if(!runtime_->syncAutomationBindings(candidate,state)){disableAutomationLocked();status_="Automation routing rejected";return false;}
    automationLanes_=candidate;
    for(std::size_t i=0;i<before.size();++i)automationNotify_[i]|=before[i]!=automationBus_->get(i);
    return true;
}
std::optional<std::size_t> Processor::automationLane(const ModuleState& m,std::uint32_t key){
    const juce::ScopedLock l(control_);return automationLanes_.find(laneIdentity(m,key));
}
juce::AudioProcessorParameter* Processor::automationParameter(const ModuleState& m,std::uint32_t key){
    const juce::ScopedLock l(control_);auto lane=automationLanes_.find(laneIdentity(m,key));
    return lane&&pendingProject_.getSize()==0?laneParameters_[*lane]:nullptr;
}
bool Processor::bindAutomation(const ModuleState& m,std::uint32_t key){
    const juce::ScopedLock l(control_);if(!runtime_||pendingProject_.getSize()!=0)return false;
    const auto identity=laneIdentity(m,key);if(!runtime_->resolveAutomation(identity))return false;
    RackState state;if(!runtime_->snapshot(state))return false;
    auto candidate=automationLanes_;auto lane=candidate.bind(identity,state);
    if(!lane){status_="No unused automation lanes remain in this project";return false;}
    if(!runtime_->syncAutomationBindings(candidate,state)){status_="Automation assignment rejected";return false;}
    automationLanes_=candidate;automationNotify_[*lane]=true;status_.clear();return true;
}
Processor::Result Processor::setModuleParameter(const ModuleState& m,std::uint32_t key,float value,juce::AudioProcessorParameter* openGesture){
    const juce::ScopedLock l(control_);if(!runtime_||pendingProject_.getSize()!=0)return Result::factoryFailed;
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
    status_=result==Result::accepted?juce::String{}:juce::String("Change rejected; previous value retained");return result;
}
void Processor::prepareToPlay(double sampleRate,int){const juce::ScopedLock l(control_);ready_=false;fallback_.reset();setLatencySamples(static_cast<int>(QuantumStream::frames));
    if(!std::isfinite(sampleRate)||sampleRate<1||sampleRate>384000||std::floor(sampleRate)!=sampleRate||!backend_->supportsRate(static_cast<int>(sampleRate))){status_="Unsupported sample rate - delayed dry";return;}
    try{std::vector<std::uint8_t> bytes;if(!runtime_||!runtime_->save(bytes,master_->get()/100.f)){status_="Cannot save previous rack";return;}auto candidate=std::make_unique<HostRuntime>(*backend_,static_cast<int>(sampleRate),automationBus_.get());if(candidate->restore(bytes)!=Result::accepted){status_="Original rack could not be prepared - delayed dry";return;}const bool rejected=runtime_->consumeSaveRollback(),deferred=runtime_->consumeSaveDeferred();runtime_=std::move(candidate);ready_=true;if(pendingProject_.getSize()!=0){auto pending=pendingProject_;applyProjectLocked(pending.getData(),static_cast<int>(pending.getSize()));}else{if(deferred)status_="Deferred parameter state restored";else if(rejected)status_="Unconfirmed parameter rejected; previous value restored";else status_.clear();refreshAutomationLocked();}}catch(...){status_="Prepare failed - delayed dry";}
}
void Processor::releaseResources(){const juce::ScopedLock l(control_);ready_=false;fallback_.reset();if(runtime_)runtime_->collect();}
void Processor::render(juce::AudioBuffer<float>& b,bool bypassed) noexcept{
    juce::ScopedNoDenormals noDenormals;
    if(b.getNumChannels()!=2){b.clear();return;}const auto n=static_cast<std::size_t>(b.getNumSamples());std::optional<double> bpm;
    if(auto* ph=getPlayHead())if(auto pos=ph->getPosition())if(auto tempo=pos->getBpm())bpm=*tempo;
    auto* l=b.getWritePointer(0);auto* r=b.getWritePointer(1);
    if(ready_&&runtime_){runtime_->process(l,r,n,bpm,bypassed,master_->get()/100.f);return;}
    QuantumStream::Block scratch{};for(std::size_t offset=0;offset<n;){auto count=std::min(n-offset,QuantumStream::frames);for(std::size_t i=0;i<count;++i){scratch[i*2]=l[offset+i];scratch[i*2+1]=r[offset+i];}fallback_.process(std::span(scratch).first(count*2),[](QuantumStream::Block&)noexcept{});for(std::size_t i=0;i<count;++i){l[offset+i]=scratch[2*i];r[offset+i]=scratch[2*i+1];}offset+=count;}
}
bool Processor::snapshot(RackState& s,juce::String& status){const juce::ScopedLock l(control_);status=pendingProject_.getSize()!=0?juce::String("Project recovery required - saved rack preserved"):runtime_&&runtime_->hasRenderFailure()?juce::String("Original effect failed - dry fallback; Recover"):status_.isEmpty()?juce::String::fromUTF8(backend_->diagnostic()):status_;if(!runtime_||!runtime_->snapshot(s))return false;s.masterWet=master_->get()/100.f;return true;}
bool Processor::chainSave(juce::MemoryBlock& dest){const juce::ScopedLock l(control_);if(pendingProject_.getSize()!=0)return false;std::vector<std::uint8_t> bytes;if(!runtime_||!runtime_->save(bytes,master_->get()/100.f))return false;if(runtime_->consumeSaveRollback())status_="Unconfirmed parameter rejected during save; previous value saved";if(runtime_->consumeSaveDeferred())status_="Parameter validation unavailable; requested state preserved for retry";dest.replaceAll(bytes.data(),bytes.size());return true;}
bool Processor::loadLocked(const void* ptr,std::size_t n){
    if(!ptr||!n||n>65536||!runtime_)return false;
    auto bytes=std::span(static_cast<const std::uint8_t*>(ptr),n);RackState candidate;
    if(!RackStateCodec::decode(bytes,[this](const ModuleState& m){return backend_->validates(m);},candidate)||runtime_->restore(bytes)!=Result::accepted){status_="Chain rejected; previous rack preserved";return false;}
    master_->setValueNotifyingHost(candidate.masterWet);status_.clear();return true;
}
bool Processor::chainLoad(const void* ptr,std::size_t n){const juce::ScopedLock l(control_);
    if(pendingProject_.getSize()!=0||!loadLocked(ptr,n))return false;
    automationLanes_.retireAll();refreshAutomationLocked();return true;
}
void Processor::getStateInformation(juce::MemoryBlock& dest){
    const juce::ScopedLock l(control_);if(pendingProject_.getSize()!=0){dest=pendingProject_;return;}
    juce::MemoryBlock rack;if(!chainSave(rack))return;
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
        pendingProject_.swapWith(incoming);disableAutomationLocked();status_="Project recovery required - saved rack preserved";return false;
    }
    automationLanes_=project.lanes;pendingProject_.reset();refreshAutomationLocked();
    width.store(project.width);height.store(project.height);recalledWidth.store(project.width);recallEpoch.fetch_add(1,std::memory_order_release);
    bypass_->setValueNotifyingHost(project.bypass?1.f:0.f);projectChanges.sendChangeMessage();return true;
}
void Processor::setStateInformation(const void* ptr,int n){const juce::ScopedLock l(control_);applyProjectLocked(ptr,n);}
bool Processor::needsRecovery(){const juce::ScopedLock l(control_);return pendingProject_.getSize()!=0||(runtime_&&runtime_->hasRenderFailure());}
bool Processor::projectRecoveryPending(){const juce::ScopedLock l(control_);return pendingProject_.getSize()!=0;}
void Processor::retryRecovery(){
    const juce::ScopedLock l(control_);
    if(pendingProject_.getSize()!=0){auto saved=pendingProject_;applyProjectLocked(saved.getData(),static_cast<int>(saved.getSize()));return;}
    if(runtime_&&runtime_->hasRenderFailure()){auto r=runtime_->recoverFailures();status_=r==Result::accepted?juce::String("Recovery requested"):juce::String("Recovery failed - rack preserved");if(r==Result::accepted)refreshAutomationLocked();}
}
juce::AudioProcessorEditor* Processor::createEditor(){return new Editor(*this);}
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new retrorack::plugin::Processor;}
