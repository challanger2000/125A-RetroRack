// Copyright (c) 2008 Paul Kellett; MIT, see LICENSE-mda.txt.
// Rack-specific checked float-to-integer boundary; original defined arithmetic unchanged.
#pragma once
#include <cmath>
#include <cstdint>
#include <limits>
namespace rack_dither_dsp {
using VstInt32=int;
struct Dither {
static float quantize(float scaled,float wi) noexcept {if(!std::isfinite(scaled)||scaled>=2147483648.f||scaled< -2147483648.f)return std::numeric_limits<float>::quiet_NaN();return wi*(float)(VstInt32)scaled;}
uint32_t randomState=1;
int rand(){randomState=randomState*214013u+2531011u;return int((randomState>>16)&32767u);}
float fParam0=.50f,fParam1=.88f,fParam2=.50f,fParam3=.50f,fParam4=0;
float dith=0,shap=0,sh1=0,sh2=0,sh3=0,sh4=0,offs=0,bits=0,wlen=0,gain=0;VstInt32 rnd1=0,rnd3=0;
explicit Dither(float){setParameter(0,.5f);}
void setParameter(VstInt32 index,float value) { switch (index) { case 0: fParam0 = value; break; case 1: fParam1 = value; break; case 2: fParam2 = value; break; case 3: fParam3 = value; break; case 4: fParam4 = value; break; } gain = 1.0f; bits = 8.0f + 2.0f * (float)floor(8.9f * fParam0); if (fParam4 > 0.1f) { wlen = 32.0f; gain = (1.0f - fParam4); gain *= gain; } else wlen = (float)pow(2.0f, bits - 1.0f); offs = (4.0f * fParam3 - 1.5f) / wlen; dith = 2.0f * fParam2 / (wlen * (float)32767); shap = 0.0f; switch ((VstInt32)(fParam1 * 3.9)) { case 0: dith = 0.0f; break; case 3: shap = 0.5f; break; default: break; } }
void processReplacing(const float* const* inputs,float* const* outputs,VstInt32 sampleFrames) { const float* in1 = inputs[0]; const float* in2 = inputs[1]; float* out1 = outputs[0]; float* out2 = outputs[1]; float a, b, aa, bb; float sl = shap, s1 = sh1, s2 = sh2, s3 = sh3, s4 = sh4; float dl = dith; float o = offs, w = wlen, wi = 1.0f / wlen; float g = gain; VstInt32 r1 = rnd1, r2, r3 = rnd3, r4; VstInt32 m = 1; if ((VstInt32)(fParam1 * 3.9f) == 1) m = 0; while (--sampleFrames >= 0) { a = *in1++; b = *in2++; r2 = r1; r4 = r3; if (m == 0) { r4 = rand() & 0x7FFF; r2 = (r4 & 0x7F) << 8; } r1 = rand() & 0x7FFF; r3 = (r1 & 0x7F) << 8; a = g * a + sl * (s1 + s1 - s2); aa = a + o + dl * (float)(r1 - r2); if (aa < 0.0f) aa -= wi; aa = quantize(w * aa,wi); s2 = s1; s1 = a - aa; b = g * b + sl * (s3 + s3 - s4); bb = b + o + dl * (float)(r3 - r4); if (bb < 0.0f) bb -= wi; bb = quantize(w * bb,wi); s4 = s3; s3 = b - bb; *out1++ = aa; *out2++ = bb; } sh1 = s1; sh2 = s2; sh3 = s3; sh4 = s4; rnd1 = r1; rnd3 = r3; }
};
}
