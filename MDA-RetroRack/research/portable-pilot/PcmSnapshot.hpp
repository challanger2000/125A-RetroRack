#pragma once
#include <atomic>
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
    const std::size_t capacity, pages;
    std::unique_ptr<std::atomic<uint32_t>[]> live;
    std::unique_ptr<uint32_t[]> frozen;
    std::unique_ptr<std::atomic<uint64_t>[]> tags;
    // A unique request token prevents cancelled work acknowledging a later request.
    std::atomic<uint64_t> state{idle};
    std::size_t length=0;
    unsigned seconds=0;
public:
    explicit Storage(std::size_t frames):capacity(frames),pages(frames/pageFrames+(frames%pageFrames!=0)),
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
    // Control owner only, after ready. No concurrent release or second reader.
    // Sequential consistency is intentional: read live BEFORE checking tag.
    // If live was already overwritten, its earlier tag publication is visible.
    bool copy(std::vector<uint32_t>& out,unsigned* duration=nullptr) const {
        const auto token=state.load();
        if((token&phaseMask)!=ready)return false;
        const auto generation=token>>2;
        try {
            std::vector<uint32_t> next(length);
            for(std::size_t i=0;i<length;++i){
                const auto current=live[i].load();
                next[i]=tags[i/pageFrames].load()==generation?frozen[i]:current;
            }
            out.swap(next);if(duration)*duration=seconds;return true;
        } catch(const std::bad_alloc&) { return false; }
    }
    bool release() noexcept {
        auto old=state.load();
        return (old&phaseMask)==ready && state.compare_exchange_strong(old,old&~phaseMask);
    }

};
}
