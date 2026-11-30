#pragma once
#include "ParameterDomain.hpp"
#include <atomic>
#include <optional>
#include <limits>
#include <thread>

namespace retrorack {
// Single serialized non-RT publisher and a single audio reader. Host parameter
// writers touch only atomic cells. No pointers to modules cross the boundary.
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
    struct Event {Target target;float value{};std::size_t lane{};std::uint64_t word{};};
    struct Batch {std::array<Event,capacity> events{};std::size_t count{};Globals globals{};};
    static constexpr std::uint64_t anyRevision=UINT64_MAX;
    struct Write {std::size_t lane{};float normalized{};std::uint64_t expectedRevision=anyRevision;};
private:
    struct Route {std::optional<Binding> binding;std::uint32_t revision{};};
    using Table=std::array<Route,capacity>;
    struct Cell {std::atomic<std::uint64_t> desired{},acknowledged{};std::atomic<bool> corrected{false};};
    static_assert(std::atomic<std::uint64_t>::is_always_lock_free && std::atomic<unsigned>::is_always_lock_free && std::atomic<bool>::is_always_lock_free);
    std::array<Cell,hostCapacity> cells_{};
    // A group has ONE commit interval, also with competing producers.
    // Audio uses a single try-acquire (never waits); the non-RT publisher
    // may wait for the bounded in-memory writer. No external callbacks occur
    // under this guard. A rejected group has no side effects.
    std::atomic<unsigned> writers_{0};
    std::atomic<std::uint64_t> version_{0};
    class WriteScope final {
        HostLaneBus& bus_;
        bool acquired_=false;
    public:
        explicit WriteScope(HostLaneBus& bus,bool wait=false)noexcept:bus_(bus){
            do{unsigned idle=0;acquired_=bus_.writers_.compare_exchange_strong(idle,1);
                if(acquired_||!wait)break;
                std::this_thread::yield(); // only the serialized non-RT publisher
            }while(true);
        }
        explicit operator bool()const noexcept{return acquired_;}
        ~WriteScope(){if(acquired_){bus_.version_.fetch_add(1);bus_.writers_.store(0);}}
        WriteScope(const WriteScope&)=delete;
        WriteScope& operator=(const WriteScope&)=delete;
    };
    Table control_{};
    std::array<Table,3> tables_{};
    static constexpr unsigned dirty=4,mask=3;
    std::atomic<unsigned> middle_{1};
    unsigned write_=2,read_=0;
    static std::uint32_t revision(std::uint64_t word)noexcept{return static_cast<std::uint32_t>(word>>32);}
    static std::uint64_t pack(std::uint32_t r,float value)noexcept{return (std::uint64_t(r)<<32)|std::bit_cast<std::uint32_t>(value);}
    static float value(std::uint64_t word)noexcept{return std::bit_cast<float>(static_cast<std::uint32_t>(word));}
    static bool valid(const Binding& b)noexcept{return b.target.epoch&&b.target.id&&b.target.incarnation&&b.target.key==b.domain.key&&b.domain.valid()&&b.domain.kind!=ParameterKind::trigger&&std::isfinite(b.seed)&&b.seed>=0&&b.seed<=1&&(!b.nativeSeed||b.domain.accepts(*b.nativeSeed));}
    static bool same(const std::optional<Binding>& a,const std::optional<Binding>& b)noexcept {
        if(!a||!b)return !a&&!b;
        const auto& x=a->domain;const auto& y=b->domain;
        return a->target==b->target&&x.kind==y.kind&&x.minimum==y.minimum&&x.maximum==y.maximum&&x.choices==y.choices;
    }
    static std::optional<float> native(const Binding& binding,std::uint64_t word)noexcept {
        // Preserve the exact original/native seed, not a normalized round trip.
        if(binding.nativeSeed&&value(word)==binding.seed)return binding.nativeSeed;
        return binding.domain.fromNormalized(value(word));
    }
    void captureTable(const Table& table,Batch& batch,bool all=false)const noexcept {
        batch.count=0;
        batch.globals={get(masterSlot),get(bypassSlot)};
        for(std::size_t i=0;i<capacity;++i){const auto& route=table[i];if(!route.binding)continue;
            const auto word=cells_[i].desired.load();
            if(revision(word)!=route.revision)continue;
            if(!all){const auto ack=cells_[i].acknowledged.load();
                // Publication changes both cells. Never interpret an old seed
                // against an acknowledgement belonging to another revision.
                if(revision(ack)!=route.revision||word==ack)continue;}
            if(auto v=native(*route.binding,word))batch.events[batch.count++]={route.binding->target,*v,i,word};
        }
    }
    bool coherent(const Table& table,Batch& batch,bool all,unsigned attempts)const noexcept {
        for(unsigned i=0;i<attempts;++i){const auto v=version_.load();
            if(writers_.load()==0){
                captureTable(table,batch,all);
                if(writers_.load()==0&&version_.load()==v)return true;
            }
            // Only the serialized non-RT reader retries/yields. The audio
            // reader uses exactly one attempt and never calls yield.
            if(attempts>1)std::this_thread::yield();
        }
        batch.count=0;return false;
    }
    // Only the exclusive writer may change desired values. All validation
    // precedes stores, so nothing can invalidate a partially written batch.
    static bool validWrite(const Write& w)noexcept {
        return w.lane<hostCapacity&&std::isfinite(w.normalized)&&w.normalized>=0&&w.normalized<=1;
    }
    void storeOne(const Write& w)noexcept {
        auto& desired=cells_[w.lane].desired;
        desired.store(pack(revision(desired.load()),w.normalized));
    }
public:
    HostLaneBus()noexcept{cells_[masterSlot].desired.store(pack(1,1.f));cells_[bypassSlot].desired.store(pack(1,0.f));}
    // Capture values AND target revisions before invoking any host queue method.
    // One bounded attempt on the audio thread; a busy generation is rejected.
    bool captureInput(Input& input)const noexcept {
        const auto v=version_.load();if(writers_.load()!=0)return false;
        for(std::size_t i=0;i<hostCapacity;++i){const auto w=cells_[i].desired.load();input.values[i]=value(w);input.revisions[i]=revision(w);}
        return writers_.load()==0&&version_.load()==v;
    }
    bool setHostValue(std::size_t slot,float normalized)noexcept {
        const Write w{slot,normalized};if(!validWrite(w))return false;
        WriteScope transaction(*this);if(!transaction)return false;
        storeOne(w);return true;
    }
    // UI/controller path only; no waiting in process or parameter setValue.
    bool setControlValue(std::size_t slot,float normalized)noexcept {
        const Write w{slot,normalized};if(!validWrite(w))return false;
        WriteScope transaction(*this,true);storeOne(w);return true;
    }
    bool set(std::size_t lane,float normalized)noexcept {return lane<capacity&&setHostValue(lane,normalized);}
    // All values belonging to a host event group are published together for
    // snapshot purposes. A rejected write is reported, not silently hidden.
    bool setBatch(std::span<const Write> writes)noexcept {
        if(writes.size()>hostCapacity)return false;
        for(const auto& w:writes)if(!validWrite(w))return false;
        WriteScope transaction(*this);if(!transaction)return false;
        for(const auto& w:writes)if(w.expectedRevision!=anyRevision&&bindingRevision(w.lane)!=w.expectedRevision)return false;
        for(const auto& w:writes)storeOne(w);
        return true;
    }
    std::uint32_t bindingRevision(std::size_t lane)const noexcept{return lane<hostCapacity?revision(cells_[lane].desired.load()):0;}
    float get(std::size_t lane)const noexcept{return lane<hostCapacity?value(cells_[lane].desired.load(std::memory_order_acquire)):0.f;}
    // Control owner only. Seeds do not generate DSP events; exact native state
    // is preserved (normalization can otherwise introduce round-trip error).
    bool publish(const Bindings& bindings,bool preserveRecoveryWrites=false,bool preserveAcrossEpoch=false,std::optional<Globals> resetGlobals={})noexcept {
        if(resetGlobals&&(!std::isfinite(resetGlobals->master)||resetGlobals->master<0||resetGlobals->master>1||!std::isfinite(resetGlobals->bypass)||resetGlobals->bypass<0||resetGlobals->bypass>1||bindingRevision(masterSlot)==UINT32_MAX||bindingRevision(bypassSlot)==UINT32_MAX))return false;
        bool changed=resetGlobals.has_value();
        for(std::size_t i=0;i<capacity;++i){if(bindings[i]&&!valid(*bindings[i]))return false;
            if(!same(control_[i].binding,bindings[i])){if(control_[i].revision==UINT32_MAX)return false;changed=true;}}
        if(!changed)return true;
        WriteScope transaction(*this,true);
        if(resetGlobals){
            cells_[masterSlot].desired.store(pack(bindingRevision(masterSlot)+1,resetGlobals->master));
            cells_[bypassSlot].desired.store(pack(bindingRevision(bypassSlot)+1,resetGlobals->bypass));
        }
        for(std::size_t i=0;i<capacity;++i){auto& route=control_[i];if(same(route.binding,bindings[i]))continue;
            const bool preserve=preserveRecoveryWrites&&route.binding&&bindings[i]&&(preserveAcrossEpoch||route.binding->target.epoch==bindings[i]->target.epoch)&&route.binding->target.id==bindings[i]->target.id&&route.binding->target.key==bindings[i]->target.key;
            ++route.revision;route.binding=bindings[i];const auto seed=pack(route.revision,route.binding?route.binding->seed:0.f);
            // Old in-flight events cannot acknowledge a new revision.
            cells_[i].corrected.store(false,std::memory_order_release);
            cells_[i].acknowledged.store(seed);
            auto& desired=cells_[i].desired;
            if(preserve){
                // Non-RT publication: carry forward the last accepted write,
                // including writes racing construction of the replacement.
                desired.store(pack(route.revision,value(desired.load())));
            }else desired.store(seed);
        }
        tables_[write_]=control_;write_=middle_.exchange(write_|dirty,std::memory_order_acq_rel)&mask;return true;
    }
    bool consumeCorrection(std::size_t lane)noexcept{return lane<capacity&&cells_[lane].corrected.exchange(false,std::memory_order_acq_rel);}
    // Audio owner only: call at the START of an input quantum, not after its
    // last sample. A pending event is retried until the exact target is active.
    void capture(Batch& batch)noexcept {
        if(middle_.load(std::memory_order_acquire)&dirty)read_=middle_.exchange(read_,std::memory_order_acq_rel)&mask;
        coherent(tables_[read_],batch,false,1);
    }
    // Control owner only: take before reading the audio value mirror when saving.
    void capturePending(Batch& batch)const noexcept{coherent(control_,batch,false,64);}
    // Snapshot every bound value from ONE coherent host instant. Combining
    // pending values with a later audio mirror can fabricate parameter pairs.
    // Fail closed after bounded retries; never publish an invented state.
    bool captureDesired(Batch& batch)const noexcept{return coherent(control_,batch,true,256);}
    bool current(const Event& event)const noexcept {
        return event.lane<capacity&&revision(cells_[event.lane].desired.load(std::memory_order_acquire))==revision(event.word);
    }
    // Audio owner only, AFTER actual value publication (or definitive rejection).
    // Do not acknowledge missing/inactive targets; leave them pending for retry.
    void acknowledge(const Event& event,std::optional<float> rejectedActual={})noexcept {
        if(event.lane>=capacity)return;
        auto& cell=cells_[event.lane];auto word=event.word;
        // A rejected value must not remain advertised as the actual parameter.
        // Correct only the exact rejected request, never a later host write.
        const auto& route=tables_[read_][event.lane];
        if(rejectedActual&&route.binding&&route.revision==revision(event.word)){
            if(auto normalized=route.binding->domain.toNormalized(*rejectedActual)){
                auto expected=event.word;const auto corrected=pack(route.revision,static_cast<float>(*normalized));
                WriteScope transaction(*this);
                // Leave this rejected request unacknowledged on contention;
                // the next quantum retries it rather than storing a stale value.
                if(!transaction)return;
                if(cell.desired.compare_exchange_strong(expected,corrected)){word=corrected;cell.corrected.store(true,std::memory_order_release);}
            }
        }
        auto& ack=cell.acknowledged;auto prior=ack.load(std::memory_order_acquire);
        if(revision(prior)==revision(event.word))ack.compare_exchange_strong(prior,word,std::memory_order_release,std::memory_order_relaxed);
    }
};
}
