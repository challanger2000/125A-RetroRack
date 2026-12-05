#pragma once
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>

namespace mda_rack::voc_seed {
inline constexpr std::uint32_t configMagic=0x3452444d;
inline constexpr unsigned effectType=26, seedLane=5;
using Controls=std::array<float,5>;
inline constexpr Controls defaults{.25f,.5f,.2f,.5f,.35f};
inline bool normalized(float v) noexcept {return std::isfinite(v)&&v>=0.f&&v<=1.f;}
inline bool fixed(float mode) noexcept {return 2.99f*mode<1.f;}
inline bool valid(const Controls& p,float seed) noexcept {
    for(float v:p)if(!normalized(v))return false;
    if(seed!=-1.f&&!normalized(seed))return false;
    return !fixed(p[0])||seed==p[1]||(seed==-1.f&&p==defaults);
}
// Preserve the configuration history, not the current tracked oscillator
// frequency. Pending edits in fixed mode take effect in parameter order.
inline bool choose(const Controls& applied,float history,const Controls& desired,float& seed) noexcept {
    if(!valid(applied,history))return false;
    float next=history;
    if(fixed(desired[0])&&(desired!=applied||history!=-1.f))next=desired[1];
    if(!valid(desired,next))return false;
    seed=next;return true;
}
// Caller first applies the saved controls to a fresh, unpublished DSP.
// Derive the seed with the original fixed-pitch calculation at target rate.
template<class Dsp> bool restorePitch(Dsp& dsp,const Controls& p,float seed) noexcept {
    if(!valid(p,seed))return false;
    if(seed==-1.f)dsp.pstep=0.f;
    else{Dsp fixedPitch(dsp.rate);fixedPitch.setParameter(1,seed);dsp.pstep=fixedPitch.pstep;}
    return true;
}
// Writer is the DSP owner (or quiescent staging owner). Reader uses the
// existing audio boundary mailbox or a validated unchanged AudioEpoch.
// Atomics avoid a data race in the optimistic idle-copy path.
class Mirror {
    std::array<std::atomic<float>,5> applied{};
    std::atomic<float> history{-1.f};
public:
    Mirror() noexcept {publish(defaults,-1.f);}
    void publish(const Controls& p,float seed) noexcept {
        for(unsigned i=0;i<5;++i)applied[i].store(p[i]);
        history.store(seed);
    }
    bool saved(const Controls& desired,float& seed) const noexcept {
        Controls p{};for(unsigned i=0;i<5;++i)p[i]=applied[i].load();
        return choose(p,history.load(),desired,seed);
    }
};
}
