// Derived from pinned Batch5DSP.hpp (Paul Kellett, MIT).
#pragma once
#include <cmath>
#include <cstring>
#include "../research/portable-pilot/Batch5DSP.hpp"
namespace rack_repsycho_dsp {
struct RePsycho : batch5_dsp::RePsycho {
    using batch5_dsp::RePsycho::RePsycho;
    bool fault=false;
    bool finite() const noexcept { return !fault && std::isfinite(gai) && std::isfinite(buf) && std::isfinite(buf2) && tim>=0 && tim<=22051; }
    void processReplacing(const float* const* inputs,float* const* outputs,batch5_dsp::VstInt32 sampleFrames) { if (fault) return; const float* in1 = inputs[0]; const float* in2 = inputs[1]; float* out1 = outputs[0]; float* out2 = outputs[1]; float a, b, c, d; float we = wet, dr = dry, tu = tun, en = env; float ga = gai, x = 0.0f, x2 = 0.0f, xx = buf, xx2 = buf2; float it1, it2; batch5_dsp::VstInt32 ti = tim, dti = dtim, of1, of2; if (fParam7 > 0.5) { we = (float)(we * 2.0); while (--sampleFrames >= 0) { a = *in1++; b = *in2++; if ((a + b > thr) && (ti > dti)) { ga = 1.0; ti = 0; } if (ti < 22050) { if (ti < 80) { if (ti == 0) { xx = x; xx2 = x2; } if (!std::isfinite(a) || !std::isfinite(b)) { fault = true; return; } *(buffer + ti) = a; *(buffer2 + ti) = b; x = *(buffer + int(ti * tu)); x2 = *(buffer2 + int(ti * tu)); x = (float)(xx * (1.0 - (0.0125 * ti)) + (x * 0.0125 * ti)); x2 = (float)(xx2 * (1.0 - (0.0125 * ti)) + (x2 * 0.0125 * ti)); } else { if (!std::isfinite(a) || !std::isfinite(b)) { fault = true; return; } *(buffer + ti) = a; *(buffer2 + ti) = b; it1 = (float)(ti * tu); of1 = (int)it1; of2 = (of1 < size - 1) ? of1 + 1 : of1; it1 = it1 - of1; it2 = (float)(1.0 - it1); x = (it2 * *(buffer + of1)) + (it1 * *(buffer + of2)); x2 = (it2 * *(buffer2 + of1)) + (it1 * *(buffer2 + of2)); } ti++; ga *= en; } else { ga = 0; } c = (a * dr) + (x * ga * we); d = (b * dr) + (x2 * ga * we); *out1++ = c; *out2++ = d; } } else { while (--sampleFrames >= 0) { a = *in1++; b = *in2++; if ((a + b > thr) && (ti > dti)) { ga = 1.0; ti = 0; } if (ti < 22050) { if (ti < 80) { if (ti == 0) xx = x; const float stored = a + b; if (!std::isfinite(stored)) { fault = true; return; } *(buffer + ti) = stored; x = *(buffer + int(ti * tu)); x = (float)(xx * (1.0 - (0.0125 * ti)) + (x * 0.0125 * ti)); } else { const float stored = a + b; if (!std::isfinite(stored)) { fault = true; return; } *(buffer + ti) = stored; x = *(buffer + int(ti * tu)); } ti++; ga *= en; } else { ga = 0; } c = (a * dr) + (x * ga * we); d = (b * dr) + (x * ga * we); *out1++ = c; *out2++ = d; } } tim = ti; gai = ga; buf = xx; buf2 = xx2; }
};
}
