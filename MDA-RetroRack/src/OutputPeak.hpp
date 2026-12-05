#pragma once
#include <atomic>
#include <algorithm>
#include <cmath>
#include <limits>
#include <span>

namespace mda_rack {
// Read-only output sample-peak telemetry. No gain, clipping or limiting.
// Audio thread publishes once per successful nonempty stereo callback;
// the overload flag latches until an explicit user acknowledgement.
class OutputPeak {
    static_assert(std::atomic<float>::is_always_lock_free);
    static_assert(std::atomic<unsigned>::is_always_lock_free);
    std::atomic<float> last{};
    std::atomic<unsigned> flags{};
public:
    enum : unsigned { overload=1, invalid=2 };
    void observe(std::span<const float> l,std::span<const float> r) noexcept {
        if(l.empty()||l.size()!=r.size())return;
        float peak=0.f;unsigned warning=0;
        for(std::size_t i=0;i<l.size();++i){
            if(!std::isfinite(l[i])||!std::isfinite(r[i])){warning|=invalid;continue;}
            peak=std::max({peak,std::abs(l[i]),std::abs(r[i])});
        }
        if(peak>1.f)warning|=overload;
        last.store(peak,std::memory_order_relaxed);
        if(warning)flags.fetch_or(warning,std::memory_order_release);
    }
    float samplePeak() const noexcept {return last.load(std::memory_order_relaxed);}
    unsigned warnings() const noexcept {return flags.load(std::memory_order_acquire);}
    void acknowledge() noexcept {flags.exchange(0,std::memory_order_acq_rel);}
};
}
