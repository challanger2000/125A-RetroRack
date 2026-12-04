// Derived from pinned RackBatch4DSP.hpp ThruZero (Paul Kellett, MIT).
#pragma once
#include "../research/portable-pilot/RackBatch4DSP.hpp"
#include <cmath>
namespace rack_thruzero_dsp {
// Single-owner, checked ring writes. Discard partial output on fault.
struct ThruZero : batch4_dsp::ThruZero {
    using batch4_dsp::ThruZero::ThruZero;
    bool fault=false;
    bool finite() const noexcept { return !fault && std::isfinite(phi) && std::isfinite(fb1) && std::isfinite(fb2) && std::isfinite(deps) && bufpos>=0 && bufpos<=2047; }
    void processReplacing(const float* const* inputs,float* const* outputs,batch4_dsp::VstInt32 sampleFrames) { if (fault) return; const float* in1 = inputs[0]; const float* in2 = inputs[1]; float* out1 = outputs[0]; float* out2 = outputs[1]; float a, b, f = fb, f1 = fb1, f2 = fb2, ph = phi; float ra = rat, de = dep, we = wet, dr = dry, ds = deps, dm = dem; batch4_dsp::VstInt32 tmp, tmpi, bp = bufpos; float tmpf, dpt; while (--sampleFrames >= 0) { a = *in1++; b = *in2++; ph += ra; if (ph > 1.0f) ph -= 2.0f; bp--; bp &= 0x7FF; const float stored1 = a + f * f1, stored2 = b + f * f2; if (!std::isfinite(stored1) || !std::isfinite(stored2)) { fault = true; return; } *(buffer + bp) = stored1; *(buffer2 + bp) = stored2; dpt = tmpf = dm + de * (1.0f - ph * ph); if (!std::isfinite(tmpf) || tmpf < 0.f || tmpf > 2047.f) { fault = true; return; } tmp = int(tmpf); tmpf -= tmp; tmp = (tmp + bp) & 0x7FF; tmpi = (tmp + 1) & 0x7FF; f1 = *(buffer + tmp); f2 = *(buffer2 + tmp); f1 = tmpf * (*(buffer + tmpi) - f1) + f1; f2 = tmpf * (*(buffer2 + tmpi) - f2) + f2; if (!std::isfinite(f1) || !std::isfinite(f2)) { fault = true; return; } a = a * dr - f1 * we; b = b * dr - f2 * we; *out1++ = a; *out2++ = b; } if (fabs(f1) > 1.0e-10) { fb1 = f1; fb2 = f2; } else fb1 = fb2 = 0.0f; phi = ph; deps = ds; bufpos = bp; }
};
}
