// Derived from pinned Batch8DSP.hpp VocInput (Paul Kellett, MIT).
#pragma once
#include "../research/portable-pilot/Batch8DSP.hpp"
namespace rack_vocinput_dsp {
struct VocInput : batch8_dsp::VocInput {
    using batch8_dsp::VocInput::VocInput;
    using VstInt32=batch8_dsp::VstInt32;
    // Keep adaptive period threshold across callbacks; original resume/setters
    // still reset it exactly as before when controls change.
    void processReplacing(const float* const* inputs,float* const* outputs,VstInt32 sampleFrames) { const float* in1 = inputs[0]; const float* in2 = inputs[1]; float* out1 = outputs[0]; float* out2 = outputs[1]; float a, b; float ds = pstep, s = sawbuf, n = noise; float l0 = lbuf0, l1 = lbuf1, l2 = lbuf2, l3 = lbuf3; float le = lenv, he = henv, et = lfreq * 0.1f, lf = lfreq, v = vuv, mn = minp, mx = maxp; float rootm = 39.863137f; VstInt32 tr = track; while (--sampleFrames >= 0) { a = *in1++; b = *in2++; l0 -= lf * (l1 + a); l1 -= lf * (l1 - l0); b = l0; if (b < 0.0f) b = -b; le -= et * (le - b); b = (a + 0.03f) * v; if (b < 0.0f) b = -b; he -= et * (he - b); l3 += 1.0f; if (tr > 0) { if (l1 > 0.0f && l2 <= 0.0f) { if (l3 > mn && l3 < mx) { mn = 0.6f * l3; l2 = l1 / (l1 - l2); ds = pmult / (l3 - l2); if (tr == 2) { ds = rootm * (float)(log10(ds) - root); ds = (float)pow(1.0594631, floor(ds + 0.5) + rootm * root); } } l3 = l2; } l2 = l1; } b = 0.00001f * (float)((rand() & 32767) - 16384); if (le > he) b *= s * n; b += s; s += ds; if (s > 0.5f) s -= 1.0f; *out1++ = a; *out2++ = b; } sawbuf = s; if (fabs(he) > 1.0e-10) henv = he; else henv = 0.0f; if (fabs(l1) > 1.0e-10) { lbuf0 = l0; lbuf1 = l1; lenv = le; } else { lbuf0 = lbuf1 = lenv = 0.0f; } lbuf2 = l2, lbuf3 = l3; if (tr) { pstep = ds; minp = mn; } }
};
}
