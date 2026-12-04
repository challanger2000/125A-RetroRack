// Derived from the pinned RackBatch4DSP.hpp Delay routine (Paul Kellett, MIT).
#pragma once
#include "../research/portable-pilot/RackBatch4DSP.hpp"
#include <cmath>
namespace rack_delay_dsp {
// Single-owner: zero-initialized storage, all subsequent writes checked before publication.
// A numerical failure latches until reconstruction; caller must discard partial output.
struct Delay : batch4_dsp::Delay {
    using batch4_dsp::Delay::Delay;
    bool fault=false;
    bool finite() const noexcept { return !fault && std::isfinite(fil0) && ipos>=0 && ipos<=size; }
    void processReplacing(const float* const* inputs,float* const* outputs,batch4_dsp::VstInt32 sampleFrames) { if (fault) return; const float* in1 = inputs[0]; const float* in2 = inputs[1]; float* out1 = outputs[0]; float* out2 = outputs[1]; float a, b, ol, or_, w = wet, y = dry, fb = fbk; float lx = lmix, hx = hmix, f = fil, f0 = fil0, tmp; batch4_dsp::VstInt32 i = ipos, l, r, s = size; l = (i + ldel) % (s + 1); r = (i + rdel) % (s + 1); while (--sampleFrames >= 0) { a = *in1++; b = *in2++; ol = *(buffer + l); or_ = *(buffer + r); tmp = w * (a + b) + fb * (ol + or_); f0 = f * (f0 - tmp) + tmp; const float stored = lx * f0 + hx * tmp; if (!std::isfinite(f0) || !std::isfinite(stored)) { fault = true; return; } *(buffer + i) = stored; i--; if (i < 0) i = s; l--; if (l < 0) l = s; r--; if (r < 0) r = s; *out1++ = y * a + ol; *out2++ = y * b + or_; } ipos = i; if (fabs(f0) < 1.0e-10) fil0 = 0.0f; else fil0 = f0; }
};
}
