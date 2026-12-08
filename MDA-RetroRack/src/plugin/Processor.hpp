#pragma once
#include "../Catalog.hpp"
#include "../EffectPreset.hpp"
#include "../ProjectCaptureMailbox.hpp"
#include "../ProjectRecallOrder.hpp"
#include "../HostParameterGroup.hpp"
#include "../AudioCallbackOwner.hpp"
#include "../ParameterBank.hpp"
#include "../AutomationStages.hpp"
#include "../OutputPeak.hpp"
#include "../OutputTrim.hpp"
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <mutex>

namespace mda_rack::plugin {
inline constexpr std::size_t banks=32, controls=13, controlsPerBank=controls+1;
// Transport-format limit, not a total process memory budget.
inline constexpr int maximumProjectBytes=std::numeric_limits<int>::max();
inline constexpr int initialWidth=920, initialHeight=600, minWidth=552, maxWidth=1380;
inline constexpr unsigned masterIndex=0, bypassIndex=1;
inline constexpr unsigned trimIndex=2+banks*controlsPerBank;
inline constexpr unsigned parameterCount=trimIndex+1;
inline constexpr unsigned parameterIndex(unsigned bank,unsigned param) noexcept {
    return 2+bank*controlsPerBank+param;
}

struct RowInfo {
    Fx type{};
    unsigned bank{};
    std::array<float,controls> defaults{};
};

struct View {
    std::array<RowInfo,banks> rows{};
    std::size_t count{};
    unsigned revision{}, epoch{};
    int width{};
};

class Processor final : public juce::AudioProcessor {
    class Parameter;
    struct Instance;
    struct Graph;

    AudioCallbackOwner callbackOwner;
    std::mutex control;
    project_recall::Order recallOrder;
    automation::HostParameterGroup hostParameterGroup;
    using ParameterBank=automation::ParameterBank<parameterCount>;
    ParameterBank parameterBank{[]{ParameterBank::State s;s.values[masterIndex]=s.values[trimIndex]=1.f;return s;}()};
    automation::Block<parameterCount> hostPlan;
    std::array<Parameter*,parameterCount> parameters{};
    std::atomic<Graph*> pending{nullptr};
    Graph* current{};
    Graph* displayed{};
    std::atomic<unsigned> epoch{1}, revision{0};
    std::atomic<int> width{initialWidth};
    std::atomic<bool> prepared{};
    std::array<std::shared_ptr<Instance>,banks> saveOwners{};
    project_loops::CaptureMailbox saveCapture;
    project_loops::AudioEpoch audioEpoch;
    std::array<float,parameterCount> saveValues{};
    std::array<float,banks> saveSeeds{};
    std::bitset<banks> saveHistory;
    bool saveValuesValid=false;
    std::array<Graph*,8> retired{};
    std::atomic<unsigned> retireRead{}, retireWrite{};
    std::array<std::array<float,8192>,2> scratch{};
    std::array<std::array<float,8192>,2> dry{};
    juce::SmoothedValue<float> master,trim;
    float activeTrim=1.f;
    void renderOutputTrim(std::span<float>,std::span<float>) noexcept;
    OutputPeak outputPeak;
    void measureOutput(const juce::AudioBuffer<float>&) noexcept;
    float sampleRate=44100.f;
    float activeMaster=1.f;
    bool activeBypass=false;

