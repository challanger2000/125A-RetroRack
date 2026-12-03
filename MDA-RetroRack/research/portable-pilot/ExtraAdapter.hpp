#pragma once
#include "ExtraDSP.hpp"
#include <array>
#include <cmath>
#include <limits>
#include <span>
#include <cstddef>
namespace mda_pilot {
// Single-owner research adapter. Valid finite, non-overlapping stereo PCM
// (or exact same-channel in-place) is required. No host state or RT claim.
template<class Dsp, std::size_t N> class ExtraKernel {
    Dsp dsp;
    std::array<float,N> p;
    std::array<bool,N> touched{};
    float rate;
public:
    ExtraKernel(float sr,std::array<float,N> defaults):dsp(sr),p(defaults),rate(sr){}
    static constexpr std::size_t count() noexcept {return N;}
    bool set(std::size_t index,float val) noexcept {
        if(index>=N||!std::isfinite(val)||val<0.f||val>1.f)return false;
        p[index]=val;touched[index]=true;dsp.setParameter(static_cast<int>(index),val);return true;
    }
    auto values() const noexcept {return p;}
    // Research reset starts a fresh kernel with retained parameter values.
    // The original constructors' special coefficients survive an untouched reset.
    void reset() noexcept {dsp=Dsp(rate);for(std::size_t i=0;i<N;++i)if(touched[i])dsp.setParameter(static_cast<int>(i),p[i]);}
    bool prepare(float sr) noexcept {if(!std::isfinite(sr)||sr<44100||sr>96000)return false;rate=sr;reset();return true;}
    bool process(std::span<const float> l,std::span<const float> r,std::span<float> ol,std::span<float> or_) noexcept {
        const auto n=l.size();if(r.size()!=n||ol.size()!=n||or_.size()!=n||n>static_cast<std::size_t>(std::numeric_limits<int>::max()))return false;
        if(n==0)return true;
        const float* in[]={l.data(),r.data()};float* out[]={ol.data(),or_.data()};dsp.processReplacing(in,out,static_cast<int>(n));return true;
    }
};
}
