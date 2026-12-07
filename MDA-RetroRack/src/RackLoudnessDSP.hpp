// Copyright (c) 2008 Paul Kellett; MIT, see LICENSE-mda.txt.
#pragma once
#include "../research/portable-pilot/ExtraDSP.hpp"
namespace rack_loudness_dsp {
struct Loudness : extra_dsp::Loudness {
    using extra_dsp::Loudness::Loudness;
    using VstInt32=extra_dsp::VstInt32;
    void processReplacing(const float* const* inputs,float* const* outputs,VstInt32 sampleFrames) { const float* in1 = inputs[0]; const float* in2 = inputs[1]; float* out1 = outputs[0]; float* out2 = outputs[1]; float a, b, c, d; float z0 = Z0, z1 = Z1, z2 = Z2, z3 = Z3; float a0 = A0, a1 = A1, a2 = A2, g = gain; if (mode == 0) { while (--sampleFrames >= 0) { a = *in1++; b = *in2++; z0 += a0 * (a - z0 + 0.3f * z1); a -= z0; z1 += a0 * (a - z1); a -= z1; a -= z0 * a1; z2 += a0 * (b - z2 + 0.3f * z3); b -= z2; z3 += a0 * (b - z3); b -= z3; b -= z2 * a1; c = a * g; d = b * g; *out1++ = c; *out2++ = d; if (fabs(z1) > 100.0f) z0 = z1 = 0.0f; if (fabs(z3) > 100.0f) z2 = z3 = 0.0f; } } else { while (--sampleFrames >= 0) { a = *in1++; b = *in2++; z0 += a0 * (a - z0); z1 += a0 * (z0 - z1); a += a1 * (z1 - a2 * z0); z2 += a0 * (b - z2); z3 += a0 * (z2 - z3); b += a1 * (z3 - a2 * z2); c = g * a; d = g * b; *out1++ = c; *out2++ = d; if (fabs(z1) > 100.0f) z0 = z1 = 0.0f; if (fabs(z3) > 100.0f) z2 = z3 = 0.0f; } } Z0 = z0; Z1 = z1; Z2 = z2; Z3 = z3; }
};
}
