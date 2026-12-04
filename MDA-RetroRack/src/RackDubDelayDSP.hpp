// Derived from pinned RackBatch4DSP.hpp (Paul Kellett, MIT).
#pragma once
#include "../research/portable-pilot/RackBatch4DSP.hpp"
#include <cmath>
namespace rack_dub_delay_dsp {
struct DubDelay : batch4_dsp::DubDelay {
    using batch4_dsp::DubDelay::DubDelay;
    bool fault=false;
    bool finite() const noexcept { return !fault && std::isfinite(fil0) && std::isfinite(env) && std::isfinite(phi) && std::isfinite(dlbuf) && dlbuf>=0 && dlbuf<=size+1.f && ipos>=0 && ipos<=size; }
    void processReplacing(const float* const* inputs,float* const* outputs,batch4_dsp::VstInt32 sampleFrames) { if (fault) return; const float* in1 = inputs[0]; const float* in2 = inputs[1]; float* out1 = outputs[0]; float* out2 = outputs[1]; float a, b, ol, w = wet, y = dry, fb = fbk, dl = dlbuf, db = dlbuf, ddl = 0.0f; float lx = lmix, hx = hmix, f = fil, f0 = fil0, tmp; float e = env, g, r = rel; float twopi = 6.2831853f; batch4_dsp::VstInt32 i = ipos, l, s = size, k = 0; while (--sampleFrames >= 0) { a = *in1++; b = *in2++; if (k == 0) { db += 0.01f * (del - db - mod - mod * (float)sin(phi)); ddl = 0.01f * (db - dl); phi += dphi; if (phi > twopi) phi -= twopi; k = 100; } k--; dl += ddl; i--; if (i < 0) i = s; if (!std::isfinite(dl) || dl < 0.f || dl > static_cast<float>(s + 1)) { fault = true; return; } l = (batch4_dsp::VstInt32)dl; tmp = dl - (float)l; l += i; if (l > s) l -= (s + 1); ol = *(buffer + l); l++; if (l > s) l = 0; ol += tmp * (*(buffer + l) - ol); tmp = a + fb * ol; f0 = f * (f0 - tmp) + tmp; tmp = lx * f0 + hx * tmp; g = (tmp < 0.0f) ? -tmp : tmp; e *= r; if (g > e) e = g; if (e > 1.0f) tmp /= e; if (!std::isfinite(f0) || !std::isfinite(e) || !std::isfinite(tmp)) { fault = true; return; } *(buffer + i) = tmp; ol *= w; *out1++ = y * a + ol; *out2++ = y * b + ol; } ipos = i; dlbuf = dl; if (fabs(f0) < 1.0e-10) { fil0 = 0.0f; env = 0.0f; } else { fil0 = f0; env = e; } }
};
}
