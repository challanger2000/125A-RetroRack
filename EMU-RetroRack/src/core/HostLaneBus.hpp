#pragma once
#include "ParameterDomain.hpp"
#include <atomic>
#include <optional>
#include <limits>
#include <thread>

namespace retrorack {
struct RackGraph;
// Single audio owner, serialized control producers. Control builds a complete
// inactive snapshot and publishes it with CAS. The audio owner reserves the
// publication token before copying/committing, never waits for a control writer,
// and cannot observe a partly constructed control snapshot. All value slots
// are atomic because non-RT readers may overlap reuse of an old audio slot.
class HostLaneBus final {
public:
    static constexpr std::size_t capacity=144;
    static constexpr std::size_t masterSlot=capacity,bypassSlot=capacity+1,hostCapacity=capacity+2;
    struct Globals {float master=1.f,bypass=0.f;};
    struct Input {std::array<float,hostCapacity> values{};std::array<std::uint32_t,hostCapacity> revisions{};};
    struct Target {
        std::uint64_t epoch{},id{},incarnation{};
        std::uint32_t key{};
        bool operator==(const Target&)const=default;
    };
    struct Binding {Target target;ParameterDomain domain;float seed{};std::optional<float> nativeSeed{};};
    using Bindings=std::array<std::optional<Binding>,capacity>;
    struct GraphStamp {std::uint64_t epoch{},generation{};RackGraph* graph{};bool operator==(const GraphStamp&)const=default;};
    struct Event {Target target;float value{};std::size_t lane{};std::uint64_t word{},request{};};
    struct Batch {std::array<Event,capacity> events{};std::size_t count{};Globals globals{};GraphStamp graph{};};
    static constexpr std::uint64_t anyRevision=UINT64_MAX;
    struct Write {std::size_t lane{};float normalized{};std::uint64_t expectedRevision=anyRevision;};
    enum class Commit {accepted,partial,stale,invalid,wrongOwner};
private:
    struct Route {std::optional<Binding> binding;std::uint32_t revision{};};
    struct Table {std::array<Route,capacity> lanes{};GraphStamp graph{};
        Route& operator[](std::size_t i)noexcept{return lanes[i];}
        const Route& operator[](std::size_t i)const noexcept{return lanes[i];}
    };
    struct Words {std::array<std::uint64_t,hostCapacity> values{},requests{};
        std::uint64_t& operator[](std::size_t i)noexcept{return values[i];}
        std::uint64_t operator[](std::size_t i)const noexcept{return values[i];}
    };
    struct Slot {std::array<std::atomic<std::uint64_t>,hostCapacity> words{},requests{};};
    struct Ack {std::atomic<std::uint64_t> word{};std::atomic<bool> corrected{false};};
    static_assert(std::atomic<std::uint64_t>::is_always_lock_free && std::atomic<bool>::is_always_lock_free);
    // token: bits 0-1 value slot, bit 2 route table, bit 3 audio reservation,
    // upper 60 bits monotonic publication generation (practically unbounded).
    static constexpr std::uint64_t busy=8,routeBit=4,lowMask=15,generation=16;
    mutable std::atomic<std::uint64_t> token_{2};
    mutable std::atomic_flag controlBusy_{};
    std::atomic<RackGraph*> pinnedGraph_{nullptr};
    static_assert(std::atomic<RackGraph*>::is_always_lock_free);
    std::array<Slot,4> slots_{}; // 0/1 audio, 2/3 control
    std::array<Table,2> routes_{};
    std::array<Ack,capacity> acknowledgements_{};
    static std::size_t slot(std::uint64_t t)noexcept{return static_cast<std::size_t>(t&3);}
    static std::size_t routeIndex(std::uint64_t t)noexcept{return (t&routeBit)?1u:0u;}
    static std::uint64_t nextToken(std::uint64_t t,std::size_t s,std::size_t r)noexcept{return ((t&~lowMask)+generation)|s|(r?routeBit:0);}
    static std::size_t nextAudioSlot(std::uint64_t t)noexcept{return slot(t)==0?1u:0u;}
    static std::size_t nextControlSlot(std::uint64_t t)noexcept{return slot(t)==2?3u:2u;}
    static std::uint32_t revision(std::uint64_t word)noexcept{return static_cast<std::uint32_t>(word>>32);}
    static std::uint64_t pack(std::uint32_t r,float value)noexcept{return (std::uint64_t(r)<<32)|std::bit_cast<std::uint32_t>(value);}
    static float value(std::uint64_t word)noexcept{return std::bit_cast<float>(static_cast<std::uint32_t>(word));}
    class ControlScope final {
        const HostLaneBus& bus_; bool acquired_;
    public:
        explicit ControlScope(const HostLaneBus& b,bool wait)noexcept:bus_(b),acquired_(!b.controlBusy_.test_and_set()){
            while(wait&&!acquired_){std::this_thread::yield();acquired_=!b.controlBusy_.test_and_set();}
        }
        ~ControlScope(){if(acquired_)bus_.controlBusy_.clear();}
        explicit operator bool()const noexcept{return acquired_;}
        ControlScope(const ControlScope&)=delete;
        ControlScope& operator=(const ControlScope&)=delete;
    };
    class AudioScope final {
        const HostLaneBus& bus_; bool acquired_;
    public:
        const std::uint64_t start;
        explicit AudioScope(const HostLaneBus& b)noexcept:bus_(b),acquired_(false),start(b.token_.fetch_or(busy)){acquired_=(start&busy)==0;}
        ~AudioScope(){if(acquired_)bus_.token_.fetch_and(~busy);}
        explicit operator bool()const noexcept{return acquired_;}
        void publish(std::uint64_t t)noexcept{bus_.token_.store(t);acquired_=false;}
        AudioScope(const AudioScope&)=delete;
        AudioScope& operator=(const AudioScope&)=delete;
    };
    void readWords(std::uint64_t t,Words& words)const noexcept {for(std::size_t i=0;i<hostCapacity;++i){words[i]=slots_[slot(t)].words[i].load();words.requests[i]=slots_[slot(t)].requests[i].load();}}
    void writeWords(std::size_t s,const Words& words)noexcept {for(std::size_t i=0;i<hostCapacity;++i){slots_[s].words[i].store(words[i]);slots_[s].requests[i].store(words.requests[i]);}}
    // Control holds the route-table guard; it can safely retry if an audio
    // publication reused a value slot during the copy. A reservation without
    // publication does not invalidate a read of the immutable current slot.
    bool readStable(Words& words,std::uint64_t& t,unsigned attempts)const noexcept {
        for(unsigned i=0;i<attempts;++i){t=token_.load();readWords(t,words);if((token_.load()&~busy)==(t&~busy))return true;if(attempts>1)std::this_thread::yield();}return false;
    }
    std::uint64_t readWord(std::size_t lane)const noexcept {
        if(lane>=hostCapacity)return 0;
        // Public parameter getters are non-RT. All DSP reads use AudioScope.
        for(;;){const auto t=token_.load();const auto w=slots_[slot(t)].words[lane].load();if((token_.load()&~busy)==(t&~busy))return w;std::this_thread::yield();}
    }
    static bool valid(const Binding& b)noexcept{return b.target.epoch&&b.target.id&&b.target.incarnation&&b.target.key==b.domain.key&&b.domain.valid()&&b.domain.kind!=ParameterKind::trigger&&std::isfinite(b.seed)&&b.seed>=0&&b.seed<=1&&(!b.nativeSeed||b.domain.accepts(*b.nativeSeed));}
    static bool same(const std::optional<Binding>& a,const std::optional<Binding>& b)noexcept {
        if(!a||!b)return !a&&!b;
        const auto& x=a->domain;const auto& y=b->domain;
        return a->target==b->target&&x.kind==y.kind&&x.minimum==y.minimum&&x.maximum==y.maximum&&x.choices==y.choices;
    }
    static std::optional<float> native(const Binding& binding,std::uint64_t word)noexcept {
        if(binding.nativeSeed&&value(word)==binding.seed)return binding.nativeSeed;
        return binding.domain.fromNormalized(value(word));
    }
    static std::uint64_t seed(const Route& r)noexcept{return pack(r.revision,r.binding?r.binding->seed:0.f);}
    void captureTable(const Table& table,const Words& words,Batch& batch,bool all=false)const noexcept {
        batch.count=0;batch.globals={value(words[masterSlot]),value(words[bypassSlot])};batch.graph=table.graph;
        for(std::size_t i=0;i<capacity;++i){const auto& route=table[i];if(!route.binding)continue;
            const auto word=words[i];if(revision(word)!=route.revision)continue;
            if(!all){const auto ack=acknowledgements_[i].word.load();if(word==(revision(ack)==route.revision?ack:seed(route)))continue;}
            if(auto v=native(*route.binding,word))batch.events[batch.count++]={route.binding->target,*v,i,word,words.requests[i]};
        }
    }
    static bool validWrite(const Write& w)noexcept{return w.lane<hostCapacity&&std::isfinite(w.normalized)&&w.normalized>=0&&w.normalized<=1;}
    static bool validWrites(std::span<const Write> writes)noexcept{if(writes.size()>hostCapacity)return false;for(const auto& w:writes)if(!validWrite(w))return false;return true;}
    static bool matches(const Words& words,const Write& w)noexcept{return w.expectedRevision==anyRevision||revision(words[w.lane])==w.expectedRevision;}
    static void apply(Words& words,const Write& w,std::uint64_t request)noexcept{
        words[w.lane]=pack(revision(words[w.lane]),w.normalized);words.requests[w.lane]=request;
    }
    static std::uint64_t requestId(std::uint64_t t)noexcept{return (t&~lowMask)+generation;}
    // Non-RT producer prepares a whole inactive candidate, then CAS commits
    // only if the audio owner has not reserved or replaced the source token.
    // A preempted control producer cannot obstruct or reject audio commits.
    bool controlWrite(std::span<const Write> writes,bool wait)noexcept {
        if(!validWrites(writes))return false;
        ControlScope guard(*this,wait);if(!guard)return false;
        do{auto t=token_.load();if(!(t&busy)){
                Words words{};readWords(t,words);
                if(token_.load()==t){for(const auto& w:writes)if(!matches(words,w))return false;
                    for(const auto& w:writes)apply(words,w,requestId(t));
                    const auto s=nextControlSlot(t);writeWords(s,words);
                    if(token_.compare_exchange_strong(t,nextToken(t,s,routeIndex(t))))return true;
                }
            }
            if(!wait)return false;
            std::this_thread::yield();
        }while(true);
    }
public:
    HostLaneBus()noexcept{slots_[2].words[masterSlot].store(pack(1,1.f));slots_[2].words[bypassSlot].store(pack(1,0.f));}
    // Audio owner, before external host queue methods. No control-side
    // writer can invalidate a capture or cause the valid group to be dropped.
    bool captureInput(Input& input)const noexcept {
        AudioScope guard(*this);if(!guard)return false;
        for(std::size_t i=0;i<hostCapacity;++i){const auto w=slots_[slot(guard.start)].words[i].load();input.values[i]=value(w);input.revisions[i]=revision(w);}return true;
    }
    // Direct AudioProcessorParameter setter compatibility: bounded try only.
    // Actual VST3 process uses commitAudio; explicit UI/controller uses controlWrite.
    bool setHostValue(std::size_t lane,float normalized)noexcept{const Write w{lane,normalized};return controlWrite(std::span(&w,1),false);}
    bool setControlValue(std::size_t lane,float normalized)noexcept{const Write w{lane,normalized};return controlWrite(std::span(&w,1),true);}
    bool setControlBatch(std::span<const Write> writes)noexcept{return controlWrite(writes,true);}
    bool set(std::size_t lane,float normalized)noexcept{return lane<capacity&&setControlValue(lane,normalized);}
    // One coherent audio transaction, with optional simultaneous DSP capture.
    // Only stale routing/invalid input/wrong audio owner can reject a group.
    // Strict batch for callers requiring all-or-nothing; timed host curves may
    // cancel only obsolete targets, never unrelated still-valid writes.
    Commit commitAudio(std::span<const Write> writes,Batch* captured=nullptr,std::uint64_t projectRevision=anyRevision,std::array<bool,hostCapacity>* applied=nullptr)noexcept {
        if(applied)applied->fill(false);
        if(!validWrites(writes))return Commit::invalid;
        AudioScope guard(*this);if(!guard)return Commit::wrongOwner;
        Words words{};readWords(guard.start,words);
        if(projectRevision!=anyRevision&&revision(words[masterSlot])!=projectRevision)return Commit::stale;
        bool partial=false;
        for(const auto& w:writes)if(!matches(words,w)){if(!applied)return Commit::stale;partial=true;}
        for(const auto& w:writes)if(matches(words,w)){apply(words,w,requestId(guard.start));if(applied)(*applied)[w.lane]=true;}
        if(captured){captureTable(routes_[routeIndex(guard.start)],words,*captured);pinnedGraph_.store(captured->graph.graph);}
        const auto s=nextAudioSlot(guard.start);writeWords(s,words);guard.publish(nextToken(guard.start,s,routeIndex(guard.start)));return partial?Commit::partial:Commit::accepted;
    }
    bool setBatch(std::span<const Write> writes)noexcept{return commitAudio(writes)==Commit::accepted;}
    std::uint32_t bindingRevision(std::size_t lane)const noexcept{return revision(readWord(lane));}
    float get(std::size_t lane)const noexcept{return value(readWord(lane));}
    // A control-only request changes the graph's immutable request image,
    // not any lane binding/value. Publish the exact graph with the current
    // values using the same token; no extra RT queue or value-slot copy.
    void publishGraph(GraphStamp graph)noexcept {
        ControlScope guard(*this,true);
        const auto r=routeIndex(token_.load());auto& next=routes_[1-r];next=routes_[r];next.graph=graph;
        for(;;){auto t=token_.load();if(t&busy){std::this_thread::yield();continue;}
            if(token_.compare_exchange_strong(t,nextToken(t,slot(t),1-r)))return;
        }
    }
    bool publish(const Bindings& bindings,bool preserveRecoveryWrites=false,bool preserveAcrossEpoch=false,std::optional<Globals> resetGlobals={},std::optional<GraphStamp> graph={})noexcept {
        ControlScope guard(*this,true);
        const auto r=routeIndex(token_.load());const auto& old=routes_[r];auto& next=routes_[1-r];next=old;
        if(resetGlobals&&(!std::isfinite(resetGlobals->master)||resetGlobals->master<0||resetGlobals->master>1||!std::isfinite(resetGlobals->bypass)||resetGlobals->bypass<0||resetGlobals->bypass>1))return false;
        std::array<bool,capacity> changed{},preserve{};bool any=resetGlobals.has_value();
        if(graph&&*graph!=old.graph){next.graph=*graph;any=true;}
        for(std::size_t i=0;i<capacity;++i){if(bindings[i]&&!valid(*bindings[i]))return false;
            if(same(old[i].binding,bindings[i]))continue;
            if(old[i].revision==UINT32_MAX)return false;
            changed[i]=true;any=true;
            const auto& a=old[i].binding;const auto& b=bindings[i];
            preserve[i]=preserveRecoveryWrites&&a&&b&&(preserveAcrossEpoch||a->target.epoch==b->target.epoch)&&a->target.id==b->target.id&&a->target.key==b->target.key;
            next[i]={b,old[i].revision+1};
        }
        if(!any)return true;
        for(;;){auto t=token_.load();if(t&busy){std::this_thread::yield();continue;}
            Words words{};readWords(t,words);if(token_.load()!=t)continue;
            if(resetGlobals){if(revision(words[masterSlot])==UINT32_MAX||revision(words[bypassSlot])==UINT32_MAX)return false;
                words[masterSlot]=pack(revision(words[masterSlot])+1,resetGlobals->master);words[bypassSlot]=pack(revision(words[bypassSlot])+1,resetGlobals->bypass);}
            for(std::size_t i=0;i<capacity;++i)if(changed[i]){words[i]=preserve[i]?pack(next[i].revision,value(words[i])):seed(next[i]);words.requests[i]=requestId(t);}
            const auto s=nextControlSlot(t);writeWords(s,words);
            if(token_.compare_exchange_strong(t,nextToken(t,s,1-r)))return true;
        }
    }
    bool consumeCorrection(std::size_t lane)noexcept{return lane<capacity&&acknowledgements_[lane].corrected.exchange(false);}
    // Single audio owner: stable and nonwaiting even during control preparation.
    RackGraph* pinnedGraph()const noexcept{return pinnedGraph_.load();}
    bool capture(Batch& batch)noexcept {
        AudioScope guard(*this);if(!guard){batch.count=0;return false;}
        Words words{};readWords(guard.start,words);captureTable(routes_[routeIndex(guard.start)],words,batch);pinnedGraph_.store(batch.graph.graph);return true;
    }
    void capturePending(Batch& batch)const noexcept {
        ControlScope guard(*this,true);Words words{};std::uint64_t t{};
        if(readStable(words,t,256))captureTable(routes_[routeIndex(t)],words,batch);else batch.count=0;
    }
    bool captureDesired(Batch& batch)const noexcept {
        ControlScope guard(*this,true);Words words{};std::uint64_t t{};
        if(!readStable(words,t,256)){batch.count=0;return false;}captureTable(routes_[routeIndex(t)],words,batch,true);return true;
    }
    bool current(const Event& event)const noexcept {
        if(event.lane>=capacity)return false;
        AudioScope guard(*this);return guard&&revision(slots_[slot(guard.start)].words[event.lane].load())==revision(event.word);
    }
    void acknowledge(const Event& event,std::optional<float> rejectedActual={})noexcept {
        if(event.lane>=capacity)return;
        AudioScope guard(*this);if(!guard)return;
        const auto currentWord=slots_[slot(guard.start)].words[event.lane].load();
        if(revision(currentWord)!=revision(event.word))return;
        auto word=event.word;auto& ack=acknowledgements_[event.lane];
        const auto& route=routes_[routeIndex(guard.start)][event.lane];
        if(rejectedActual){
            if(!route.binding)return;
            const auto normalized=route.binding->domain.toNormalized(*rejectedActual);if(!normalized)return;
            // A rejection confirms the OLD actual value, never the failed
            // request. Correct desired state only if this exact write survives.
            word=pack(route.revision,static_cast<float>(*normalized));ack.word.store(word);
            if(currentWord==event.word&&slots_[slot(guard.start)].requests[event.lane].load()==event.request){
                Words words{};readWords(guard.start,words);words[event.lane]=word;words.requests[event.lane]=requestId(guard.start);
                const auto s=nextAudioSlot(guard.start);writeWords(s,words);ack.corrected.store(true);
                guard.publish(nextToken(guard.start,s,routeIndex(guard.start)));
            }
            return;
        }
        ack.word.store(word);
    }
};
}
