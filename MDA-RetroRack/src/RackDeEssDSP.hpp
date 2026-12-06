// Copyright (c) 2008 Paul Kellett; MIT, see LICENSE-mda.txt.
#pragma once
#include "../research/portable-pilot/ExtraDSP.hpp"
namespace rack_deess_dsp {
struct DeEss : extra_dsp::DeEss {
    using extra_dsp::DeEss::DeEss;
    using VstInt32=extra_dsp::VstInt32;
    void processReplacing(const float* const* inputs,float* const* outputs,VstInt32 sampleFrames) { const float* in1 = inputs[0]; const float* in2 = inputs[1]; float* out1 = outputs[0]; float* out2 = outputs[1]; float a, b; float f1 = fbuf1, f2 = fbuf2, tmp, fi = fil, fo = (1.f - fil); float at = att, re = rel, en = env, th = thr, g, gg = gai; while (--sampleFrames >= 0) { a = *in1++; b = *in2++; tmp = 0.5f * (a + b); f1 = fo * f1 + fi * tmp; tmp -= f1; f2 = fo * f2 + fi * tmp; tmp = gg * (tmp - f2); en = (tmp > en) ? en + at * (tmp - en) : en * re; if (en > th) g = f1 + f2 + tmp * (th / en); else g = f1 + f2 + tmp; *out1++ = g; *out2++ = g; } fbuf1 = f1; fbuf2 = f2; env = en; }
};
}
