#pragma once
#include "Catalog.hpp"
#include <bit>
#include <cstdint>
#include <span>
#include <vector>
#include <cmath>

namespace mda_rack::effect_preset {
using Values=std::array<float,13>;
struct Factory { Fx type; std::string_view name; Values values; };
// VST2 program initialization at pluginguru/mda-effects 66d0536.
// Leslie values in public parameter order, not internal array order.
inline constexpr Factory factory[]={
    {Fx::Detune,"Stereo Detune",{.2f,.9f,.5f,.5f}},
    {Fx::Detune,"Symphonic",{.2f,.9f,.5f,.5f}},
    {Fx::Detune,"Out Of Tune",{.8f,.7f,.5f,.5f}},
    {Fx::Leslie,"Leslie Simulator",{.66f,.5f,.6f,.7f,.6f,.7f,.48f,.5f,.5f}},
    {Fx::Leslie,"Slow",{.33f,.5f,.6f,.7f,.75f,.57f,.48f,.5f,.5f}},
    {Fx::Leslie,"Fast",{.66f,.5f,.6f,.7f,.6f,.7f,.48f,.5f,.5f}},
    {Fx::Splitter,"Frequency/Level Splitter",{.1f,.5f,.25f,.5f,.5f,.5f,.5f}},
    {Fx::Splitter,"Pass Peaks Only",{.1f,.5f,.5f,.5f,.25f,.5f,.5f}},
    {Fx::Splitter,"Stereo Crossover",{.6f,.5f,.25f,.5f,.5f,.5f,.5f}},
    {Fx::ThruZero,"Thru-Zero Flanger",{.3f,.43f,.47f,.3f,1.f}},
    {Fx::ThruZero,"Phase Canceller",{.5f,.2f,.47f,.3f,1.f}},
    {Fx::ThruZero,"Chorus Doubler",{.6f,.6f,.35f,.3f,.7f}},
    {Fx::ThruZero,"Mad Modulator",{.75f,1.f,.5f,.75f,1.f}},
    {Fx::Vocoder,"Vocoder",{.33f,.5f,.4f,.4f,.16f,.55f,.6667f,.33f}},
    {Fx::Vocoder,"16 Band Vocoder",{.33f,.5f,.4f,.4f,.16f,.55f,.6667f,.66f}},
    {Fx::Vocoder,"Old Vocoder",{.33f,.5f,0.f,0.f,.16f,.55f,.5f,.33f}},
    {Fx::Vocoder,"Choral Vocoder",{.33f,.5f,.4f,0.f,.16f,.7f,.5f,.33f}},
    {Fx::Vocoder,"Pad Vocoder",{.33f,.5f,.4f,.4f,.78f,.55f,.3f,.33f}}
};
inline unsigned count(Fx fx) noexcept {
    const auto* d=describe(fx);if(!d)return 0;
    unsigned n=0;while(n<d->parameters.size()&&!d->parameters[n].empty())++n;return n;
}
inline bool lane(Fx fx,unsigned k) noexcept {
    // Recorder actions and captured PCM are not effect presets.
    return k<count(fx)&&!(fx==Fx::Looplex&&(k==1||k==2))&&!(fx==Fx::BeatBox&&k==10);
}
inline bool valid(Fx fx,const Values& v) noexcept {
    if(!count(fx))return false;
    for(unsigned k=0;k<v.size();++k)if(lane(fx,k)&&(!std::isfinite(v[k])||v[k]<0.f||v[k]>1.f))return false;
    return true;
}
inline std::vector<std::uint8_t> encode(Fx fx,const Values& v){
    if(!valid(fx,v))return {};
    std::vector<std::uint8_t> out{'M','D','F','X',1,std::uint8_t(fx),std::uint8_t(count(fx)),0};
    for(unsigned k=0;k<count(fx);++k){
        auto bits=std::bit_cast<std::uint32_t>(lane(fx,k)?v[k]:0.f);
        for(unsigned b=0;b<4;++b)out.push_back(std::uint8_t(bits>>(8*b)));
    }
    return out;
}
inline bool decode(Fx fx,std::span<const std::uint8_t> in,Values& result) noexcept {
    const auto n=count(fx);
    if(!n||in.size()!=8+4*n||in[0]!='M'||in[1]!='D'||in[2]!='F'||in[3]!='X'||in[4]!=1||in[5]!=std::uint8_t(fx)||in[6]!=n||in[7]!=0)return false;
    Values v{};
    for(unsigned k=0;k<n;++k){
        std::uint32_t bits=0;for(unsigned b=0;b<4;++b)bits|=std::uint32_t(in[8+4*k+b])<<(8*b);
        if(!lane(fx,k)&&bits!=0)return false;
        v[k]=std::bit_cast<float>(bits);
    }
    if(!valid(fx,v))return false;
    result=v;return true;
}
}
