#pragma once
#include "QuantumStream.hpp"
#include "RackState.hpp"
#include "HostLaneBus.hpp"
#include <algorithm>
#include <atomic>
#include <limits>
#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace retrorack {
inline constexpr std::size_t rackCapacity=12;
// Single-writer/single-reader triple buffer: the writer owns one slot, the
// reader owns another; the atomic exchange transfers the third. A reader
// never spins, never reads a slot the writer can mutate, and must finish
// reading before calling read() again. No publication on unchanged audio.
struct ModuleValues {
    std::uint64_t incarnation{};
    std::size_t count{};
    std::array<ParameterState,64> values{};
    std::array<std::uint32_t,64> completed{};
    std::array<bool,64> rejected{};
};
struct RackValues {
    std::size_t count{};
    std::array<ModuleValues,rackCapacity> modules{};
};
class ValueMailbox final {
    static constexpr unsigned dirty = 4, mask = 3;
    std::array<RackValues,3> slots_{};
    std::atomic<unsigned> middle_{1};
    unsigned write_=2, read_=0;
public:
    static_assert(std::atomic<unsigned>::is_always_lock_free);
    RackValues& write() noexcept { return slots_[write_]; }
    void publish() noexcept {
        write_=middle_.exchange(write_|dirty,std::memory_order_acq_rel)&mask;
    }
    const RackValues& read() noexcept {
        if(middle_.load(std::memory_order_acquire)&dirty)
            read_=middle_.exchange(read_,std::memory_order_acq_rel)&mask;
        return slots_[read_];
    }
};
// Each module belongs to exactly one rack. Only its audio owner may render it.
// This prototype accepts only zero-intrinsic-latency DSP; the adapter must
// establish latency and tail contracts before real effects are enabled.
class RackModule {
public:
    explicit RackModule(std::uint64_t id) noexcept : id_(id) {}
    virtual ~RackModule() = default;
    RackModule(const RackModule&) = delete;
    RackModule& operator=(const RackModule&) = delete;
    std::uint64_t id() const noexcept { return id_; }
    // Audio-owner only. Adapter must validate type, range and key, and notify DSP.
    virtual bool setParameter(std::uint32_t, float) noexcept { return false; }
    virtual bool trigger(std::uint32_t) noexcept {return false;}
    virtual void setTempo(float) noexcept {} // audio owner; host BPM context only
    // Control owner before first publication ONLY. An incarnation is never
    // reused, even if a restored project uses the same public module ID.
    bool initializeValues(std::uint64_t serial, std::span<const ParameterState> values) noexcept {
        if (!serial || mirror_.incarnation || values.size()>mirror_.values.size()) return false;
        mirror_.incarnation=serial;
        mirror_.count=values.size();
        for (std::size_t i=0;i<values.size();++i) mirror_.values[i]=values[i];
        return true;
    }
    std::uint64_t incarnation() const noexcept { return mirror_.incarnation; } // immutable after publication
    const ModuleValues& audioValues() const noexcept { return mirror_; } // audio owner only
    bool applyControl(std::uint32_t key, float value, bool& changed) noexcept {
        if (failed() || !setParameter(key,value)) {parameterFailure_.store(true,std::memory_order_release);return false;}
        for (std::size_t i=0;i<mirror_.count;++i) {
            auto& p=mirror_.values[i];
            if(p.key!=key) continue;
            if(std::bit_cast<std::uint32_t>(p.value)!=std::bit_cast<std::uint32_t>(value)) {
                p.value=value;changed=true;
            }
            break;
        }
        return true;
    }
    // Serialized control owner writes a latest-value mailbox. No waiting for
    // audio callbacks (the host may be stopped or sleeping).
    bool requestValue(std::uint32_t key,float value) noexcept {
        if(failed()||!std::isfinite(value))return false;
        for(std::size_t i=0;i<mirror_.count;++i){
            if(mirror_.values[i].key!=key)continue;
            const auto prior=requests_[i].load(std::memory_order_relaxed);
            auto seq=static_cast<std::uint32_t>(prior>>32);
            if(seq==UINT32_MAX)return false;
            requests_[i].store((std::uint64_t(seq+1)<<32)|std::bit_cast<std::uint32_t>(value),std::memory_order_release);
            return true;
        }
        return false;
    }
    std::uint64_t requested(std::size_t index) const noexcept {return requests_[index].load(std::memory_order_acquire);}
    bool requestTrigger(std::uint32_t key,std::uint64_t epoch) noexcept {
        if(failed())return false;
        const auto w=triggerWrite_.load(std::memory_order_relaxed);
        if(w==UINT64_MAX)return false;
        if(w-triggerRead_.load(std::memory_order_acquire)>=triggerQueue_.size()-1){
            // A not-yet-selected graph can still contain a cancelled ring.
            // Reclaim only older epochs, never another live action.
            discardOldTriggers(epoch);
            if(w-triggerRead_.load(std::memory_order_acquire)>=triggerQueue_.size()-1)return false;
        }
        auto& slot=triggerQueue_[w%triggerQueue_.size()];
        slot.key.store(key,std::memory_order_relaxed);slot.epoch.store(epoch,std::memory_order_relaxed);
        triggerWrite_.store(w+1,std::memory_order_release);return true;
    }
    struct Requests {std::array<std::uint64_t,64> values{};std::uint64_t triggerStop{};};
    Requests readRequests()const noexcept {
        Requests image;
        for(std::size_t i=0;i<mirror_.count;++i)image.values[i]=requested(i);
        image.triggerStop=triggerWrite_.load(std::memory_order_acquire);return image;
    }
    void captureRequests(const Requests& image)noexcept {quantumRequests_=image.values;quantumTriggerStop_=image.triggerStop;}
    void captureRequests()noexcept {captureRequests(readRequests());}
    void drainTriggers() noexcept {
        auto r=triggerRead_.load(std::memory_order_relaxed);
        const auto stop=quantumTriggerStop_;
        // An older immutable graph cutoff can precede the consumed cursor.
        // Absolute cursors prevent a stale cutoff from wrapping into new data.
        while(r<stop){const auto& slot=triggerQueue_[r%triggerQueue_.size()];
            const auto epoch=slot.epoch.load(std::memory_order_relaxed);
            const auto key=slot.key.load(std::memory_order_relaxed);
            // The producer can reclaim cancelled entries. If it advanced
            // this cursor, discard the speculative read, never execute it.
            if(!triggerRead_.compare_exchange_strong(r,r+1,std::memory_order_acq_rel))continue;
            ++r;
            if(epoch==timeline_&&(failed()||!trigger(key)))triggerFailure_.store(true,std::memory_order_release);
        }
    }
    void discardOldTriggers(std::uint64_t epoch)noexcept {
        auto r=triggerRead_.load(std::memory_order_relaxed);
        const auto stop=triggerWrite_.load(std::memory_order_acquire);
        while(r<stop){
            if(triggerQueue_[r%triggerQueue_.size()].epoch.load(std::memory_order_relaxed)>=epoch)break;
            if(triggerRead_.compare_exchange_strong(r,r+1,std::memory_order_acq_rel))++r;
        }
    }
    bool hasPendingTriggers() const noexcept {return triggerWrite_.load(std::memory_order_acquire)!=triggerRead_.load(std::memory_order_acquire);}
    bool triggerFailed()const noexcept{return triggerFailure_.load(std::memory_order_acquire);}
    bool consumeTriggerFailure() noexcept {return triggerFailure_.exchange(false,std::memory_order_acq_rel);}
    bool consumeParameterFailure() noexcept {return parameterFailure_.exchange(false,std::memory_order_acq_rel);}
    bool failed()const noexcept{return renderFailure_.load(std::memory_order_acquire);}
    void drainRequests(bool& changed) noexcept {
        // Requests racing the render-failure latch stay pending for recovery.
        if(failed())return;
        for(std::size_t i=0;i<mirror_.count;++i){
            const auto next=quantumRequests_[i];const auto seq=static_cast<std::uint32_t>(next>>32);
            if(seq==mirror_.completed[i])continue;
            const float value=std::bit_cast<float>(static_cast<std::uint32_t>(next));
            const bool ok=applyControl(mirror_.values[i].key,value,changed);
            mirror_.completed[i]=seq;mirror_.rejected[i]=!ok;changed=true;
        }
    }
    // Only the exclusive audio owner changes timeline state.
    void ensureTimeline(std::uint64_t timeline) noexcept {
        if(timeline_==timeline)return;
        if(dirty_&&!failed()&&!resetDSP())markRenderFailure();
        timeline_=timeline;dirty_=false;initialized_=false;
    }
    void process(QuantumStream::Block& block, bool bypass, bool freshTimeline=false) noexcept {
        const auto dry = block;
        if(!failed()){
            dirty_=true;render(block); // state stays warm even at zero wet
            for(float sample:block)if(!std::isfinite(sample)){markRenderFailure();break;}
        }
        if(failed())block=dry;
        const float target = bypass ? 0.0f : 1.0f;
        if (!initialized_ || freshTimeline) { wet_ = target; initialized_ = true; }
        const float start = wet_;
        for (std::size_t frame = 0; frame < QuantumStream::frames; ++frame) {
            const float w = frame + 1 == QuantumStream::frames ? target :
                start + (target - start) * (static_cast<float>(frame + 1) / QuantumStream::frames);
            for (std::size_t ch = 0; ch < 2; ++ch) {
                auto i = frame * 2 + ch;
                if (w == 0.0f) block[i] = dry[i];
                else if (w != 1.0f) block[i] = mixFinite(dry[i],block[i],w);
            }
        }
        wet_ = target;
    }
protected:
    void markRenderFailure() noexcept {renderFailure_.store(true,std::memory_order_release);}
    virtual bool resetDSP() noexcept {return true;} // override for stateful DSP
    virtual void render(QuantumStream::Block&) noexcept = 0;
private:
    const std::uint64_t id_;
    ModuleValues mirror_{};
    static_assert(std::atomic<std::uint64_t>::is_always_lock_free);
    std::array<std::atomic<std::uint64_t>,64> requests_{};
    std::array<std::uint64_t,64> quantumRequests_{};
    std::uint64_t quantumTriggerStop_=0;
    struct TriggerEvent {std::atomic<std::uint32_t> key{0};std::atomic<std::uint64_t> epoch{0};};
    std::array<TriggerEvent,17> triggerQueue_{};
    std::atomic<std::uint64_t> triggerRead_{0},triggerWrite_{0};
    std::atomic<bool> triggerFailure_{false},parameterFailure_{false},renderFailure_{false};
    static_assert(std::atomic<std::size_t>::is_always_lock_free && std::atomic<bool>::is_always_lock_free);
    float wet_ = 1.0f;
    bool initialized_ = false,dirty_=false;
    std::uint64_t timeline_=0;
};
struct RackEntry { std::shared_ptr<RackModule> module; bool bypass = false; RackModule::Requests requests{}; };
struct RackGraph {
    std::vector<RackEntry> entries;
    float masterWet = 1.0f;
    std::uint64_t generation = 0; // assigned by submit
};

