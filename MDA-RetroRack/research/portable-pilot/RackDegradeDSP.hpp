// Copyright (c) 2008 Paul Kellett; MIT, see LICENSE-mda.txt.
// Pinned Batch4DSP.hpp Degrade, with an explicit guard before undefined int conversion.
#pragma once
#include <math.h>
#include <limits>
namespace rack_degrade_dsp {
using VstInt32=int;
static_assert(std::numeric_limits<int>::digits==31);
// b04f605009639785ad4e43c5391d610bd162c108
struct Degrade {
struct degrader {
bool conversionFault=false;
float fi2=0,fo2=0,clp=0,lin=0,lin2=0,g1=0,g2=0,g3=0,mode=0,quantizerScale=0;
float buf0=0,buf1=0,buf2=0,buf3=0,buf4=0,buf5=0,buf6=0,buf7=0,buf8=0,buf9=0;int tn=0,tcount=0,accumulated=0;
void init() { buf0 = buf1 = buf2 = buf3 = buf4 = buf5 = buf6 = buf7 = buf8 = buf9 = 0.0f; }
// Each group of four stages injects (1-pole)^4 only at its first stage.
// Preserve the equivalent unit-gain states when the pole is changed live.
void setPostFilter(float pole) noexcept {
    if (pole == fo2) return;
    const double ratio = (1.0 - pole) / (1.0 - fo2);
    const double square = ratio * ratio, cube = square * ratio;
    buf1 = static_cast<float>(buf1 * cube);
    buf2 = static_cast<float>(buf2 * square);
    buf3 = static_cast<float>(buf3 * ratio);
    buf6 = static_cast<float>(buf6 * cube);
    buf7 = static_cast<float>(buf7 * square);
    buf8 = static_cast<float>(buf8 * ratio);
    fo2 = pole;
}
void update(float fParam1,float fParam2,float fParam3,float fParam4,float fParam5,float fParam6,float sampleRate) { const float previousMode=mode; float f; if (fParam3 > 0.5) { f = fParam3 - 0.5f; mode = 1.0f; } else { f = 0.5f - fParam3; mode = 0.0f; } // Preserve the elapsed sample count across rate changes. A shorter
    // period triggers on the next sample if it has already elapsed.
    if(tn==0)tcount=1;
    tn=(int)exp(18.0f * f);
    if(mode!=previousMode){buf0=0.f;accumulated=0;} clp = (float)(pow(10.0, (-1.5 + 1.5 * fParam1))); float hz = (float)pow(10.0f, 2.30104f + 2.f * fParam4); float j, k, r = 0.999f; j = r * r - 1; k = (float)(2.f - 2.f * r * r * cos(0.647f * hz / sampleRate)); setPostFilter((float)((sqrt(k * k - 4.f * j * j) - k) / (2.f * j))); fi2 = (1.f - fo2); fi2 = fi2 * fi2; fi2 = fi2 * fi2; float _g1 = (float)(pow(2.0, 2.0 + int(fParam2 * 12.0))); quantizerScale = _g1; g2 = (float)(1.0 / (2.0 * _g1)); if (fParam3 > 0.5) g1 = -_g1 / (float)tn; else g1 = -_g1; g3 = (float)(pow(10.0, 2.0 * fParam6 - 1.0)); if (fParam5 > 0.5) { lin = (float)(pow(10.0, 0.3 * (0.5 - fParam5))); lin2 = lin; } else { lin = (float)pow(10.0, 0.3 * (fParam5 - 0.5)); lin2 = 1.0; } }
void process(const float* in,float* out,int sampleFrames) { float b0 = buf0, l = lin, l2 = lin2; float cl = clp, i2 = fi2, o2 = fo2; float b1 = buf1, b2 = buf2, b3 = buf3, b4 = buf4, b5 = buf5; float b6 = buf6, b7 = buf7, b8 = buf8, b9 = buf9; float gi = g1, go = g2, ga = g3, m = mode; int n = tn, t = tcount, count = accumulated; while (--sampleFrames >= 0) { b0 = *in++ + m * b0; if(m!=0.f)++count; if (t >= n) { t = 0; const float scale = m!=0.f && count!=n ? -quantizerScale / float(count) : gi; count=0; const float quantizerInput=b0 * scale; if (!(quantizerInput >= -2147483648.f && quantizerInput < 2147483648.f)) { conversionFault=true; return; } b5 = (float)(go * int(quantizerInput)); if (b5 > 0) { b5 = (float)pow(b5, l2); if (b5 > cl) b5 = cl; } else { b5 = -(float)pow(-b5, l); if (b5 < -cl) b5 = -cl; } b0 = 0; } t = t + 1; b1 = i2 * (b5 * ga) + o2 * b1; b2 = b1 + o2 * b2; b3 = b2 + o2 * b3; b4 = b3 + o2 * b4; b6 = i2 * b4 + o2 * b6; b7 = b6 + o2 * b7; b8 = b7 + o2 * b8; b9 = b8 + o2 * b9; *out++ = b9; } // Persist decimator progress and filter memory independently of callback size.
    buf0=b0;buf1=b1;buf2=b2;buf3=b3;buf4=b4;buf5=b5;buf6=b6;buf7=b7;buf8=b8;buf9=b9;tcount=t;accumulated=count; }
} left,right;
float fParam1=.8f,fParam2=.50f,fParam3=.65f,fParam4=.9f,fParam5=.58f,fParam6=.5f,rate;
float getSampleRate() const{return rate;}
explicit Degrade(float sr):rate(sr){left.init();right.init();setParameter(5,.5f);}
void setParameter(VstInt32 index,float value) { switch (index) { case 0: fParam1 = value; break; case 1: fParam2 = value; break; case 2: fParam3 = value; break; case 3: fParam4 = value; break; case 4: fParam5 = value; break; case 5: fParam6 = value; break; } left.update(fParam1, fParam2, fParam3, fParam4, fParam5, fParam6, getSampleRate()); right.update(fParam1, fParam2, fParam3, fParam4, fParam5, fParam6, getSampleRate()); }
void processReplacing(const float* const* inputs,float* const* outputs,VstInt32 sampleFrames) { left.process(inputs[0], outputs[0], int(sampleFrames)); right.process(inputs[1], outputs[1], int(sampleFrames)); }
};
}
