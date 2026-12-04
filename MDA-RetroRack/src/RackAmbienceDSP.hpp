#pragma once
#include "../research/portable-pilot/Batch5DSP.hpp"
#include <cmath>
namespace rack_ambience_dsp {
struct Ambience : batch5_dsp::Ambience {
using batch5_dsp::Ambience::Ambience; using VstInt32=batch5_dsp::VstInt32;
bool fault=false;
bool finite() const noexcept {return !fault && std::isfinite(fil) && pos>=0 && pos<=1023;}
void processReplacing(const float* const* inputs,float* const* outputs,VstInt32 sampleFrames) { if(fault)return; if(!finite() || !std::isfinite(size) || size<0.025f || size>2.69f){fault=true;return;} const float* in1 = inputs[0]; const float* in2 = inputs[1]; float* out1 = outputs[0]; float* out2 = outputs[1]; float a, b, r; float t, f = fil, fb = fbak, dmp = damp, y = dry, w = wet; VstInt32 p = pos, d1, d2, d3, d4; if (rdy == 0) suspend(); d1 = (p + (VstInt32)(107 * size)) & 1023; d2 = (p + (VstInt32)(142 * size)) & 1023; d3 = (p + (VstInt32)(277 * size)) & 1023; d4 = (p + (VstInt32)(379 * size)) & 1023; while (--sampleFrames >= 0) { a = *in1++; b = *in2++; f += dmp * (w * (a + b) - f); r = f; t = *(buf1 + p); r -= fb * t; if(!std::isfinite(r)){fault=true;return;} *(buf1 + d1) = r; r += t; t = *(buf2 + p); r -= fb * t; if(!std::isfinite(r)){fault=true;return;} *(buf2 + d2) = r; r += t; t = *(buf3 + p); r -= fb * t; if(!std::isfinite(r)){fault=true;return;} *(buf3 + d3) = r; r += t; a = y * a + r - f; t = *(buf4 + p); r -= fb * t; if(!std::isfinite(r)){fault=true;return;} *(buf4 + d4) = r; r += t; b = y * b + r - f; ++p &= 1023; ++d1 &= 1023; ++d2 &= 1023; ++d3 &= 1023; ++d4 &= 1023; *out1++ = a; *out2++ = b; } pos = p; if (fabs(f) > 1.0e-10) { fil = f; den = 0; } else { fil = 0.0f; if (den == 0) { den = 1; suspend(); } } }
};
}
