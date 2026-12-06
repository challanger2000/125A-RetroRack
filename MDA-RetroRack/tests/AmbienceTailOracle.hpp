#pragma once
#include "../research/portable-pilot/Batch5DSP.hpp"
#include <array>
// Independent scalar allpass traversal; keep the original parameter mapping
// and explicit size-change clear, never infer delay-line silence from fil.
struct AmbienceTailOracle : batch5_dsp::Ambience {
    using batch5_dsp::Ambience::Ambience;
    void processReplacing(const float* const* in,float* const* out,int n) {
        if(!rdy)suspend();
        const std::array<int,4> delay{int(107*size),int(142*size),int(277*size),int(379*size)};
        const std::array<float*,4> buffers{buf1,buf2,buf3,buf4};
        for(int i=0;i<n;++i){
            const float l=in[0][i],r=in[1][i];
            fil+=damp*(wet*(l+r)-fil);
            float signal=fil,left=0;
            for(unsigned k=0;k<4;++k){
                const float delayed=buffers[k][pos];
                signal-=fbak*delayed;
                buffers[k][(pos+delay[k])&1023]=signal;
                signal+=delayed;
                if(k==2)left=dry*l+signal-fil;
            }
            out[0][i]=left;out[1][i]=dry*r+signal-fil;
            pos=(pos+1)&1023;
        }
    }
};
