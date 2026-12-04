#pragma once
#include "PcmStorageBudget.hpp"
#include <atomic>
#include <bit>
#include <algorithm>
#include <cstdint>
#include <memory>
#include <new>
#include <span>
#include <vector>

namespace mda_snapshot {
// Research storage: one audio owner, one serialized control reader.
// Prepare/destroy only with both owners quiescent. No DSP or host integration.
class Storage {
    static constexpr std::size_t pageFrames=256;
    static_assert(std::atomic<uint32_t>::is_always_lock_free);
    static_assert(std::atomic<uint64_t>::is_always_lock_free);
    enum Phase : uint64_t { idle, requested, ready };
    static constexpr uint64_t phaseMask=3;
    static std::size_t backingBytes(std::size_t frames,std::size_t pages) {
        constexpr auto max=std::numeric_limits<std::size_t>::max();
        constexpr auto frameBytes=sizeof(std::atomic<uint32_t>)+sizeof(uint32_t);
        constexpr auto tagBytes=sizeof(std::atomic<uint64_t>);
        if(pages>max/tagBytes||frames>(max-pages*tagBytes)/frameBytes)throw std::bad_alloc{};
        return frames*frameBytes+pages*tagBytes;
    }
    const std::size_t capacity, pages;
    // Construct before, destroy after the arrays; failed construction rolls back.
    StorageReservation reservation;
    std::unique_ptr<std::atomic<uint32_t>[]> live;
    std::unique_ptr<uint32_t[]> frozen;
    std::unique_ptr<std::atomic<uint64_t>[]> tags;
    // A unique request token prevents cancelled work acknowledging a later request.
    std::atomic<uint64_t> state{idle};
    std::size_t length=0;
    unsigned seconds=0;
public:
    explicit Storage(std::size_t frames,StorageBudget& budget=processStorageBudget)
        :capacity(frames),pages(frames/pageFrames+(frames%pageFrames!=0)),
        reservation(budget,backingBytes(capacity,pages)),
        live(new std::atomic<uint32_t>[capacity]{}),frozen(new uint32_t[capacity]{}),
        tags(new std::atomic<uint64_t>[pages]{}) {}
    // Control owner only. A request requires service at an audio boundary,
    // or by the control owner when audio is demonstrably quiescent.
    bool request() noexcept {
        auto old=state.load();
        if((old&phaseMask)!=idle || (old>>2)==(UINT64_MAX>>2))return false;
        return state.compare_exchange_strong(old,(old+4)|requested);
    }
    // Audio owner only. A ticket may be held across boundary preparation.
    uint64_t pendingRequest() const noexcept {
        const auto token=state.load();
        return (token&phaseMask)==requested?token:0;
    }
    bool serviceWithDuration(uint64_t ticket,std::size_t frames,unsigned duration) noexcept {
        if(frames>capacity||(ticket&phaseMask)!=requested||state.load()!=ticket)return false;
        length=frames;seconds=duration;
        return state.compare_exchange_strong(ticket,(ticket&~phaseMask)|ready);
    }
    bool service(uint64_t ticket,std::size_t frames) noexcept { return serviceWithDuration(ticket,frames,0); }
    bool service(std::size_t frames) noexcept { return service(pendingRequest(),frames); }
    bool isIdle() const noexcept { return (state.load()&phaseMask)==idle; }
    // Serialized control owner, never during copy. Can discard a stopped-host
    // request or a snapshot that became ready concurrently with cancellation.
    bool cancel() noexcept {
        auto old=state.load();
        for(unsigned attempt=0;attempt<2;++attempt){
            if((old&phaseMask)==idle)return false;
            if(state.compare_exchange_strong(old,old&~phaseMask))return true;
        }
        return false;
    }
    uint32_t read(std::size_t i) const noexcept { return live[i].load(); }
    // Audio owner only. At most one 256-frame page copy per first write.
    void write(std::size_t i,uint32_t stereo) noexcept {
        const auto token=state.load();
        const auto generation=token>>2;
        if((token&phaseMask)==ready&&i<length){
            const auto page=i/pageFrames;
            if(tags[page].load()!=generation){
                const auto first=page*pageFrames,end=std::min(first+pageFrames,length);
                for(auto j=first;j<end;++j)frozen[j]=live[j].load();
                tags[page].store(generation);
            }
        }
        live[i].store(stereo);
    }
private:
    // One serialized control reader. Read live BEFORE tag (both SC).
    uint32_t frozenWord(std::size_t i,uint64_t generation) const noexcept {
        const auto current=live[i].load();
        return tags[i/pageFrames].load()==generation?frozen[i]:current;
    }
    static void putWord(uint8_t* dest,uint32_t word) noexcept {
        for(unsigned j=0;j<4;++j)dest[j]=static_cast<uint8_t>(word>>(8*j));
    }
    // One serialized control reader. Read live BEFORE tag (both SC).
    // The converter runs only on the control thread, using pre-sized output.
    template<class T, std::size_t stride, class Convert>
    bool copyFrames(std::vector<T>& out,unsigned* duration,Convert convert) const {
        const auto token=state.load();
        if((token&phaseMask)!=ready)return false;
        const auto generation=token>>2;
        if(length>out.max_size()/stride)return false;
        try {
            std::vector<T> next(length*stride);
            for(std::size_t i=0;i<length;++i){
                convert(next.data()+stride*i,frozenWord(i,generation));
            }
            out.swap(next);if(duration)*duration=seconds;return true;
        } catch(const std::bad_alloc&) { return false; }
    }
public:
    // Serialized reader, while its generation is retained.
    bool readFrozen(std::size_t i,uint32_t& word) const noexcept {
        const auto token=state.load();
        if((token&phaseMask)!=ready||i>=length)return false;
        word=frozenWord(i,token>>2);return true;
    }
    bool copy(std::vector<uint32_t>& out,unsigned* duration=nullptr) const {
        return copyFrames<uint32_t,1>(out,duration,[](uint32_t* p,uint32_t word){*p=word;});
    }
    // Decode directly into the final PCM array; no intermediate packed array.
    bool copyStereo(std::vector<int16_t>& out,unsigned* duration=nullptr) const {
        return copyFrames<int16_t,2>(out,duration,[](int16_t* p,uint32_t word){
            p[0]=std::bit_cast<int16_t>(static_cast<uint16_t>(word));
            p[1]=std::bit_cast<int16_t>(static_cast<uint16_t>(word>>16));
        });
    }
    // Destination is private, preallocated state-encoding storage.
    bool writeFrozenLE(std::span<uint8_t> dest) const noexcept {
        const auto token=state.load();
        if((token&phaseMask)!=ready||dest.size()%4||dest.size()/4!=length)return false;
        for(std::size_t i=0;i<length;++i)putWord(dest.data()+4*i,frozenWord(i,token>>2));
        return true;
    }
    // Caller validates the outer audio epoch before publishing dest.
    bool writeLiveLE(std::span<uint8_t> dest) const noexcept {
        if(dest.size()%4||dest.size()/4>capacity)return false;
        for(std::size_t i=0;i<dest.size()/4;++i)putWord(dest.data()+4*i,live[i].load());
        return true;
    }
    // Optimistic control copy of atomic live frames. Caller must verify
    // an unchanged whole-rack audio epoch before accepting this data.
    bool copyLiveStereo(std::size_t frames,std::vector<int16_t>& out) const {
        if(frames>capacity||frames>out.max_size()/2)return false;
        try {
            std::vector<int16_t> next(frames*2);
            for(std::size_t i=0;i<frames;++i){
                const auto word=live[i].load();
                next[2*i]=std::bit_cast<int16_t>(static_cast<uint16_t>(word));
                next[2*i+1]=std::bit_cast<int16_t>(static_cast<uint16_t>(word>>16));
            }
            out.swap(next);return true;
        }catch(const std::bad_alloc&){return false;}
    }
    // Serialized control reader; never concurrently cancel or release.
    bool describe(std::size_t& frames,unsigned& duration) const noexcept {
        if((state.load()&phaseMask)!=ready)return false;
        frames=length;duration=seconds;return true;
    }
    bool release() noexcept {
        auto old=state.load();
        return (old&phaseMask)==ready && state.compare_exchange_strong(old,old&~phaseMask);
    }

};
}
