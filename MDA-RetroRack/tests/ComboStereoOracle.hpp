#pragma once
#include "../research/portable-pilot/Batch7DSP.hpp"
#include <array>
#include <cmath>
// Independent stereo scalar channel traversal, with the original coefficient
// mapping and block-end tiny-state behavior. Mono remains the original path.
// SA07: both channels share one correctly advancing circular delay index.
struct ComboStereoOracle : batch7_dsp::Combo {
    using batch7_dsp::Combo::Combo;
    void processReplacing(const float* const* in,float* const* out,int n){
        if(!ster){batch7_dsp::Combo::processReplacing(in,out,n);return;}
        const float k=1.f-lpf, gain=trim*k*k*k*k;
        std::array<float*,2> memory{buffer,buffe2};
        std::array<std::array<float*,5>,2> state{{{&ff1,&ff2,&ff3,&ff4,&ff5},{&ff6,&ff7,&ff8,&ff9,&ff10}}};
        // Read both inputs before output in case of in-place audio.
        for(int frame=0;frame<n;++frame){
            const std::array<float,2> samples{in[0][frame],in[1][frame]};
            for(unsigned channel=0;channel<2;++channel){
                const float a=drive*(samples[channel]+bias);
                float b;
                if(mode){b=a/(1.f+std::abs(a));}
                else {b=a>clip?clip:a;b=a< -clip?-clip:b;}
                auto* history=memory[channel];
                history[bufpos]=b;
                b+=mix1*history[(bufpos+del1)%1000]+mix2*history[(bufpos+del2)%1000];
                const auto& f=state[channel];
                *f[0]=lpf* *f[0]+gain*b;
                for(unsigned j=1;j<4;++j)*f[j]=lpf* *f[j]+*f[j-1];
                *f[4]=hpf*(*f[4]-*f[3])+*f[3];
                out[channel][frame]=*f[3]-*f[4];
            }
            bufpos=(bufpos+999)%1000;
        }
        for(const auto& f:state)if(std::abs(*f[0])<1.e-10)for(auto* v:f)*v=0.f;
        if(std::abs(hh0)<1.e-10)hh0=hh1=0.f;
    }
};
