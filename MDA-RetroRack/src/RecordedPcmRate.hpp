#pragma once
#include "RecordedPcmWire.hpp"
#include <array>
#include <numbers>
#include <numeric>

namespace mda_rack::recorded_pcm {
// Control-thread-only periodic sample rate conversion for recorded loops.
// Same-rate recall bypasses conversion entirely. No additional DSP library.
// Preserve loop duration to the nearest target frame (at least one for
// nonempty input). Centered Blackman-windowed sinc, normalized per phase.
// 192 taps, exact rational phases where practical; otherwise a 1024-
// interval table with linear interpolation.
inline bool convertRate(mda_loop::RecordedPcm source,unsigned target,Owned& out) {
    if(source.rate<44100||source.rate>96000||target<44100||target>96000||
       source.samples.size()%2||!valid(source.rate,source.seconds,source.samples.size()/2))return false;
    const auto frames=source.samples.size()/2;
    const auto dest=frames?std::max<std::size_t>(1,(std::uint64_t(frames)*target+source.rate/2)/source.rate):0;
    if(!valid(target,source.seconds,dest))return false;
    try {
        Owned next{target,source.seconds,{}};
        if(target==source.rate){next.samples.assign(source.samples.begin(),source.samples.end());}
        else if(frames){
            constexpr int radius=96,taps=2*radius,maxPhases=1024;
            const auto period=dest/std::gcd(frames,dest);
            const auto phases=std::min<std::size_t>(period,maxPhases);
            constexpr double pi=std::numbers::pi_v<double>;
            // Anti-alias before downsampling. Use actual periodic length ratio
            // if rounding the duration reduced the effective destination rate.
            const double cutoff=.90*std::min({1.,double(target)/source.rate,double(dest)/frames});
            std::vector<std::array<double,taps>> table(phases+1);
            for(std::size_t p=0;p<=phases;++p){
                double sum=0;
                for(int k=0;k<taps;++k){
                    const double x=double(k-radius+1)-double(p)/phases;
                    const double window=std::abs(x)>=radius?0.:.42+.5*std::cos(pi*x/radius)+.08*std::cos(2*pi*x/radius);
                    const double h=window*(x==0.?cutoff:std::sin(pi*cutoff*x)/(pi*x));
                    table[p][k]=h;sum+=h;
                }
                for(auto& h:table[p])h/=sum;
            }
            next.samples.resize(dest*2);
            for(std::size_t i=0;i<dest;++i){
                // The exact rational source position closes the periodic seam.
                const auto numerator=std::uint64_t(i)*frames;
                const auto base=numerator/dest, remainder=numerator%dest;
                const auto phaseNumerator=remainder*phases;
                const auto phase=std::size_t(phaseNumerator/dest);
                const double fraction=double(phaseNumerator%dest)/dest;
                std::array<double,taps> interpolated;
                const auto* weights=table[phase].data();
                if(fraction!=0.){
                    for(int k=0;k<taps;++k)interpolated[k]=std::lerp(table[phase][k],table[phase+1][k],fraction);
                    weights=interpolated.data();
                }
                double l=0,r=0;
                if(base>=radius-1&&base+radius<frames){
                    const auto* samples=source.samples.data()+2*(base-radius+1);
                    for(int k=0;k<taps;++k){l+=weights[k]*samples[2*k];r+=weights[k]*samples[2*k+1];}
                }else{
                    auto index=std::int64_t(base)-radius+1;
                    index%=std::int64_t(frames);if(index<0)index+=std::int64_t(frames);
                    for(int k=0;k<taps;++k){
                        l+=weights[k]*source.samples[2*index];r+=weights[k]*source.samples[2*index+1];
                        if(++index==std::int64_t(frames))index=0;
                    }
                }
                // The native recording format remains signed 16-bit PCM.
                next.samples[2*i]=std::int16_t(std::clamp(std::lround(l),-32768L,32767L));
                next.samples[2*i+1]=std::int16_t(std::clamp(std::lround(r),-32768L,32767L));
            }
        }
        out.samples.swap(next.samples);out.rate=target;out.seconds=source.seconds;return true;
    } catch(const std::bad_alloc&) {return false;}
}
}
