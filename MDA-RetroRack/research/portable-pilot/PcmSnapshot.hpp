#pragma once
#include <atomic>
#include <algorithm>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace mda_snapshot {
// Research storage: one audio owner, one serialized control reader.
// Prepare/destroy only with both owners quiescent. No DSP or host integration.
class Storage {
    static constexpr std::size_t pageFrames=256;
    static_assert(std::atomic<uint32_t>::is_always_lock_free);
    static_assert(std::atomic<uint64_t>::is_always_lock_free);
    enum Phase : uint32_t { idle, requested, ready };
    const std::size_t capacity, pages;
    std::unique_ptr<std::atomic<uint32_t>[]> live;
    std::unique_ptr<uint32_t[]> frozen;
    std::unique_ptr<std::atomic<uint64_t>[]> tags;
    std::atomic<uint32_t> phase{idle};
    uint64_t generation=0; // written only at audio boundary, published by ready
    std::size_t length=0;
public:
    explicit Storage(std::size_t frames):capacity(frames),pages(frames/pageFrames+(frames%pageFrames!=0)),
        live(new std::atomic<uint32_t>[capacity]{}),frozen(new uint32_t[capacity]{}),
        tags(new std::atomic<uint64_t>[pages]{}) {}
    // Control owner only. A request requires service at an audio boundary,
    // or by the control owner when audio is demonstrably quiescent.
    bool request() noexcept {
        uint32_t expected=idle;
        return phase.compare_exchange_strong(expected,requested);
    }
    bool service(std::size_t frames) noexcept {
        if(frames>capacity||phase.load()!=requested||generation==UINT64_MAX)return false;
        ++generation;length=frames;phase.store(ready);return true;
    }
    uint32_t read(std::size_t i) const noexcept { return live[i].load(); }
    // Audio owner only. At most one 256-frame page copy per first write.
    void write(std::size_t i,uint32_t stereo) noexcept {
        if(phase.load()==ready&&i<length){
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
    bool copy(std::vector<uint32_t>& out) const {
        if(phase.load()!=ready)return false;
        std::vector<uint32_t> next(length);
        for(std::size_t i=0;i<length;++i){
            const auto current=live[i].load();
            next[i]=tags[i/pageFrames].load()==generation?frozen[i]:current;
        }
        out.swap(next);return true;
    }
    bool release() noexcept {
        uint32_t expected=ready;
        return phase.compare_exchange_strong(expected,idle);
    }
};
}
