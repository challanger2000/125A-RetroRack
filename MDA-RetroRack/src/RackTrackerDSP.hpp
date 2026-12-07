// Copyright (c) 2008 Paul Kellett; MIT, see LICENSE-mda.txt.
#pragma once
#include <cmath>
#include "../research/portable-pilot/Batch6DSP.hpp"
namespace rack_tracker_dsp {
struct Tracker : batch6_dsp::Tracker {
    using batch6_dsp::Tracker::Tracker;
    using VstInt32=batch6_dsp::VstInt32;
    // SA09: a quiet detector stage does not imply a silent resonator.
    // SA30/W20: keep the original finite signed phase estimate, including
    // negative interpolated intervals. Only undefined/overflowing estimates
    // retain the previous oscillator coefficients.
    void processReplacing(const float* const* inputs,float* const* outputs,VstInt32 sampleFrames) { const float* in1 = inputs[0]; const float* in2 = inputs[1]; float* out1 = outputs[0]; float* out2 = outputs[1]; float a, b, x, t = thr, p = phi, dp = dphi, ddp = ddphi, tmp, tmp2; float o = fo, i = fi, b1 = buf1, b2 = buf2, twopi = 6.2831853f; float we = wet, dr = dry, bo = bold, r1 = res1, r2 = res2, b3 = buf3, b4 = buf4; float sw = saw, dsw = dsaw, dy = dyn, e = env, re = rel; VstInt32 m = max, n = num, s = sig, mn = min, mo = mode; while (--sampleFrames >= 0) { a = *in1++; b = *in2++; x = a; tmp = (x > 0.f) ? x : -x; e = (tmp > e) ? 0.5f * (tmp + e) : e * re; b1 = o * b1 + i * x; b2 = o * b2 + b1; if (b2 > t) { if (s < 1) { if (n < mn) { const float slope = b2 - bo; if (std::isfinite(slope) && slope != 0.f) { tmp2 = b2 / slope; if (std::isfinite(tmp2)) { const float period = n + dn - tmp2; if (period != 0.f && std::isfinite(period)) { tmp = trans * twopi / period; const float next = dp + ddp * (tmp - dp); if (std::isfinite(next)) { dp = next; dsw = 0.3183098f * dp; if (mode == 4) { r1 = (float)cos(4.f * dp); r2 = (float)sin(4.f * dp); } } } dn = tmp2; } } } n = 0; } s = 1; } else { if (n > m) s = 0; } n++; bo = b2; p = (float)fmod(p + dp, twopi); switch (mo) { case 0: x = (float)sin(p); break; case 1: x = (sin(p) > 0.f) ? 0.5f : -0.5f; break; case 2: sw = (float)fmod(sw + dsw, 2.0f); x = sw - 1.f; break; case 3: x *= (float)sin(p); break; case 4: x += (b3 * r1) - (b4 * r2); b4 = 0.996f * ((b3 * r2) + (b4 * r1)); b3 = 0.996f * x; break; } x *= (we + dy * e); *out1++ = a; *out2++ = dr * b + x; } buf1 = b1; buf2 = b2; buf3 = b3; buf4 = b4; phi = p; dphi = dp; sig = s; bold = bo; num = (n > 100000) ? 100000 : n; env = e; saw = sw; dsaw = dsw; res1 = r1; res2 = r2; }
};
}