    void collect() noexcept;
    void publish(std::unique_ptr<Graph>) noexcept;
    void adopt() noexcept;
    bool restore(const void*, int, bool keepWindow,project_recall::Order::Ticket);
    bool rebuildState(float,const std::array<float,parameterCount>&);
    bool captureSaveValues(bool requireIdle=true) noexcept;
    void serviceProjectCapture() noexcept;
    void render(juce::AudioBuffer<float>&,bool) noexcept;
    void renderSegment(juce::AudioBuffer<float>&,bool,std::size_t firstFrame,std::size_t frames,const std::array<float,parameterCount>* values) noexcept;
    void renderEffect(Instance&,std::span<float>,std::span<float>) noexcept;
    void renderMasterMix(std::span<float>,std::span<float>,std::size_t dryOffset) noexcept;

public:
    Processor();
    ~Processor() override;
    const juce::String getName() const override { return "125A MDA RetroRack"; }
    void prepareToPlay(double,int) override;
    AudioCallbackOwner& callbackOwnership() noexcept {return callbackOwner;}
    bool readyForAudio() const noexcept {return prepared.load(std::memory_order_acquire);}
    void releaseResources() override { prepared.store(false); }
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>& b,juce::MidiBuffer&) override { render(b,false); }
    void processBlockBypassed(juce::AudioBuffer<float>& b,juce::MidiBuffer&) override { render(b,true); }
    double getTailLengthSeconds() const override { return std::numeric_limits<double>::infinity(); }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Rack"; }
    void changeProgramName(int,const juce::String&) override {}
    juce::AudioProcessorParameter* getBypassParameter() const override;
    // Single audio-owner session; no graph adoption or snapshot service
    // inside automation segments. Queue callbacks can revoke the epoch.
    class HostBlock {
        Processor& p;
        automation::HostParameterGroup::Guard group;
        unsigned tag{};
        int frames{};
        std::array<float,parameterCount> initial{};
        std::bitset<parameterCount> discrete;
        bool valid{};
        bool current() const noexcept;
    public:
        HostBlock(Processor&,int frames) noexcept;
        ~HostBlock();
        HostBlock(const HostBlock&)=delete;
        HostBlock& operator=(const HostBlock&)=delete;
        explicit operator bool() const noexcept {return valid;}
        bool addQueue(unsigned lane,automation::QueueReader,int points) noexcept;
        bool run(juce::AudioBuffer<float>*);
    };
    bool saveProjectState(juce::MemoryBlock&);
    void getStateInformation(juce::MemoryBlock&) override;
    project_recall::Order::Ticket beginProjectRecall();
    bool restoreProjectState(const void* data,int size,project_recall::Order::Ticket ticket) { return restore(data,size,false,ticket); }
    bool restoreProjectState(const void* data,int size) { return restoreProjectState(data,size,beginProjectRecall()); }
    void setStateInformation(const void* data,int size) override { restoreProjectState(data,size); }

    bool add(Fx,unsigned expected);
    bool remove(unsigned bank,unsigned expected);
    bool move(unsigned bank,int direction,unsigned expected);
    bool moveTo(unsigned bank,unsigned targetBank,unsigned expected,unsigned expectedRevision);
    View view();
    juce::RangedAudioParameter& parameter(unsigned index) noexcept;
    unsigned parameterEpoch() const noexcept {return epoch.load(std::memory_order_acquire);}
    bool copyParameterValues(std::array<float,parameterCount>&) noexcept;
    bool editParameter(unsigned index,unsigned expected,float value) noexcept;
    bool captureEffectPreset(Fx,unsigned bank,unsigned expected,effect_preset::Values&);
    bool applyEffectPreset(Fx,unsigned bank,unsigned expected,const effect_preset::Values&);
    bool setSizeFromEditor(int value,unsigned expected) noexcept;
    project_recall::Order::Ticket beginPresetRecall(unsigned expected);
    bool loadPresetBytes(std::span<const std::uint8_t> bytes,project_recall::Order::Ticket ticket) {
        return ticket!=0&&bytes.size()<=static_cast<std::size_t>(maximumProjectBytes)
            &&restore(bytes.data(),static_cast<int>(bytes.size()),true,ticket);
    }
    bool loadPreset(const juce::MemoryBlock& bytes,project_recall::Order::Ticket ticket) {
        return loadPresetBytes(std::span<const std::uint8_t>{static_cast<const std::uint8_t*>(bytes.getData()),bytes.getSize()},ticket);
    }
    float outputSamplePeak() const noexcept {return outputPeak.samplePeak();}
    unsigned outputWarnings() const noexcept {return outputPeak.warnings();}
    void acknowledgeOutputWarnings() noexcept {outputPeak.acknowledge();}
    bool failed(unsigned bank);
    std::array<float,26> meter(unsigned bank);
};
}
