#pragma once
#include "BeatBoxKitWire.hpp"
#include <numbers>

namespace mda_rack::beatbox_rate {
// Control-thread one-shot conversion. Unlike RecordedPcmRate's periodic
// Looplex conversion, samples outside this recording are silence. Retain the
// exact source-time grid and round only output length, not playback pitch.
// Same Blackman-windowed sinc design (192 taps, 1024 interpolated phases,
// 90% of the lower Nyquist), with no int16 quantization or clipping.
inline bool convert(std::span<const float> source,float from,float to,std::size_t limit,std::vector<float>& out) {
    if(!std::isfinite(from)||!std::isfinite(to)||from<44100.f||from>96000.f||to<44100.f||to>96000.f||source.empty()||source.size()>BeatBoxCapture::snareCapacity-2)return false;
    for(float sample:source)if(!std::isfinite(sample))return false;
    const auto count=std::max<std::size_t>(1,std::size_t(std::llround(double(source.size())*to/from)));
    if(count>limit)return false;
    try {
        std::vector<float> next(count);
        if(from==to){std::copy(source.begin(),source.end(),next.begin());out.swap(next);return true;}
        constexpr int radius=96,taps=2*radius,phases=1024;
        constexpr double pi=std::numbers::pi_v<double>;
        const double cutoff=.90*std::min(1.,double(to)/from);
        std::vector<std::array<double,taps>> table(phases+1);
        for(int p=0;p<=phases;++p){
            double sum=0;
            for(int k=0;k<taps;++k){
                const double x=double(k-radius+1)-double(p)/phases;
                const double window=std::abs(x)>=radius?0.:.42+.5*std::cos(pi*x/radius)+.08*std::cos(2*pi*x/radius);
                const double h=window*(x==0.?cutoff:std::sin(pi*cutoff*x)/(pi*x));
                table[p][k]=h;sum+=h;
            }
            for(auto& h:table[p])h/=sum;
        }
        for(std::size_t i=0;i<count;++i){
            const double position=double(i)*from/to;
            const auto base=static_cast<std::int64_t>(position);
            const double phasePosition=(position-double(base))*phases;
            const auto phase=std::min(phases-1,static_cast<int>(phasePosition));
            const double fraction=phasePosition-phase;
            double sum=0;
            for(int k=0;k<taps;++k){
                const auto j=base-radius+1+k;
                if(j>=0&&std::size_t(j)<source.size())sum+=std::lerp(table[phase][k],table[phase+1][k],fraction)*source[std::size_t(j)];
            }
            if(!std::isfinite(sum)||std::abs(sum)>std::numeric_limits<float>::max())return false;
            next[i]=static_cast<float>(sum);
        }
        out.swap(next);return true;
    }catch(const std::bad_alloc&){return false;}
}
// Destination is unpublished, already initialized at the actual host rate.
// Preserve factory sounds at the new rate; migrate only recorded voices.
// Commit the kit once every required conversion has succeeded.
inline bool restoreAtRate(BeatBoxKit source,BeatBoxDSP& destination) {
    if(!validBeatBoxKit(source))return false;
    auto kit=destination.kit();
    if(source.rate==kit.rate)return destination.restoreKit(source);
    if(!source.recorded)return kit.recorded==0;
    std::array<std::vector<float>,4> converted;
    const std::array samples{source.hats,source.kicks,source.snareLeft,source.snareRight};
    const std::array<unsigned,4> bits{1,2,4,4};
    for(unsigned ch=0;ch<samples.size();++ch){
        if(!(source.recorded&bits[ch]))continue;
        if(!convert(samples[ch],source.rate,kit.rate,(ch<2?BeatBoxCapture::monoCapacity:BeatBoxCapture::snareCapacity)-2,converted[ch]))return false;
    }
    kit.recorded=source.recorded;
    if(kit.recorded&1)kit.hats=converted[0];
    if(kit.recorded&2)kit.kicks=converted[1];
    if(kit.recorded&4){kit.snareLeft=converted[2];kit.snareRight=converted[3];}
    return destination.restoreKit(kit);
}
}
