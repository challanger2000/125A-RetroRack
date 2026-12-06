// Copyright (c) 2008 Paul Kellett; MIT, see LICENSE-mda.txt.
#pragma once
#include "../research/portable-pilot/Batch3DSP.hpp"
namespace rack_splitter_dsp {
struct Splitter : batch3_dsp::Splitter {
    using batch3_dsp::Splitter::Splitter;
    using VstInt32=batch3_dsp::VstInt32;
    void setParameter(VstInt32 which,float value) {
        batch3_dsp::Splitter::setParameter(which,value);
        if(which>=1&&which<=4){
            // Match the original resume mapping using the raw level mode,
            // not the already polarity-adjusted offset from a prior setter.
            const float rawLevel=(int(2.9f*programs[curProgram].param[4])==0)?-1.f:0.f;
            pp=ff==rawLevel?1.f:-1.f;
            ll=(ff==0.f&&rawLevel==-1.f)?1.f:rawLevel;
        }
    }
    // Preserve independent channel filter histories across callbacks.
    void processReplacing(const float* const* inputs,float* const* outputs,VstInt32 sampleFrames) { const float* in1 = inputs[0]; const float* in2 = inputs[1]; float* out1 = outputs[0]; float* out2 = outputs[1]; float a, b; float a0 = buf0, a1 = buf1, b0 = buf2, b1 = buf3, f = freq, fx = ff; float aa, bb, ee, e = env, at = att, re = rel, l = level, lx = ll, px = pp; float il = i2l, ir = i2r, ol = o2l, or_ = o2r; while (--sampleFrames >= 0) { a = *in1++; b = *in2++; a0 += f * (a - a0 - a1); a1 += f * a0; aa = a1 + fx * a; b0 += f * (b - b0 - b1); b1 += f * b0; bb = b1 + fx * b; ee = aa + bb; if (ee < 0.0f) ee = -ee; if (ee > l) e += at * (px - e); e *= re; a = il * a + ol * aa * (e + lx); b = ir * b + or_ * bb * (e + lx); *out1++ = a; *out2++ = b; } env = e; buf0 = a0; buf1 = a1; buf2 = b0; buf3 = b1; }
};
}
