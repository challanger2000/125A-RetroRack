// Derived from pinned RackDetuneDSP.hpp (Paul Kellett, MIT).
#pragma once
#include "../research/portable-pilot/RackDetuneDSP.hpp"
#include <cmath>
namespace rack_detune_checked_dsp {
struct Detune : rack_detune_dsp::Detune {
using rack_detune_dsp::Detune::Detune; using VstInt32=rack_detune_dsp::VstInt32;
bool fault=false;
bool finite() const noexcept {return !fault && pos1>=0.f && pos1<=4096.f && pos2>=0.f && pos2<=4096.f && pos0>=0 && pos0<4096;}
void processReplacing(const float* const* inputs,float* const* outputs,VstInt32 sampleFrames) { if(fault)return; if(!finite() || buflen<256 || buflen>4096 || (buflen&(buflen-1))!=0){fault=true;return;} const float* in1 = inputs[0]; const float* in2 = inputs[1]; float* out1 = outputs[0]; float* out2 = outputs[1]; float a, b, c, d; float x, w = wet, y = dry, p1 = pos1, p1f, d1 = dpos1; float p2 = pos2, d2 = dpos2; VstInt32 p0 = pos0, p1i, p2i; VstInt32 l = buflen - 1, lh = buflen >> 1; float lf = (float)buflen; while (--sampleFrames >= 0) { a = *in1++; b = *in2++; c = y * a; d = y * b; --p0 &= l; const float stored=w * (a + b); if(!std::isfinite(stored)){fault=true;return;} *(buf + p0) = stored; p1 -= d1; if (p1 < 0.0f) p1 += lf; if(!(p1>=0.f && p1<=4096.f)){fault=true;return;} p1i = (VstInt32)p1; p1f = p1 - (float)p1i; a = *(buf + (p1i == 4096 ? 0 : p1i)); ++p1i &= l; a += p1f * (*(buf + p1i) - a); p2i = (p1i + lh) & l; b = *(buf + p2i); ++p2i &= l; b += p1f * (*(buf + p2i) - b); p2i = (p1i - p0) & l; x = *(win + p2i); c += b + x * (a - b); p2 -= d2; if (p2 < 0.0f) p2 += lf; if(!(p2>=0.f && p2<=4096.f)){fault=true;return;} p1i = (VstInt32)p2; p1f = p2 - (float)p1i; a = *(buf + (p1i == 4096 ? 0 : p1i)); ++p1i &= l; a += p1f * (*(buf + p1i) - a); p2i = (p1i + lh) & l; b = *(buf + p2i); ++p2i &= l; b += p1f * (*(buf + p2i) - b); p2i = (p1i - p0) & l; x = *(win + p2i); d += b + x * (a - b); *out1++ = c; *out2++ = d; } pos0 = p0; pos1 = p1; pos2 = p2; }
};
}
