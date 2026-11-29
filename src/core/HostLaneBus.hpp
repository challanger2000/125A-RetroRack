#pragma once
#include "ParameterDomain.hpp"
#include <atomic>
#include <optional>
#include <limits>

namespace retrorack {
// Single serialized non-RT publisher and a single audio reader. Host parameter
// writers touch only atomic cells. No pointers to modules cross the boundary.
class HostLaneBus final {
public:
    static constexpr std::size_t capacity=144;
    struct Target {
        std::uint64_t epoch{},id{},incarnation{};
        std::uint32_t key{};
        bool operator==(const Target&)const=default;
    };
    struct Binding {Target target;ParameterDomain domain;float seed{};};
    using Bindings=std::array<std::optional<Binding>,capacity>;
    struct Event {Target target;float value{};std::size_t lane{};std::uint64_t word{};};
    struct Batch {std::array<Event,capacity> events{};std::size_t count{};};
private:
    struct Route {std::optional<Binding> binding;std::uint32_t revision{};};
    using Table=std::array<Route,capacity>;
    struct Cell {std::atomic<std::uint64_t> desired{},acknowledged{};std::atomic<bool> corrected{false};};
    static_assert(std::atomic<std::uint64_t>::is_always_lock_free && std::atomic<unsigned>::is_always_lock_free && std::atomic<bool>::is_always_lock_free);
    std::array<Cell,capacity> cells_{};
    Table control_{};
    std::array<Table,3> tables_{};
    static constexpr unsigned dirty=4,mask=3;
    std::atomic<unsigned> middle_{1};
    unsigned write_=2,read_=0;
    static std::uint32_t revision(std::uint64_t word)noexcept{return static_cast<std::uint32_t>(word>>32);}
    static std::uint64_t pack(std::uint32_t r,float value)noexcept{return (std::uint64_t(r)<<32)|std::bit_cast<std::uint32_t>(value);}
    static float value(std::uint64_t word)noexcept{return std::bit_cast<float>(static_cast<std::uint32_t>(word));}
    static bool valid(const Binding& b)noexcept{return b.target.epoch&&b.target.id&&b.target.incarnation&&b.target.key==b.domain.key&&b.domain.valid()&&b.domain.kind!=ParameterKind::trigger&&std::isfinite(b.seed)&&b.seed>=0&&b.seed<=1;}
    static bool same(const std::optional<Binding>& a,const std::optional<Binding>& b)noexcept {
        if(!a||!b)return !a&&!b;
        const auto& x=a->domain;const auto& y=b->domain;
        return a->target==b->target&&x.kind==y.kind&&x.minimum==y.minimum&&x.maximum==y.maximum&&x.choices==y.choices;
    }
    void captureTable(const Table& table,Batch& batch)const noexcept {
        batch.count=0;
        for(std::size_t i=0;i<capacity;++i){const auto& route=table[i];if(!route.binding)continue;
            const auto word=cells_[i].desired.load(std::memory_order_acquire);
            if(revision(word)!=route.revision||word==cells_[i].acknowledged.load(std::memory_order_acquire))continue;
            if(auto native=route.binding->domain.fromNormalized(value(word)))batch.events[batch.count++]={route.binding->target,*native,i,word};
        }
    }
public:
    // Host writers: bounded CAS, never cross a control-side binding revision.
    // Failure is explicit if a binding replacement or competing writer wins.
    bool set(std::size_t lane,float normalized)noexcept {
        if(lane>=capacity||!std::isfinite(normalized)||normalized<0||normalized>1)return false;
        auto& cell=cells_[lane].desired;auto old=cell.load(std::memory_order_acquire);const auto rev=revision(old);
        for(unsigned tries=0;tries<4;++tries){if(revision(old)!=rev)return false;
            if(cell.compare_exchange_weak(old,pack(rev,normalized),std::memory_order_acq_rel,std::memory_order_acquire))return true;}
        return false;
    }
    float get(std::size_t lane)const noexcept{return lane<capacity?value(cells_[lane].desired.load(std::memory_order_acquire)):0.f;}
    // Control owner only. Seeds do not generate DSP events; exact native state
    // is preserved (normalization can otherwise introduce round-trip error).
    bool publish(const Bindings& bindings)noexcept {
        bool changed=false;
        for(std::size_t i=0;i<capacity;++i){if(bindings[i]&&!valid(*bindings[i]))return false;
            if(!same(control_[i].binding,bindings[i])){if(control_[i].revision==UINT32_MAX)return false;changed=true;}}
        if(!changed)return true;
        for(std::size_t i=0;i<capacity;++i){auto& route=control_[i];if(same(route.binding,bindings[i]))continue;
            ++route.revision;route.binding=bindings[i];const auto seed=pack(route.revision,route.binding?route.binding->seed:0.f);
            // Old in-flight events cannot acknowledge a new revision.
            cells_[i].corrected.store(false,std::memory_order_release);
            cells_[i].acknowledged.store(seed,std::memory_order_release);
            cells_[i].desired.store(seed,std::memory_order_release);
        }
        tables_[write_]=control_;write_=middle_.exchange(write_|dirty,std::memory_order_acq_rel)&mask;return true;
    }
    bool consumeCorrection(std::size_t lane)noexcept{return lane<capacity&&cells_[lane].corrected.exchange(false,std::memory_order_acq_rel);}
    // Audio owner only: call at the START of an input quantum, not after its
    // last sample. A pending event is retried until the exact target is active.
    void capture(Batch& batch)noexcept {
        if(middle_.load(std::memory_order_acquire)&dirty)read_=middle_.exchange(read_,std::memory_order_acq_rel)&mask;
        captureTable(tables_[read_],batch);
    }
    // Control owner only: take before reading the audio value mirror when saving.
    void capturePending(Batch& batch)const noexcept{captureTable(control_,batch);}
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
                if(cell.desired.compare_exchange_strong(expected,corrected,std::memory_order_acq_rel,std::memory_order_acquire)){word=corrected;cell.corrected.store(true,std::memory_order_release);}
            }
        }
        auto& ack=cell.acknowledged;auto prior=ack.load(std::memory_order_acquire);
        if(revision(prior)==revision(event.word))ack.compare_exchange_strong(prior,word,std::memory_order_release,std::memory_order_relaxed);
    }
};
}
