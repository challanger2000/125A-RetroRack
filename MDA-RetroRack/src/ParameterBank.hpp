#pragma once
#include <array>
#include <atomic>
#include <bitset>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace mda_rack::automation {
// Fixed storage, immutable published snapshots, one CAS linearization point.
// A failed update publishes nothing. All callers must handle contention.
// No callback, allocation, or lock is allowed inside the publication path.
template<std::size_t N,std::size_t Slots=8> class ParameterBank {
    static_assert(N>0&&Slots>=3&&Slots<=256);
    static_assert(std::atomic<std::uint64_t>::is_always_lock_free);
    static_assert(std::atomic<unsigned>::is_always_lock_free);
public:
    struct State { unsigned epoch{1};std::array<float,N> values{}; };
    enum class Result { committed, conflict, invalid, stale };
private:
    struct Slot { std::atomic<unsigned> pins{}; State state{}; };
    std::array<Slot,Slots> slots{};
    std::atomic<std::uint64_t> published{256}; // revision 1, slot 0
    static constexpr unsigned slot(std::uint64_t token) noexcept {return unsigned(token&255);}
    static constexpr bool normalized(float v) noexcept {return std::isfinite(v)&&v>=0.f&&v<=1.f;}
    void release(unsigned i) noexcept {slots[i].pins.fetch_sub(1,std::memory_order_release);}
    // Pin only a live slot; validate the full token before touching its data.
    // A delayed reader may pin a recycled slot, but must never read its data
    // unless the non-reused publication token still matches.
    bool pin(std::uint64_t& token) noexcept {
        token=published.load(std::memory_order_acquire);
        auto& pins=slots[slot(token)].pins;
        auto count=pins.load(std::memory_order_relaxed);
        if(count==0||count==std::numeric_limits<unsigned>::max()||
           !pins.compare_exchange_strong(count,count+1,std::memory_order_acquire,std::memory_order_relaxed))return false;
        if(published.load(std::memory_order_acquire)!=token){release(slot(token));return false;}
        return true;
    }
    bool claim(unsigned& index) noexcept {
        for(unsigned i=0;i<Slots;++i){
            unsigned free=0;
            if(slots[i].pins.compare_exchange_strong(free,1,std::memory_order_acquire,std::memory_order_relaxed)){index=i;return true;}
        }
        return false;
    }
    template<class Change> Result update(unsigned expected,Change change,unsigned attempts) noexcept {
        for(unsigned attempt=0;attempt<attempts;++attempt){
            std::uint64_t token{};
            if(!pin(token))continue;
            const unsigned old=slot(token);
            if(slots[old].state.epoch!=expected){release(old);return Result::stale;}
            if(token>>8==std::numeric_limits<std::uint64_t>::max()>>8){release(old);return Result::invalid;}
            unsigned next=0;
            if(!claim(next)){release(old);continue;}
            slots[next].state=slots[old].state;
            change(slots[next].state);
            const auto replacement=((token>>8)+1)*256+next;
            if(published.compare_exchange_strong(token,replacement,std::memory_order_release,std::memory_order_relaxed)){
                release(old); // publication ownership
                release(old); // local reader pin
                return Result::committed;
            }
            release(next);release(old);
        }
        return Result::conflict;
    }
public:
    explicit ParameterBank(State initial={}) noexcept {slots[0].state=initial;slots[0].pins.store(1);}
    ParameterBank(const ParameterBank&)=delete;
    ParameterBank& operator=(const ParameterBank&)=delete;
    // A view pins one immutable revision. It never owns a heap object.
    // Do not keep views across callbacks in production: pinned old slots
    // reduce available writer capacity. The bank must outlive every view.
    class ReadView {
        friend class ParameterBank;
        ParameterBank* owner{};
        std::uint64_t token{};
        explicit ReadView(ParameterBank& bank,unsigned attempts) noexcept {
            for(unsigned i=0;i<attempts;++i)
                if(bank.pin(token)){owner=&bank;break;}
        }
    public:
        ReadView() noexcept=default;
        ReadView(const ReadView&)=delete;
        ReadView& operator=(const ReadView&)=delete;
        ReadView(ReadView&& other) noexcept :owner(other.owner),token(other.token){other.owner=nullptr;}
        ReadView& operator=(ReadView&& other) noexcept {
            if(this!=&other){reset();owner=other.owner;token=other.token;other.owner=nullptr;}
            return *this;
        }
        ~ReadView(){reset();}
        void reset() noexcept {if(owner){owner->release(slot(token));owner=nullptr;}}
        explicit operator bool() const noexcept {return owner!=nullptr;}
        const State* get() const noexcept {return owner?&owner->slots[slot(token)].state:nullptr;}
    };
    ReadView view(unsigned attempts=8) noexcept {return ReadView(*this,attempts);}
    bool readLane(unsigned lane,float& out,unsigned attempts=8) noexcept {
        if(lane>=N)return false;
        auto state=view(attempts);
        if(!state)return false;
        out=state.get()->values[lane];return true;
    }
    bool snapshot(State& out,unsigned attempts=8) noexcept {
        for(unsigned attempt=0;attempt<attempts;++attempt){
            std::uint64_t token{};
            if(!pin(token))continue;
            out=slots[slot(token)].state;
            release(slot(token));return true;
        }
        return false;
    }
    Result set(unsigned epoch,unsigned lane,float value,unsigned attempts=8,bool* modified=nullptr) noexcept {
        if(lane>=N||!normalized(value))return Result::invalid;
        bool changed=false;
        const auto result=update(epoch,[&](State& s){changed=s.values[lane]!=value;s.values[lane]=value;},attempts);
        if(result==Result::committed&&modified)*modified=changed;
        return result;
    }
    Result group(unsigned epoch,const std::array<float,N>& values,const std::bitset<N>& lanes,unsigned attempts=8,
                 std::bitset<N>* modified=nullptr) noexcept {
        for(unsigned i=0;i<N;++i)if(lanes[i]&&!normalized(values[i]))return Result::invalid;
        std::bitset<N> changed;
        const auto result=update(epoch,[&](State& s){
            changed.reset();
            for(unsigned i=0;i<N;++i)if(lanes[i]){changed.set(i,s.values[i]!=values[i]);s.values[i]=values[i];}
        },attempts);
        if(result==Result::committed&&modified)*modified=changed;
        return result;
    }
    Result recall(unsigned expected,const State& replacement,unsigned attempts=8) noexcept {
        if(expected==std::numeric_limits<unsigned>::max()||replacement.epoch!=expected+1)return Result::invalid;
        for(float v:replacement.values)if(!normalized(v))return Result::invalid;
        return update(expected,[&](State& s){s=replacement;},attempts);
    }
};
}
