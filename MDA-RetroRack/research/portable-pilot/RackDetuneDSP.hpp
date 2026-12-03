// Copyright (c) 2008 Paul Kellett; MIT, see LICENSE-mda.txt.
// Derived from pinned Batch5DSP.hpp: wrap only the otherwise invalid physical read endpoint.
#pragma once
#include <math.h>
#include <cstring>
namespace rack_detune_dsp {
using VstInt32=int;
struct Detune {
struct Program{float param[4]{.20f,.90f,.50f,.50f};};
Program programs[3];int curProgram=0;float buf[4096]{},win[4096]{};VstInt32 buflen=0,pos0=0;float rate,bufres=0,semi=0,pos1=0,dpos1=0,pos2=0,dpos2=0,wet=0,dry=0;
float getSampleRate() const{return rate;}
explicit Detune(float sr):rate(sr){programs[2].param[0]=.8f;programs[2].param[1]=.7f;suspend();semi=3.0f*.20f*.20f*.20f;dpos2=(float)pow(1.0594631f,semi);dpos1=1.0f/dpos2;wet=1.0f;dry=wet-wet*.90f*.90f;wet=(wet+wet-wet*.90f)*.90f;}
void suspend() { memset(buf, 0, sizeof(buf)); memset(win, 0, sizeof(win)); pos0 = 0; pos1 = pos2 = 0.0f; buflen = 1 << (8 + (VstInt32)(4.9f * programs[curProgram].param[3])); if (buflen > 4096) buflen = 4096; bufres = 1000.0f * (float)buflen / getSampleRate(); VstInt32 i; double p = 0.0, dp = 6.28318530718 / buflen; for (i = 0; i < buflen; i++) { win[i] = (float)(0.5 - 0.5 * cos(p)); p += dp; } }
void setParameter(VstInt32 which,float value) { float* param = programs[curProgram].param; param[which] = value; switch (which) { case 0: semi = 3.0f * param[0] * param[0] * param[0]; dpos2 = (float)pow(1.0594631f, semi); dpos1 = 1.0f / dpos2; break; case 1: case 2: wet = (float)pow(10.0f, 2.0f * param[2] - 1.0f); dry = wet - wet * param[1] * param[1]; wet = (wet + wet - wet * param[1]) * param[1]; break; case 3: { VstInt32 tmp = 1 << (8 + (VstInt32)(4.9f * param[3])); if (tmp != buflen) { buflen = tmp; if (buflen > 4096) buflen = 4096; bufres = 1000.0f * (float)buflen / getSampleRate(); VstInt32 i; double p = 0.0, dp = 6.28318530718 / buflen; for (i = 0; i < buflen; i++) { win[i] = (float)(0.5 - 0.5 * cos(p)); p += dp; } } break; } default: break; } }
void processReplacing(const float* const* inputs,float* const* outputs,VstInt32 sampleFrames) { const float* in1 = inputs[0]; const float* in2 = inputs[1]; float* out1 = outputs[0]; float* out2 = outputs[1]; float a, b, c, d; float x, w = wet, y = dry, p1 = pos1, p1f, d1 = dpos1; float p2 = pos2, d2 = dpos2; VstInt32 p0 = pos0, p1i, p2i; VstInt32 l = buflen - 1, lh = buflen >> 1; float lf = (float)buflen; while (--sampleFrames >= 0) { a = *in1++; b = *in2++; c = y * a; d = y * b; --p0 &= l; *(buf + p0) = w * (a + b); p1 -= d1; if (p1 < 0.0f) p1 += lf; p1i = (VstInt32)p1; p1f = p1 - (float)p1i; a = *(buf + (p1i == 4096 ? 0 : p1i)); ++p1i &= l; a += p1f * (*(buf + p1i) - a); p2i = (p1i + lh) & l; b = *(buf + p2i); ++p2i &= l; b += p1f * (*(buf + p2i) - b); p2i = (p1i - p0) & l; x = *(win + p2i); c += b + x * (a - b); p2 -= d2; if (p2 < 0.0f) p2 += lf; p1i = (VstInt32)p2; p1f = p2 - (float)p1i; a = *(buf + (p1i == 4096 ? 0 : p1i)); ++p1i &= l; a += p1f * (*(buf + p1i) - a); p2i = (p1i + lh) & l; b = *(buf + p2i); ++p2i &= l; b += p1f * (*(buf + p2i) - b); p2i = (p1i - p0) & l; x = *(win + p2i); d += b + x * (a - b); *out1++ = c; *out2++ = d; } pos0 = p0; pos1 = p1; pos2 = p2; }
};
}
