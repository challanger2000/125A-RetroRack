// Copyright (c) 2008 Paul Kellett; MIT, see LICENSE-mda.txt.
#pragma once
#include "../research/portable-pilot/ExtraDSP.hpp"
namespace rack_roundpan_dsp {
struct RoundPan : extra_dsp::RoundPan {
    using extra_dsp::RoundPan::RoundPan;
    using VstInt32=extra_dsp::VstInt32;
    void processReplacing(const float* const* inputs,float* const* outputs,VstInt32 sampleFrames) { const float* in1 = inputs[0]; const float* in2 = inputs[1]; float* out1 = outputs[0]; float* out2 = outputs[1]; float a, c, d, x = 0.5, y = (float)0.7854; float ph, dph, fourpi = (float)12.566371; ph = phi; dph = dphi; while (--sampleFrames >= 0) { a = x * (*in1++ + *in2++); c = (float)(a * -sin((x * ph) - y)); d = (float)(a * sin((x * ph) + y)); ph = ph + dph; if (ph < 0.0) ph = ph + fourpi; else if (ph > fourpi) ph = ph - fourpi; *out1++ = c; *out2++ = d; } phi = ph; }
};
}