// A control point belongs to an exact graph generation and module identity.
// Host wrappers must map incoming events and retain future-generation points
// until that generation is activated; this core does not enqueue or replay them.
struct ControlPoint { std::uint64_t generation, moduleId; std::uint32_t key; float value; };
// Exact live instance identity, independent of visual row and topology generation.
// A replacement (preset/recovery/recall) gets a new incarnation.
struct AutomationTarget { std::uint64_t epoch{}, moduleId{}, incarnation{}; std::uint32_t key{}; };
struct AutomationPoint { AutomationTarget target; float value{}; };
struct ControlReport { std::size_t accepted{}, rejected{}; bool overBudget{}; };

// One serialized control producer and one audio consumer. Control calls
// submit/collect; audio calls renderQuantum. Stop both before destruction.
// Graphs are immutable after submission; no shared_ptr operations on audio.
class RackCore final {
public:
    // Provisional engineering capacity: twelve heavy modules measured locally.
    // Not a native DAW realtime guarantee. Codec retains legacy larger states.
    static constexpr std::size_t maxModules = rackCapacity;
    static constexpr unsigned retirementCapacity=8;
    explicit RackCore(HostLaneBus* bus=nullptr) : active_(new RackGraph),hostBus_(bus) {
        if(hostBus_){hostGraphs_[0].reset(active_);prepared_=published_=active_;hostActive_.store(active_);}
    }
    ~RackCore() { if(!hostBus_){collect();delete active_;delete pending_.load();delete staged_;} }
    HostLaneBus::GraphStamp preparedStamp()const noexcept{return {automationEpoch_,prepared_?prepared_->generation:0,prepared_};}
    void markPublished()noexcept{published_=prepared_;}
    void discardPrepared()noexcept{if(hostBus_){prepared_=published_;collect();}}
    RackCore(const RackCore&) = delete;
    RackCore& operator=(const RackCore&) = delete;
    enum class Submit { accepted, invalid, busy };
    static bool valid(const RackGraph& graph) noexcept {
        if (graph.entries.size() > maxModules || !std::isfinite(graph.masterWet) ||
            graph.masterWet < 0 || graph.masterWet > 1) return false;
        for (std::size_t i = 0; i < graph.entries.size(); ++i) {
            const auto& a = graph.entries[i].module;
            if (!a || a->id() == 0) return false;
            for (std::size_t j = 0; j < i; ++j)
                if (a->id() == graph.entries[j].module->id()) return false;
        }
        return true;
    }
    Submit submit(std::unique_ptr<RackGraph>& graph) noexcept {
        if (hostBus_ || !graph || !valid(*graph)) return Submit::invalid;
        if (outstanding_>=retirementCapacity||pending_.load(std::memory_order_acquire)) return Submit::busy;
        if (lastSubmitted_ == UINT64_MAX) return Submit::invalid;
        // The audio owner may return an as-yet unauthorized candidate to
        // this same mailbox. Use CAS so neither owner overwrites the other.
        graph->generation=lastSubmitted_+1;
        auto* raw=graph.release();RackGraph* empty=nullptr;
        if(!pending_.compare_exchange_strong(empty,raw,std::memory_order_acq_rel)){
            graph.reset(raw);graph->generation=0;return Submit::busy;
        }
        ++outstanding_;++lastSubmitted_;
        return Submit::accepted;
    }
    // Latest accepted graph wins while no audio callback has taken it.
    // The superseded pending graph was never audio-owned and is deleted here.
    Submit submitLatest(std::unique_ptr<RackGraph>& graph) noexcept {
        if(!graph||!valid(*graph)||lastSubmitted_==UINT64_MAX)return Submit::invalid;
        if(hostBus_){
            // Serialized control ownership. The bus publishes this exact graph
            // together with routes/globals; audio pins it before releasing the token.
            collect();
            for(auto& slot:hostGraphs_)if(!slot){freezeRequests(*graph);graph->generation=++lastSubmitted_;prepared_=graph.get();slot=std::move(graph);return Submit::accepted;}
            return Submit::busy;
        }
        if(outstanding_>=retirementCapacity)return Submit::busy;
        ++outstanding_;graph->generation=++lastSubmitted_;
        if(auto* superseded=pending_.exchange(graph.release(),std::memory_order_acq_rel)){delete superseded;--outstanding_;}
        return Submit::accepted;
    }
    // Non-RT UI request: allocate/reserve BEFORE touching the module mailbox.
    // The exact immutable request image travels with graph/routes/globals.
    // A published old cohort never reads a newer unbound value or trigger.
    template<class Write> Submit publishRequest(Write&& write)noexcept {
        if(!hostBus_)return write()?Submit::accepted:Submit::invalid;
        if(!prepared_||prepared_!=published_)return Submit::busy;
        if(lastSubmitted_==UINT64_MAX)return Submit::invalid;
        collect();
        for(auto& slot:hostGraphs_)if(!slot){
            std::unique_ptr<RackGraph> next;
            try{next=std::make_unique<RackGraph>(*prepared_);}catch(...){return Submit::busy;}
            if(!write())return Submit::invalid;
            freezeRequests(*next);next->generation=++lastSubmitted_;prepared_=next.get();slot=std::move(next);
            hostBus_->publishGraph(preparedStamp());markPublished();return Submit::accepted;
        }
        return Submit::busy;
    }
    bool hosted()const noexcept{return hostBus_!=nullptr;}
    // Each accepted graph reserves one retirement credit BEFORE publication.
    // Replacing an unconsumed pending graph returns its credit immediately.
    // The audio consumer never waits for a GUI timer or destroys a graph.
    void collect() noexcept {
        if(hostBus_){
            // Read pin BEFORE active: the audio owner transfers pin protection
            // to active before the next capture can replace its pin. The current
            // published and not-yet-published graphs remain control-owned.
            const auto* pin=hostBus_->pinnedGraph();const auto* active=hostActive_.load();
            for(auto& g:hostGraphs_)if(g&&g.get()!=pin&&g.get()!=active&&g.get()!=prepared_&&g.get()!=published_)g.reset();
            return;
        }
        auto r=retireRead_;const auto stop=retireWrite_.load(std::memory_order_acquire);
        while(r!=stop){delete retired_[r];retired_[r]=nullptr;r=(r+1)%(retirementCapacity+1);--outstanding_;}
        retireRead_=r;
    }
    std::uint64_t lastSubmitted() const noexcept { return lastSubmitted_; } // control only
    std::uint64_t activated() const noexcept { return activated_.load(std::memory_order_acquire); }
    // Control owner only; returned reference valid until next call.
    const RackValues& readValues() noexcept { return values_.read(); }
    static constexpr std::size_t maxControlPoints = 4096;
    static constexpr std::size_t maxAutomationPoints = 144;
    std::uint64_t automationEpoch() const noexcept { return automationEpoch_; }
    // Provisional tested domain, not the host's unrestricted tempo range.
    static bool validTempo(double bpm) noexcept { return std::isfinite(bpm)&&bpm>=20&&bpm<=400; }
    // Select the graph once at the INPUT quantum boundary. A graph may be
    // prepared before its routing publication; only the generation captured
    // with the host values authorizes activation. During the quantum neither
    // a preset nor a new route may split the selected DSP group.
    // Quiesced audio owner only. Discard input selection and output history
    // together; the next input quantum captures the latest published graph.
    // Keep active/pinned graph ownership and accepted requests intact. No DSP
    // destruction, allocation, control lock or bus publication on reset.
    std::uint64_t triggerTimeline()const noexcept{return timeline_.load(std::memory_order_acquire);}
    void resetAudioTimeline()noexcept {
        quantumPrepared_=quantumGraphChanged_=quantumTopologyChanged_=false;
        quantumFade_=Fade::none;lastResidual_={};rendered_=false;
        masterWet_=hostBypassWet_=1.f;
        const auto epoch=timeline_.fetch_add(1,std::memory_order_acq_rel)+1;
        for(const auto& entry:active_->entries){entry.module->discardOldTriggers(epoch);entry.module->ensureTimeline(epoch);}
    }
    void beginQuantum(HostLaneBus::GraphStamp stamp={})noexcept {
        if(quantumPrepared_)return;
        selectQuantum(stamp);
        for(const auto& entry:active_->entries){if(hostBus_)entry.module->captureRequests(entry.requests);else entry.module->captureRequests();}
    }
private:
    void selectQuantum(HostLaneBus::GraphStamp stamp)noexcept {
        quantumPrepared_=true;quantumFade_=Fade::none;quantumGraphChanged_=quantumTopologyChanged_=false;
        if(hostBus_){
            // No intermediate staged graph in the hosted path. Every accepted
            // input quantum renders the graph published with its host values.
            if(stamp.epoch==automationEpoch_&&stamp.graph&&stamp.graph!=active_){
                const bool changedTopology=!sameTopology(*active_,*stamp.graph);
                active_=stamp.graph;hostActive_.store(active_);quantumGraphChanged_=true;quantumTopologyChanged_=changedTopology;
                if(rendered_&&changedTopology)quantumFade_=Fade::declick;
            }
            return;
        }
        // Preserve the established two-quantum dry bridge, including the
        // intermediate generation already selected by the audio owner.
        if(staged_){activate(std::exchange(staged_,nullptr));quantumGraphChanged_=true;quantumFade_=Fade::in;return;}
        auto* next=pending_.exchange(nullptr,std::memory_order_acq_rel);
        if(next&&stamp.epoch&&(stamp.epoch!=automationEpoch_||next->generation>stamp.generation)){
            // Return to the existing mailbox, or retire if superseded. No
            // second queue and no waiting for the control publisher.
            RackGraph* empty=nullptr;
            if(!pending_.compare_exchange_strong(empty,next,std::memory_order_acq_rel))retire(next);
            next=nullptr;
        }
        if(!next)return;
        if(rendered_&&!sameTopology(*active_,*next)){staged_=next;quantumFade_=Fade::out;}
        else{activate(next);quantumGraphChanged_=true;}
    }
public:
    // A discarded partial input quantum has selected a graph already.
    // Retain its transition until a complete quantum actually renders.
    ControlReport renderQuantum(QuantumStream::Block& block, std::span<const ControlPoint> controls = {}, std::optional<double> bpm = {}, std::optional<float> masterOverride = {}, std::span<const AutomationPoint> automation = {}, ControlReport* automationResult = nullptr, HostLaneBus* hostBus = nullptr, const HostLaneBus::Batch* hostEvents = nullptr, std::optional<bool> hostBypass = {}) noexcept {
        beginQuantum(hostEvents?hostEvents->graph:HostLaneBus::GraphStamp{});
        const auto fade=quantumFade_;const bool graphChanged=quantumGraphChanged_||active_->generation!=activated_.load(std::memory_order_relaxed);
        const bool freshTimeline=!rendered_;
        quantumPrepared_=false;bool valuesChanged=false;
        // A retained renderer selected after stop must not reuse old history.
        for(const auto& entry:active_->entries)entry.module->ensureTimeline(triggerTimeline());
        const float tempo = bpm && validTempo(*bpm) ? static_cast<float>(*bpm) : tempo_;
        if(freshTimeline || (graphChanged&&(!hostBus_||quantumTopologyChanged_)) || tempo!=tempo_) {
            for(const auto& entry:active_->entries)if(!entry.module->failed())entry.module->setTempo(tempo);
        }
        tempo_=tempo;
        for(const auto& entry:active_->entries)entry.module->drainRequests(valuesChanged);
        ControlReport report;
        if (controls.size() > maxControlPoints) {
            report.rejected = controls.size(); report.overBudget = true;
        } else {
            for (const auto& c : controls) {
                bool accepted = false;
                if (c.generation == active_->generation && std::isfinite(c.value)) {
                    for (const auto& entry : active_->entries) {
                        if (entry.module->id() != c.moduleId) continue;
                        accepted = entry.module->applyControl(c.key, c.value, valuesChanged);
                        break;
                    }
                }
                if (accepted) ++report.accepted; else ++report.rejected;
            }
        }
        // Host events run after pending UI requests at this quantum boundary.
        // Never dispatch an event to a replacement with a recycled public ID.
        ControlReport automationReport;
        if (automation.size() > maxAutomationPoints) {
            automationReport.rejected = automation.size(); automationReport.overBudget = true;
        } else for (const auto& event : automation) {
            bool accepted = false;
            const auto& t = event.target;
            if (t.epoch && t.epoch == automationEpoch_ && t.moduleId && t.incarnation && std::isfinite(event.value)) {
                for (const auto& entry : active_->entries) {
                    auto& m = *entry.module;
                    if (m.id() != t.moduleId || m.incarnation() != t.incarnation) continue;
                    const auto& values = m.audioValues();
                    for (std::size_t k = 0; k < values.count; ++k) {
                        if (values.values[k].key != t.key) continue;
                        accepted = m.applyControl(t.key, event.value, valuesChanged);
                        break;
                    }
                    break;
                }
            }
            if (accepted) ++automationReport.accepted; else ++automationReport.rejected;
        }
        if (automationResult) *automationResult = automationReport;
        // Host lanes use a latest-value mailbox. Missing (not yet active)
        // incarnations remain pending until the next input quantum.
        std::array<bool,HostLaneBus::capacity> consumed{};
        std::array<std::optional<float>,HostLaneBus::capacity> rejectedActual{};
        if(hostBus&&hostEvents&&hostEvents->count<=HostLaneBus::capacity)for(std::size_t i=0;i<hostEvents->count;++i){
            const auto& event=hostEvents->events[i];const auto& t=event.target;
            // The captured route and selected graph are immutable for this
            // quantum. A later route publication cannot revoke one setter.
            if(t.epoch!=automationEpoch_)continue;
            for(const auto& entry:active_->entries){auto& m=*entry.module;
                if(m.id()!=t.id||m.incarnation()!=t.incarnation)continue;
                // A failed renderer cannot accept a setter. Keep the latest
                // desired value pending for save/recovery rather than reject it.
                if(m.failed())break;
                const auto& values=m.audioValues();
                for(std::size_t k=0;k<values.count;++k)if(values.values[k].key==t.key){
                    if(!m.applyControl(t.key,event.value,valuesChanged)){if(!m.failed())rejectedActual[i]=values.values[k].value;}
                    break;
                }
                consumed[i]=!m.failed();break;
            }
        }
        for(const auto& entry:active_->entries)entry.module->drainTriggers();
        if(graphChanged || valuesChanged) {
            auto& snapshot=values_.write();snapshot.count=0;
            for(const auto& entry:active_->entries) {
                const auto& src=entry.module->audioValues();
                if(!src.incarnation) continue;
                auto& dest=snapshot.modules[snapshot.count++];
                dest.incarnation=src.incarnation;dest.count=src.count;
                for(std::size_t i=0;i<src.count;++i){dest.values[i]=src.values[i];dest.completed[i]=src.completed[i];dest.rejected[i]=src.rejected[i];}
            }
            values_.publish();
        }
        // Publish the actual value mirror before acknowledging host events.
        if(hostBus&&hostEvents&&hostEvents->count<=HostLaneBus::capacity)for(std::size_t i=0;i<hostEvents->count;++i)
            if(consumed[i])hostBus->acknowledge(hostEvents->events[i],rejectedActual[i]);
        if(graphChanged) activated_.store(active_->generation,std::memory_order_release);
        for(auto& sample:block)sample=finiteSample(sample);
        const auto dry = block;
        for (const auto& entry : active_->entries) entry.module->process(block, entry.bypass, freshTimeline);
        const float target = masterOverride && std::isfinite(*masterOverride) && *masterOverride>=0 && *masterOverride<=1 ? *masterOverride : active_->masterWet;
        const float start = rendered_ && fade != Fade::declick ? masterWet_ : target;
        for (std::size_t frame = 0; frame < QuantumStream::frames; ++frame) {
            const float t = static_cast<float>(frame + 1) / QuantumStream::frames;
            const float bridge = fade == Fade::out ? 1.0f - t : fade == Fade::in ? t : 1.0f;
            const float w = (frame + 1 == QuantumStream::frames ? target : start + (target - start) * t) * bridge;
            for (std::size_t ch = 0; ch < 2; ++ch) {
                auto i = frame * 2 + ch;
                if (w == 0.0f) block[i] = dry[i];
                else if (w != 1.0f) block[i] = mixFinite(dry[i],block[i],w);
            }
        }
        // Hosted bypass belongs to the same input cohort as graph/master. Mix
        // before the 64-frame adapter delay, not against the preceding output.
        const bool wasFullyDry=hostBypassWet_==0.f;
        if(hostBypass){
            const float targetWet=*hostBypass?0.f:1.f;
            if(!rendered_)hostBypassWet_=targetWet;
            for(std::size_t frame=0;frame<QuantumStream::frames;++frame){
                if(hostBypassWet_<targetWet)hostBypassWet_=std::min(targetWet,hostBypassWet_+1.f/64);
                else if(hostBypassWet_>targetWet)hostBypassWet_=std::max(targetWet,hostBypassWet_-1.f/64);
                for(std::size_t ch=0;ch<2;++ch){const auto i=frame*2+ch;block[i]=mixFinite(dry[i],block[i],hostBypassWet_);}
            }
        }
        // Crossfade the effect residual, not the dry waveform. Holding the
        // previous absolute sample distorts even an identity/zero-wet graph.
        // The dry signal remains continuous and a new graph renders immediately.
        // Endpoint is exactly the new result, with no second DSP render.
        if(fade==Fade::declick&&!(hostBypass&&*hostBypass&&wasFullyDry)){
            constexpr double limit=std::numeric_limits<float>::max();
            for(std::size_t frame=0;frame<QuantumStream::frames;++frame){
                const float t=static_cast<float>(frame)/static_cast<float>(QuantumStream::frames-1);
                for(std::size_t ch=0;ch<2;++ch){const auto i=frame*2+ch;
                    const float prior=static_cast<float>(std::clamp(static_cast<double>(dry[i])+lastResidual_[ch],-limit,limit));
                    block[i]=mixFinite(prior,block[i],t);
                }
            }
        }
        lastResidual_={static_cast<double>(block[block.size()-2])-dry[dry.size()-2],static_cast<double>(block.back())-dry.back()};
        masterWet_ = target;
        rendered_ = true;
        return report;
    }
private:
    static_assert(std::atomic<RackGraph*>::is_always_lock_free);
    static void freezeRequests(RackGraph& graph)noexcept {for(auto& e:graph.entries)e.requests=e.module->readRequests();}
    static bool sameTopology(const RackGraph& a, const RackGraph& b) noexcept {
        if (a.entries.size() != b.entries.size()) return false;
        for (std::size_t i = 0; i < a.entries.size(); ++i)
            if (a.entries[i].module.get() != b.entries[i].module.get()) return false;
        return true;
    }
    void retire(RackGraph* old)noexcept {
        const auto w=retireWrite_.load(std::memory_order_relaxed);retired_[w]=old;
        retireWrite_.store((w+1)%(retirementCapacity+1),std::memory_order_release);
    }
    void activate(RackGraph* next) noexcept {retire(std::exchange(active_,next));}
    static_assert(std::atomic<std::uint64_t>::is_always_lock_free);
    // Non-RT construction only. Do not reuse tokens across runtime rebuilds or
    // independent plugin instances; fail closed if the token space is exhausted.
    static inline std::atomic<std::uint64_t> nextAutomationEpoch_{1};
    static std::uint64_t allocateAutomationEpoch() noexcept {
        auto n=nextAutomationEpoch_.load(std::memory_order_relaxed);
        while(n!=UINT64_MAX) {
            if(nextAutomationEpoch_.compare_exchange_weak(n,n+1,std::memory_order_relaxed))return n;
        }
        return 0;
    }
    const std::uint64_t automationEpoch_=allocateAutomationEpoch();
    ValueMailbox values_;
    std::atomic<std::uint64_t> activated_{0};
    std::uint64_t lastSubmitted_ = 0;
    enum class Fade {none,out,in,declick};
    std::array<double,2> lastResidual_{};
    Fade quantumFade_=Fade::none;
    bool quantumPrepared_=false,quantumGraphChanged_=false,quantumTopologyChanged_=false;
    RackGraph* staged_ = nullptr; // audio only; reserved retirement slot while staged
    bool rendered_ = false;
    std::atomic<std::uint64_t> timeline_{1};
    RackGraph* active_; // audio only until quiescent destruction
    HostLaneBus* hostBus_{};
    std::array<std::unique_ptr<RackGraph>,retirementCapacity> hostGraphs_{};
    RackGraph* prepared_{}; // serialized control owner
    RackGraph* published_{}; // serialized control owner
    std::atomic<RackGraph*> hostActive_{nullptr};
    std::atomic<RackGraph*> pending_{nullptr};
    std::array<RackGraph*,retirementCapacity+1> retired_{};
    std::atomic<unsigned> retireWrite_{0};
    unsigned retireRead_=0,outstanding_=0; // control producer only
    float hostBypassWet_ = 1.0f;
    float masterWet_ = 1.0f;
    float tempo_ = 120.0f;
};
} // namespace retrorack
