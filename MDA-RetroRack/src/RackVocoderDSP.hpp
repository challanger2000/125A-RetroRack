// Copyright (c) 2008 Paul Kellett; MIT, see LICENSE-mda.txt.
#pragma once
#include "../research/portable-pilot/Batch6DSP.hpp"
namespace rack_vocoder_dsp {
struct Vocoder : batch6_dsp::Vocoder {
    using batch6_dsp::Vocoder::Vocoder;
    using VstInt32=batch6_dsp::VstInt32;
    // Preserve independent carrier and modulator histories across callbacks.
    void processReplacing(const float* const* inputs,float* const* outputs,VstInt32 sampleFrames) { const float* in1 = inputs[0]; const float* in2 = inputs[1]; float* out1 = outputs[0]; float* out2 = outputs[1]; float a, b, o = 0.0f, aa, bb, oo = kout, g = gain, ht = thru, hh = high, tmp; VstInt32 i, k = kval, sw = swap, nb = nbnd; while (--sampleFrames >= 0) { a = *in1++; b = *in2++; if (sw == 0) { tmp = a; a = b; b = tmp; } tmp = a - f[0][7]; f[0][7] = a; a = tmp; if (tmp < 0.0f) tmp = -tmp; f[0][11] -= f[0][12] * (f[0][11] - tmp); o = f[0][11] * (ht * a + hh * (b - f[0][3])); f[0][3] = b; if (++k & 0x1) { oo = 0.0f; aa = a + f[0][9] - f[0][8] - f[0][8]; f[0][9] = f[0][8]; f[0][8] = a; bb = b + f[0][5] - f[0][4] - f[0][4]; f[0][5] = f[0][4]; f[0][4] = b; for (i = 1; i < nb; i++) { tmp = f[i][0] * f[i][3] + f[i][1] * f[i][4] + bb; f[i][4] = f[i][3]; f[i][3] = tmp; tmp += f[i][2] * f[i][5] + f[i][1] * f[i][6]; f[i][6] = f[i][5]; f[i][5] = tmp; tmp = f[i][0] * f[i][7] + f[i][1] * f[i][8] + aa; f[i][8] = f[i][7]; f[i][7] = tmp; tmp += f[i][2] * f[i][9] + f[i][1] * f[i][10]; f[i][10] = f[i][9]; f[i][9] = tmp; if (tmp < 0.0f) tmp = -tmp; f[i][11] -= f[i][12] * (f[i][11] - tmp); oo += f[i][5] * f[i][11]; } } o += oo * g; if (isnan(o)) o = 0.0f; if (o < -1.0f) o = -1.0f; if (o > 1.0f) o = 1.0f; *out1++ = o; *out2++ = o; } kout = oo; kval = k & 0x1; if (fabs(o) > 10.0f) suspend(); }
};
}
