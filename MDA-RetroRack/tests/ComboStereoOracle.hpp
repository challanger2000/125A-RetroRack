#pragma once
#include "../research/portable-pilot/Batch7DSP.hpp"
#include <array>
#include <cmath>
// Independent scalar channel traversal; original parameter mapping, comb
// taps, clipping and cascaded filter arithmetic. SA07 advances the cursor;
// SA08 retains every filter state across callback boundaries.
struct ComboStereoOracle : batch7_dsp::Combo {
    using batch7_dsp::Combo::Combo;
    void processReplacing(const float* const* in,float* const* out,int n){
        const float k=1.f-lpf, gain=trim*k*k*k*k;
        std::array<float*,2> memory{buffer,buffe2};
        std::array<std::array<float*,5>,2> state{{{&ff1,&ff2,&ff3,&ff4,&ff5},{&ff6,&ff7,&ff8,&ff9,&ff10}}};
        for(int frame=0;frame<n;++frame){
            const std::array<float,2> samples{in[0][frame],in[1][frame]};
            for(unsigned channel=0;channel<(ster?2u:1u);++channel){
                float a=drive*(ster?samples[channel]+bias:samples[0]+samples[1]+bias);
                if(!ster){hh0+=hhf*(hh1+a);hh1-=hhf*(hh0+hhq*hh1);a+=hh1;}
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
            if(!ster)out[1][frame]=out[0][frame];
            bufpos=(bufpos+999)%1000;
        }
    }
};
