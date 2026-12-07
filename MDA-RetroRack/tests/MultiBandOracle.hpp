#pragma once
#include "../research/portable-pilot/Batch5DSP.hpp"
#include <array>
#include <cmath>
// Independent band-indexed reference: same original coefficient mapping,
// each detector and transfer factor belongs to its own frequency band.
struct MultiBandOracle : batch5_dsp::MultiBand {
    using batch5_dsp::MultiBand::MultiBand;
    void processReplacing(const float* const* in,float* const* out,int n) {
        std::array<float,3> envelope{gain1,gain2,gain3};
        const std::array<float,3> drive{driv1,driv2,driv3}, trim{trim1,trim2,trim3},
            attack{att1,att2,att3}, release{1.f-rel1,1.f-rel2,1.f-rel3};
        float first=fb1,second=fb2,low=fb3;
        for(int i=0;i<n;++i){
            float left=in[0][i],right=mswap?-in[1][i]:in[1][i];
            const float side=(left-right)*slev, sum=left+right;
            second=fi2*sum+fo2*second;
            first=fi1*second+fo1*first;
            low=fi1*first+fo1*low;
            const std::array<float,3> band{low,second-low,sum-second};
            std::array<float,3> compressed{};
            for(unsigned k=0;k<3;++k){
                const float amplitude=std::abs(band[k]);
                auto& e=envelope[k];
                e=amplitude>e?e+attack[k]*(amplitude-e):e*release[k];
                const float factor=1.f/(1.f+drive[k]*e);
                compressed[k]=band[k]*factor*trim[k];
            }
            const float mix=compressed[0]+compressed[1]+compressed[2];
            out[0][i]=mix+side;out[1][i]=mswap?side-mix:mix-side;
        }
        gain1=envelope[0]<1.e-10?0.f:envelope[0];
        gain2=envelope[1]<1.e-10?0.f:envelope[1];
        gain3=envelope[2]<1.e-10?0.f:envelope[2];
        if(std::abs(first)<1.e-10)fb1=fb2=fb3=0.f;
        else{fb1=first;fb2=second;fb3=low;}
    }
};
