#pragma once
#include "../research/portable-pilot/RackBatch4DSP.hpp"
// The unmodified original supplies the entire block. Restore its final
// feedback from the ring's last interpolated read, independently of the
// block-end silence heuristic. Used only for finite, valid test signals.
struct ThruZeroHistoryOracle : batch4_dsp::ThruZero {
    using batch4_dsp::ThruZero::ThruZero;
    void processReplacing(const float* const* in,float* const* out,int n){
        batch4_dsp::ThruZero::processReplacing(in,out,n);
        if(n<=0)return;
        float offset=dem+dep*(1.0f-phi*phi);
        int index=int(offset);offset-=index;
        index=(index+bufpos)&0x7ff;const int next=(index+1)&0x7ff;
        fb1=offset*(buffer[next]-buffer[index])+buffer[index];
        fb2=offset*(buffer2[next]-buffer2[index])+buffer2[index];
    }
};
