#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "HostRuntime.hpp"
#include "Provider.hpp"
#include "ProjectState.hpp"
#include "TimedHostBlock.hpp"
#include <limits>
namespace retrorack::plugin {
class Processor final : public juce::AudioProcessor, private juce::Timer {
    class LaneParameter;
    class GlobalParameter;
    std::shared_ptr<HostLaneBus> automationBus_=std::make_shared<HostLaneBus>();
    AutomationLanes automationLanes_;
    std::array<LaneParameter*,AutomationLanes::capacity> laneParameters_{};
    std::array<bool,AutomationLanes::capacity> automationNotify_{};
    bool hostRefreshPending_=false,dirtyPending_=false; // control owner, delivered by timer
    std::atomic<unsigned> uiEpoch_{0};
    inline static thread_local const Processor* hostRefreshOwner_=nullptr;
    bool currentUiEpoch(std::optional<unsigned> expected)const noexcept{return !expected||*expected==uiEpoch_.load();}
    TimedHostBlock timedBlock_;
    HostLaneBus::Input timedInput_{};
    HostLaneBus::Batch timedCapture_{};
    bool timedCaptureValid_=false;
    std::array<double,HostLaneBus::hostCapacity> timedPrior_{};
    std::array<std::uint32_t,HostLaneBus::hostCapacity> timedPriorRevision_{};
    bool timedInputValid_=false,timedBlockFailed_=false,timedValidated_=false;
    std::array<bool,HostLaneBus::hostCapacity> timedSeen_{};
    static constexpr std::size_t hostSlot(std::size_t index)noexcept{return index==0?HostLaneBus::masterSlot:index==1?HostLaneBus::bypassSlot:index-2;}
    std::atomic<bool> timedError_{false};
    bool applyTimedChanges(std::span<const TimedHostBlock::Change>)noexcept;
    std::unique_ptr<Backend> backend_;
    std::unique_ptr<HostRuntime> runtime_;
    juce::CriticalSection control_;
    QuantumStream fallback_;
    bool ready_=false; // host must quiesce process before prepare/release
    juce::String status_;
    juce::MemoryBlock pendingProject_; // initial unresolved project only, never replaces an established rack on failure
    bool projectEstablished_=false; // serialized control owner; survives empty racks and prepare/release
    bool applyProjectLocked(const void*,int);
    juce::RangedAudioParameter* master_=nullptr;
    juce::RangedAudioParameter* bypass_=nullptr;
    void timerCallback() override;
    void render(juce::AudioBuffer<float>&,bool bypassed) noexcept;
    bool loadLocked(const void*,std::size_t,float& master);
    bool refreshAutomationLocked(bool preserveRecoveryWrites=false,bool preserveAcrossEpoch=false,std::optional<HostLaneBus::Globals> resetGlobals={});
    void disableAutomationLocked() noexcept;
    static LaneIdentity laneIdentity(const ModuleState& m,std::uint32_t key)noexcept{return {m.id,m.type,m.imageHash,key};}
public:
    Processor();
    explicit Processor(std::unique_ptr<Backend> backend);
    ~Processor() override;
    const juce::String getName() const override {
#if RETRO_SYNTHETIC_BACKEND
        return "RetroRack Shell TEST ONLY";
#else
        return "125A EMU RetroRack";
#endif
    }
    bool acceptsMidi() const override{return false;}
    bool producesMidi() const override{return false;}
    bool isMidiEffect() const override{return false;}
    double getTailLengthSeconds() const override{return std::numeric_limits<double>::infinity();} // JUCE maps infinity to VST3 kInfiniteTail
    int getNumPrograms() override{return 1;}
    int getCurrentProgram() override{return 0;}
    void setCurrentProgram(int) override{}
    const juce::String getProgramName(int index) override{return index==0?juce::String("Default Rack"):juce::String{};}
    void changeProgramName(int,const juce::String&) override{}
    bool isBusesLayoutSupported(const BusesLayout& l) const override{return l.getMainInputChannelSet()==juce::AudioChannelSet::stereo()&&l.getMainOutputChannelSet()==juce::AudioChannelSet::stereo();}
    // Borrowed VST3 queues are confined to the wrapper process-call scope.
    bool configureVst3Maximum(int maximum)noexcept{return timedBlock_.configure(maximum);}
    void rejectVst3Block()noexcept{timedBlockFailed_=true;}
    void beginVst3Block(int frames)noexcept;
    bool registerVst3Queue(int parameter,TimedHostBlock::Queue queue)noexcept;
    bool validateVst3Block()noexcept;
    bool finishVst3Block()noexcept;
    void acceptVst3FlushTempo(double bpm)noexcept;
    void discardVst3Block()noexcept{timedBlock_.reset();timedBlockFailed_=timedValidated_=timedCaptureValid_=false;}
    void prepareToPlay(double,int) override;
    void releaseResources() override;
    void reset() noexcept override;
    void processBlock(juce::AudioBuffer<float>& b,juce::MidiBuffer& midi) override{midi.clear();render(b,false);}
    void processBlockBypassed(juce::AudioBuffer<float>& b,juce::MidiBuffer& midi) override{midi.clear();render(b,true);}
    juce::AudioProcessorParameter* getBypassParameter() const override{return bypass_;}
    juce::RangedAudioParameter& masterParameter() noexcept{return *master_;}
    bool hasEditor() const override{return true;}
    juce::AudioProcessorEditor* createEditor() override;
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*,int) override;
    bool restoreProjectState(const void*,int);
    // Explicit non-RT VST3 controller and GUI paths; never called by process.
    bool setControllerParameter(int index,float normalized)noexcept;
    bool setMasterFromGui(float normalized,unsigned expected,bool openGesture);
    const auto& effects() const noexcept{return backend_->effects();}
    const EffectDescription* description(const ModuleState& m) const noexcept{return backend_->find(m);}
    bool snapshot(RackState& state,juce::String& status,unsigned* epoch=nullptr);
    unsigned uiEpoch()const noexcept{return uiEpoch_.load();}
    bool isHostValueRefresh()const noexcept{return hostRefreshOwner_==this;}
    void setEditorSize(int w,int h,unsigned expectedRecall,bool userResize);
    using Result=HostRuntime::Result;
    template<class F> Result edit(F&& f,std::optional<unsigned> expected={},bool persistent=true){const juce::ScopedLock l(control_);if(!currentUiEpoch(expected))return Result::invalid;if(!runtime_||pendingProject_.getSize()!=0)return Result::factoryFailed;auto r=f(*runtime_);status_=r==Result::accepted?juce::String{}:r==Result::busy?juce::String("Busy - retry"):juce::String("Change rejected; previous rack preserved");if(r==Result::accepted){if(!refreshAutomationLocked())return Result::factoryFailed;if(persistent){projectEstablished_=true;dirtyPending_=true;}}else runtime_->rollbackPrepared();return r;}
    std::optional<std::size_t> automationLane(const ModuleState&,std::uint32_t,std::optional<unsigned> expected={});
    bool bindAutomation(const ModuleState&,std::uint32_t,std::optional<unsigned> expected={});
    juce::AudioProcessorParameter* automationParameter(const ModuleState&,std::uint32_t,std::optional<unsigned> expected={});
    Result setModuleParameter(const ModuleState&,std::uint32_t,float,juce::AudioProcessorParameter* openGesture=nullptr,std::optional<unsigned> expected={});
    bool chainSave(juce::MemoryBlock&,std::optional<unsigned> expected={},HostLaneBus::Globals* globals=nullptr);
    bool needsRecovery();
    bool projectRecoveryPending();
    void retryRecovery();
    juce::ChangeBroadcaster projectChanges; // async message-thread notification of completed recall
    std::atomic<int> recalledWidth{920};
    std::atomic<unsigned> recallEpoch{0};
    bool chainLoad(const void*,std::size_t,std::optional<unsigned> expected={});
    std::atomic<int> width{920},height{600};
};
}
