// Copyright (c) 2008 Paul Kellett; MIT, see LICENSE-mda.txt.
// Process routines derived verbatim except marked checked writes and
// index preflight from the pinned Batch7DSP/Batch8DSP original references.
// Keep the original headers unchanged for the independent PCM comparison.
#pragma once
#include "../research/portable-pilot/Batch7DSP.hpp"
#include "../research/portable-pilot/Batch8DSP.hpp"
#include <cmath>
#include <initializer_list>

namespace rack_checked_buffer_dsp {
using VstInt32=int;
// Invariant: the original constructors/reset initialize finite buffers.
// Only the checked routines below may subsequently mutate those buffers.
// A failed write latches the instance fault; Processor discards its scratch
// output and bypasses the instance. No rollback of internal prefix state.
struct CheckedWrites {
    bool fault=false;
    bool store(float& destination,float value) noexcept {
        if(!std::isfinite(value)){fault=true;return false;}
        destination=value;return true;
    }
    bool checkFrame(const float* data,int n) noexcept {
        for(int i=0;i<n;++i)if(!std::isfinite(data[i])){fault=true;return false;}
        return true;
    }
};
struct Combo : batch7_dsp::Combo, CheckedWrites {
    using batch7_dsp::Combo::Combo;
    bool finite() const noexcept {
        if(fault||bufpos<0||bufpos>=1000)return false;
        for(float v:{ff1,ff2,ff3,ff4,ff5,ff6,ff7,ff8,ff9,ff10,hh0,hh1})
            if(!std::isfinite(v))return false;
        return true;
    }
    void processReplacing(const float* const* inputs,float* const* outputs,VstInt32 sampleFrames) { if (!finite() || sampleFrames<0 || sampleFrames>8192 || del1<0 || del1>=1000 || del2<0 || del2>=1000) { fault=true; return; } const float* in1 = inputs[0]; const float* in2 = inputs[1]; float* out1 = outputs[0]; float* out2 = outputs[1]; float a, b, trm, m1 = mix1, m2 = mix2, clp = clip; float o = lpf, i = 1.f - lpf, o2 = hpf, bi = bias, drv = drive; float f1 = ff1, f2 = ff2, f3 = ff3, f4 = ff4, f5 = ff5; float a2, b2, f6 = ff6, f7 = ff7, f8 = ff8, f9 = ff9, f10 = ff10; float hf = hhf, hq = hhq, h0 = hh0, h1 = hh1; VstInt32 d1 = del1, d2 = del2, bp = bufpos; trm = trim * i * i * i * i; if (ster) { while (--sampleFrames >= 0) { a = drv * (*in1++ + bi); a2 = drv * (*in2++ + bi); if (mode) { b = (a > 0.f) ? a : -a; b2 = (a2 > 0.f) ? a2 : -a2; b = a / (1.f + b); b2 = a2 / (1.f + b2); } else { b = (a > clp) ? clp : a; b2 = (a2 > clp) ? clp : a2; b = (a < -clp) ? -clp : b; b2 = (a2 < -clp) ? -clp : b2; } if(!store(buffer[bp],b))return; if(!store(buffe2[bp],b2))return; b += (m1 * *(buffer + ((bp + d1) % 1000))) + (m2 * *(buffer + ((bp + d2) % 1000))); b2 += (m1 * *(buffe2 + ((bp + d1) % 1000))) + (m2 * *(buffe2 + ((bp + d2) % 1000))); f1 = o * f1 + trm * b; f6 = o * f6 + trm * b2; f2 = o * f2 + f1; f7 = o * f7 + f6; f3 = o * f3 + f2; f8 = o * f8 + f7; f4 = o * f4 + f3; f9 = o * f9 + f8; f5 = o2 * (f5 - f4) + f4; f10 = o2 * (f10 - f9) + f9; b = f4 - f5; b2 = f9 - f10; bp = (bp == 0) ? 999 : bp - 1; *out1++ = b; *out2++ = b2; } } else { if (mode) { while (--sampleFrames >= 0) { a = drv * (*in1++ + *in2++ + bi); h0 += hf * (h1 + a); h1 -= hf * (h0 + hq * h1); a += h1; b = (a > 0.f) ? a : -a; b = a / (1.f + b); if(!store(buffer[bp],b))return; b += (m1 * *(buffer + ((bp + d1) % 1000))) + (m2 * *(buffer + ((bp + d2) % 1000))); f1 = o * f1 + trm * b; f2 = o * f2 + f1; f3 = o * f3 + f2; f4 = o * f4 + f3; f5 = o2 * (f5 - f4) + f4; b = f4 - f5; bp = (bp == 0) ? 999 : bp - 1; *out1++ = b; *out2++ = b; } } else { while (--sampleFrames >= 0) { a = drv * (*in1++ + *in2++ + bi); h0 += hf * (h1 + a); h1 -= hf * (h0 + hq * h1); a += h1; b = (a > clp) ? clp : a; b = (a < -clp) ? -clp : b; if(!store(buffer[bp],b))return; b += (m1 * *(buffer + ((bp + d1) % 1000))) + (m2 * *(buffer + ((bp + d2) % 1000))); f1 = o * f1 + trm * b; f2 = o * f2 + f1; f3 = o * f3 + f2; f4 = o * f4 + f3; f5 = o2 * (f5 - f4) + f4; b = f4 - f5; bp = (bp == 0) ? 999 : bp - 1; *out1++ = b; *out2++ = b; } } } bufpos = bp; ff1=f1; ff2=f2; ff3=f3; ff4=f4; ff5=f5; ff6=f6; ff7=f7; ff8=f8; ff9=f9; ff10=f10; hh0=h0; hh1=h1; }
};
// Keep Leslie's scalar trig evaluation independent of compiler call-site fusion.
// The original DSP reference remains unchanged.
#if defined(_MSC_VER)
#define MDA_LES_MATH_NOINLINE __declspec(noinline)
#else
#define MDA_LES_MATH_NOINLINE __attribute__((noinline))
#endif
MDA_LES_MATH_NOINLINE inline float leslieCos(float x){return std::cos(x);}
MDA_LES_MATH_NOINLINE inline float leslieSin(float x){return std::sin(x);}
#undef MDA_LES_MATH_NOINLINE
struct Leslie : batch7_dsp::Leslie, CheckedWrites {
    using batch7_dsp::Leslie::Leslie;
    int rotorRemaining=0;
    // hpos retains the original interpolation rounding; delayPos indexes the
    // complete 256-cell history required by the supported high sample rates.
    int delayPos=0;
    bool rotorInitialized=false;
    bool finite() const noexcept {
        if(fault||hpos<0||hpos>200||delayPos<0||delayPos>=256||rotorRemaining<0||rotorRemaining>32)return false;
        for(float v:{fbuf1,fbuf2,hspd,lspd,hphi,lphi,chp,dchp,clp,dclp,shp,dshp,slp,dslp})
            if(!std::isfinite(v))return false;
        return true;
    }
    void processReplacing(const float* const* inputs,float* const* outputs,VstInt32 sampleFrames) { if(!finite() || sampleFrames<0 || sampleFrames>8192 || !std::isfinite(hdep) || hdep<0.f) { fault=true; return; } const float* in1 = inputs[0]; const float* in2 = inputs[1]; float* out1 = outputs[0]; float* out2 = outputs[1]; float a, c, d, g = gain, h, l; float fo = filo, fb1 = fbuf1, fb2 = fbuf2; float hl = hlev, hs = hspd, ht, hm = hmom, hp = hphi, hw = hwid, hd = hdep; float ll = llev, ls = lspd, lt, lm = lmom, lp = lphi, lw = lwid; float hint, k0 = 0.03125f, k1 = 32.f; VstInt32 hdd, hdd2, k = rotorRemaining, hps = hpos, rp = delayPos; ht = hset * (1.f - hm); lt = lset * (1.f - lm); if(!rotorInitialized && sampleFrames>0){chp = (float)leslieCos(hp); chp *= chp * chp; clp = (float)leslieCos(lp); shp = (float)leslieSin(hp); slp = (float)leslieSin(lp); rotorInitialized=true;} while (--sampleFrames >= 0) { a = *in1++ + *in2++; if (k) k--; else { ls = (lm * ls) + lt; hs = (hm * hs) + ht; lp += k1 * ls; hp += k1 * hs; if(lp>=twopi)lp-=twopi; if(hp>=twopi)hp-=twopi; dchp = (float)leslieCos(hp + k1 * hs); dchp = k0 * (dchp * dchp * dchp - chp); dclp = k0 * ((float)leslieCos(lp + k1 * ls) - clp); dshp = k0 * ((float)leslieSin(hp + k1 * hs) - shp); dslp = k0 * ((float)leslieSin(lp + k1 * ls) - slp); k = (VstInt32)k1; } fb1 = fo * (fb1 - a) + a; fb2 = fo * (fb2 - fb1) + fb1; h = (g - hl * chp) * (a - fb2); l = (g - ll * clp) * fb2; if (hps > 0) hps--; else hps = 200; const float delay = hd * (1.0f + chp); if(!std::isfinite(delay)){fault=true;return;} hint = hps + (delay<0.f?0.f:delay); if(!(hint>=hps && hint<hps+255.f)){fault=true;return;} hdd = (int)hint; hint = hint - hdd; const int age=hdd-hps; rp=(rp+255)&255; hdd=(rp+age)&255; hdd2=(hdd+1)&255; if(!store(hbuf[rp],h))return; a = *(hbuf + hdd); h += a + hint * (*(hbuf + hdd2) - a); c = l + h; d = l + h; h *= hw * shp; l *= lw * slp; d += l - h; c += h - l; *out1++ = c; *out2++ = d; chp += dchp; clp += dclp; shp += dshp; slp += dslp; } lspd = ls; hspd = hs; hpos = hps; delayPos=rp; lphi=lp;hphi=hp;rotorRemaining=k;fbuf1=fb1;fbuf2=fb2; }
};
struct TalkBox : batch8_dsp::TalkBox, CheckedWrites {
    using batch8_dsp::TalkBox::TalkBox;
    // Each lag retains its original addition order; only traversal changes.
    void lpc(float* buf,float* car,VstInt32 n,VstInt32 o) { float z[ORD_MAX]{}, r[ORD_MAX]{}, k[ORD_MAX]{}, G, x; VstInt32 i, j; const int common=n-o; for(i=0;i<common;++i){const float v=buf[i];for(j=0;j<=o;++j)r[j]+=v*buf[i+j];}for(i=common;i<n;++i){const float v=buf[i];for(j=0;j<n-i;++j)r[j]+=v*buf[i+j];} r[0] *= 1.001f; float min = 0.00001f; if (r[0] < min) { for (i = 0; i < n; i++) buf[i] = 0.0f; return; } lpc_durbin(r, o, k, &G); for (i = 0; i <= o; i++) { if (k[i] > 0.995f) k[i] = 0.995f; else if (k[i] < -0.995f) k[i] = -.995f; } for (i = 0; i < n; i++) { x = G * car[i]; for (j = o; j > 0; j--) { x -= k[j] * z[j - 1]; z[j] = z[j - 1] + k[j] * x; } buf[i] = z[0] = x; } }
    bool finite() const noexcept {
        if(fault||N<1||N>1600||O<0||O>=50||O>=N||pos<0||pos>=N||K<0||K>1)return false;
        for(float v:{emphasis,FX,d0,d1,d2,d3,d4,u0,u1,u2,u3,u4})
            if(!std::isfinite(v))return false;
        return true;
    }
    void processReplacing(const float* const* inputs,float* const* outputs,VstInt32 sampleFrames) { if(!finite() || sampleFrames<0 || sampleFrames>8192) {fault=true;return;} const float* in1 = inputs[0]; const float* in2 = inputs[1]; if (swap) { in1 = inputs[1]; in2 = inputs[0]; } float* out1 = outputs[0]; float* out2 = outputs[1]; VstInt32 p0 = pos, p1 = (pos + N / 2) % N; float e = emphasis, w, o, x, dr, fx = FX; float p, q, h0 = 0.3f, h1 = 0.77f; while (--sampleFrames >= 0) { o = *in1++; x = *in2++; dr = o; p = d0 + h0 * x; d0 = d1; d1 = x - h0 * p; q = d2 + h1 * d4; d2 = d3; d3 = d4 - h1 * q; d4 = x; x = p + q; if (K++) { K = 0; if(!store(car1[p1],x)||!store(car0[p0],x))return; x = o - e; e = o; w = window[p0]; fx = buf0[p0] * w; if(!store(buf0[p0],x*w))return; if (++p0 >= N) { lpc(buf0, car0, N, O); if(!checkFrame(buf0,N))return; p0 = 0; } w = 1.0f - w; fx += buf1[p1] * w; if(!store(buf1[p1],x*w))return; if (++p1 >= N) { lpc(buf1, car1, N, O); if(!checkFrame(buf1,N))return; p1 = 0; } } p = u0 + h0 * fx; u0 = u1; u1 = fx - h0 * p; q = u2 + h1 * u4; u2 = u3; u3 = u4 - h1 * q; u4 = fx; x = p + q; o = wet * x + dry * dr; *out1++ = o; *out2++ = o; } emphasis = e; pos = p0; FX = fx; float den = 1.0e-10f; if (fabs(d0) < den) d0 = 0.0f; if (fabs(d1) < den) d1 = 0.0f; if (fabs(d2) < den) d2 = 0.0f; if (fabs(d3) < den) d3 = 0.0f; if (fabs(u0) < den) u0 = 0.0f; if (fabs(u1) < den) u1 = 0.0f; if (fabs(u2) < den) u2 = 0.0f; if (fabs(u3) < den) u3 = 0.0f; }
};
}
