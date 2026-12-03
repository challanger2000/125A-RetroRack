// Copyright (c) 2008 Paul Kellett; MIT, see LICENSE-mda.txt.
// Extracted original setter and replacing bodies, comments/whitespace removed.
#pragma once
#include <math.h>
namespace original_batch4 {
using VstInt32=int;
// abd92f3992a3c32ec1749aa8533105aacbe5b487
struct Delay {
float fParam0=.50f,fParam1=.27f,fParam2=.70f,fParam3=.50f,fParam4=.33f,fParam5=.50f;
float buffer[32768]{};VstInt32 size=32766,ipos=0,ldel=0,rdel=0;
float wet=0,dry=0,fbk=0,lmix=0,hmix=0,fil=0,fil0=0,rate;
float getSampleRate() const{return rate;}
explicit Delay(float sr):rate(sr){setParameter(0,.5f);}
void setParameter(VstInt32 index,float value) { float tmp; switch (index) { case 0: fParam0 = value; break; case 1: fParam1 = value; break; case 2: fParam2 = value; break; case 3: fParam3 = value; break; case 4: fParam4 = value; break; case 5: fParam5 = value; break; } ldel = (VstInt32)(size * fParam0 * fParam0); if (ldel < 4) ldel = 4; switch (int(fParam1 * 17.9f)) { case 17: tmp = 0.5000f; break; case 16: tmp = 0.6667f; break; case 15: tmp = 0.7500f; break; case 14: tmp = 0.8333f; break; case 13: tmp = 1.0000f; break; case 12: tmp = 1.2000f; break; case 11: tmp = 1.3333f; break; case 10: tmp = 1.5000f; break; case 9: tmp = 2.0000f; break; default: tmp = 4.0f * fParam1; break; } rdel = (VstInt32)(size * fParam0 * fParam0 * tmp); if (rdel > size) rdel = size; if (rdel < 4) rdel = 4; fil = fParam3; if (fParam3 > 0.5f) { fil = 0.5f * fil - 0.25f; lmix = -2.0f * fil; hmix = 1.0f; } else { hmix = 2.0f * fil; lmix = 1.0f - hmix; } fil = (float)exp(-6.2831853f * pow(10.0f, 2.2f + 4.5f * fil) / getSampleRate()); fbk = 0.495f * fParam2; wet = 1.0f - fParam4; wet = fParam5 * (1.0f - wet * wet); dry = fParam5 * 2.0f * (1.0f - fParam4 * fParam4); }
void processReplacing(float** inputs,float** outputs,VstInt32 sampleFrames) { float* in1 = inputs[0]; float* in2 = inputs[1]; float* out1 = outputs[0]; float* out2 = outputs[1]; float a, b, ol, or_, w = wet, y = dry, fb = fbk; float lx = lmix, hx = hmix, f = fil, f0 = fil0, tmp; VstInt32 i = ipos, l, r, s = size; l = (i + ldel) % (s + 1); r = (i + rdel) % (s + 1); --in1; --in2; --out1; --out2; while (--sampleFrames >= 0) { a = *++in1; b = *++in2; ol = *(buffer + l); or_ = *(buffer + r); tmp = w * (a + b) + fb * (ol + or_); f0 = f * (f0 - tmp) + tmp; *(buffer + i) = lx * f0 + hx * tmp; i--; if (i < 0) i = s; l--; if (l < 0) l = s; r--; if (r < 0) r = s; *++out1 = y * a + ol; *++out2 = y * b + or_; } ipos = i; if (fabs(f0) < 1.0e-10) fil0 = 0.0f; else fil0 = f0; }
};
// 9f6e5614e06065349195da503babe2dc008255c6
struct DubDelay {
float fParam0=.30f,fParam1=.70f,fParam2=.40f,fParam3=0,fParam4=.50f,fParam5=.33f,fParam6=.50f;
float buffer[323768]{};VstInt32 size=323766,ipos=0;
float wet=0,dry=0,fbk=0,lmix=0,hmix=0,fil=0,fil0=0,env=0,rel=0,del=0,mod=0,phi=0,dphi=0,dlbuf=0,rate;
float getSampleRate() const{return rate;}
explicit DubDelay(float sr):rate(sr){setParameter(0,.5f);}
void setParameter(VstInt32 index,float value) { float fs = getSampleRate(); if (fs < 8000.0f) fs = 44100.0f; switch (index) { case 0: fParam0 = value; break; case 1: fParam1 = value; break; case 2: fParam2 = value; break; case 3: fParam3 = value; break; case 4: fParam4 = value; break; case 5: fParam5 = value; break; case 6: fParam6 = value; break; } del = fParam0 * fParam0 * (float)size; mod = 0.049f * fParam3 * del; fil = fParam2; if (fParam2 > 0.5f) { fil = 0.5f * fil - 0.25f; lmix = -2.0f * fil; hmix = 1.0f; } else { hmix = 2.0f * fil; lmix = 1.0f - hmix; } fil = (float)exp(-6.2831853f * pow(10.0f, 2.2f + 4.5f * fil) / fs); fbk = (float)fabs(2.2f * fParam1 - 1.1f); if (fParam1 > 0.5f) rel = 0.9997f; else rel = 0.8f; wet = 1.0f - fParam5; wet = fParam6 * (1.0f - wet * wet); dry = fParam6 * 2.0f * (1.0f - fParam5 * fParam5); dphi = 628.31853f * (float)pow(10.0f, 3.0f * fParam4 - 2.0f) / fs; }
void processReplacing(float** inputs,float** outputs,VstInt32 sampleFrames) { float* in1 = inputs[0]; float* in2 = inputs[1]; float* out1 = outputs[0]; float* out2 = outputs[1]; float a, b, ol, w = wet, y = dry, fb = fbk, dl = dlbuf, db = dlbuf, ddl = 0.0f; float lx = lmix, hx = hmix, f = fil, f0 = fil0, tmp; float e = env, g, r = rel; float twopi = 6.2831853f; VstInt32 i = ipos, l, s = size, k = 0; --in1; --in2; --out1; --out2; while (--sampleFrames >= 0) { a = *++in1; b = *++in2; if (k == 0) { db += 0.01f * (del - db - mod - mod * (float)sin(phi)); ddl = 0.01f * (db - dl); phi += dphi; if (phi > twopi) phi -= twopi; k = 100; } k--; dl += ddl; i--; if (i < 0) i = s; l = (VstInt32)dl; tmp = dl - (float)l; l += i; if (l > s) l -= (s + 1); ol = *(buffer + l); l++; if (l > s) l = 0; ol += tmp * (*(buffer + l) - ol); tmp = a + fb * ol; f0 = f * (f0 - tmp) + tmp; tmp = lx * f0 + hx * tmp; g = (tmp < 0.0f) ? -tmp : tmp; e *= r; if (g > e) e = g; if (e > 1.0f) tmp /= e; *(buffer + i) = tmp; ol *= w; *++out1 = y * a + ol; *++out2 = y * b + ol; } ipos = i; dlbuf = dl; if (fabs(f0) < 1.0e-10) { fil0 = 0.0f; env = 0.0f; } else { fil0 = f0; env = e; } }
};
// e59c0be3ec9ce1497ccb5975e90a1c395a4d5fac
struct ThruZero {
struct Program{float param[5]{.30f,.43f,.47f,.30f,1.f};};
Program programs[4];int curProgram=0;float rate,rat=0,dep=0,wet=0,dry=0,fb=0,dem=0,phi=0,fb1=0,fb2=0,deps=0;
float buffer[2048]{},buffer2[2048]{};VstInt32 bufpos=0;
float getSampleRate() const{return rate;}
explicit ThruZero(float sr):rate(sr){resume();programs[1].param[0]=.50f;programs[1].param[1]=.20f;programs[1].param[2]=.47f;programs[2].param[0]=.60f;programs[2].param[1]=.60f;programs[2].param[2]=.35f;programs[2].param[4]=.70f;programs[3].param[0]=.75f;programs[3].param[1]=1.f;programs[3].param[2]=.50f;programs[3].param[3]=.75f;programs[3].param[4]=1.f;phi=fb=fb1=fb2=deps=0.f;}
void resume() { float* param = programs[curProgram].param; rat = (float)(pow(10.0f, 3.f * param[0] - 2.f) * 2.f / getSampleRate()); dep = 2000.0f * param[1] * param[1]; dem = dep - dep * param[4]; dep -= dem; wet = param[2]; dry = 1.f - wet; if (param[0] < 0.01f) { rat = 0.0f; phi = (float)0.0f; } fb = 1.9f * param[3] - 0.95f; }
void setParameter(VstInt32 index,float value) { if (index == 3) phi = 0.0f; programs[curProgram].param[index] = value; resume(); }
void processReplacing(float** inputs,float** outputs,VstInt32 sampleFrames) { float* in1 = inputs[0]; float* in2 = inputs[1]; float* out1 = outputs[0]; float* out2 = outputs[1]; float a, b, f = fb, f1 = fb1, f2 = fb2, ph = phi; float ra = rat, de = dep, we = wet, dr = dry, ds = deps, dm = dem; VstInt32 tmp, tmpi, bp = bufpos; float tmpf, dpt; --in1; --in2; --out1; --out2; while (--sampleFrames >= 0) { a = *++in1; b = *++in2; ph += ra; if (ph > 1.0f) ph -= 2.0f; bp--; bp &= 0x7FF; *(buffer + bp) = a + f * f1; *(buffer2 + bp) = b + f * f2; dpt = tmpf = dm + de * (1.0f - ph * ph); tmp = int(tmpf); tmpf -= tmp; tmp = (tmp + bp) & 0x7FF; tmpi = (tmp + 1) & 0x7FF; f1 = *(buffer + tmp); f2 = *(buffer2 + tmp); f1 = tmpf * (*(buffer + tmpi) - f1) + f1; f2 = tmpf * (*(buffer2 + tmpi) - f2) + f2; a = a * dr - f1 * we; b = b * dr - f2 * we; *++out1 = a; *++out2 = b; } if (fabs(f1) > 1.0e-10) { fb1 = f1; fb2 = f2; } else fb1 = fb2 = 0.0f; phi = ph; deps = ds; bufpos = bp; }
};
// b04f605009639785ad4e43c5391d610bd162c108
struct Degrade {
struct degrader {
float fi2=0,fo2=0,clp=0,lin=0,lin2=0,g1=0,g2=0,g3=0,mode=0;
float buf0=0,buf1=0,buf2=0,buf3=0,buf4=0,buf5=0,buf6=0,buf7=0,buf8=0,buf9=0;int tn=0,tcount=0;
void init() { buf0 = buf1 = buf2 = buf3 = buf4 = buf5 = buf6 = buf7 = buf8 = buf9 = 0.0f; }
void update(float fParam1,float fParam2,float fParam3,float fParam4,float fParam5,float fParam6,float sampleRate) { float f; if (fParam3 > 0.5) { f = fParam3 - 0.5f; mode = 1.0f; } else { f = 0.5f - fParam3; mode = 0.0f; } tn = (int)exp(18.0f * f); tcount = 1; clp = (float)(pow(10.0, (-1.5 + 1.5 * fParam1))); float hz = (float)pow(10.0f, 2.30104f + 2.f * fParam4); float j, k, r = 0.999f; j = r * r - 1; k = (float)(2.f - 2.f * r * r * cos(0.647f * hz / sampleRate)); fo2 = (float)((sqrt(k * k - 4.f * j * j) - k) / (2.f * j)); fi2 = (1.f - fo2); fi2 = fi2 * fi2; fi2 = fi2 * fi2; float _g1 = (float)(pow(2.0, 2.0 + int(fParam2 * 12.0))); g2 = (float)(1.0 / (2.0 * _g1)); if (fParam3 > 0.5) g1 = -_g1 / (float)tn; else g1 = -_g1; g3 = (float)(pow(10.0, 2.0 * fParam6 - 1.0)); if (fParam5 > 0.5) { lin = (float)(pow(10.0, 0.3 * (0.5 - fParam5))); lin2 = lin; } else { lin = (float)pow(10.0, 0.3 * (fParam5 - 0.5)); lin2 = 1.0; } }
void process(float* in,float* out,int sampleFrames) { float b0 = buf0, l = lin, l2 = lin2; float cl = clp, i2 = fi2, o2 = fo2; float b1 = buf1, b2 = buf2, b3 = buf3, b4 = buf4, b5 = buf5; float b6 = buf6, b7 = buf7, b8 = buf8, b9 = buf9; float gi = g1, go = g2, ga = g3, m = mode; int n = tn, t = tcount; --in; --out; while (--sampleFrames >= 0) { b0 = *++in + m * b0; if (t == n) { t = 0; b5 = (float)(go * int(b0 * gi)); if (b5 > 0) { b5 = (float)pow(b5, l2); if (b5 > cl) b5 = cl; } else { b5 = -(float)pow(-b5, l); if (b5 < -cl) b5 = -cl; } b0 = 0; } t = t + 1; b1 = i2 * (b5 * ga) + o2 * b1; b2 = b1 + o2 * b2; b3 = b2 + o2 * b3; b4 = b3 + o2 * b4; b6 = i2 * b4 + o2 * b6; b7 = b6 + o2 * b7; b8 = b7 + o2 * b8; b9 = b8 + o2 * b9; *++out = b9; } if (fabs(b1) < 1.0e-10) { buf1 = 0.f; buf2 = 0.f; buf3 = 0.f; buf4 = 0.f; buf6 = 0.f; buf7 = 0.f; buf8 = 0.f; buf9 = 0.f; buf0 = 0.f; buf5 = 0.f; } else { buf1 = b1; buf2 = b2; buf3 = b3; buf4 = b4; buf6 = b6; buf7 = b7; buf8 = b8, buf9 = b9; buf0 = b0; buf5 = b5; tcount = t; } }
} left,right;
float fParam1=.8f,fParam2=.50f,fParam3=.65f,fParam4=.9f,fParam5=.58f,fParam6=.5f,rate;
float getSampleRate() const{return rate;}
explicit Degrade(float sr):rate(sr){left.init();right.init();setParameter(5,.5f);}
void setParameter(VstInt32 index,float value) { switch (index) { case 0: fParam1 = value; break; case 1: fParam2 = value; break; case 2: fParam3 = value; break; case 3: fParam4 = value; break; case 4: fParam5 = value; break; case 5: fParam6 = value; break; } left.update(fParam1, fParam2, fParam3, fParam4, fParam5, fParam6, getSampleRate()); right.update(fParam1, fParam2, fParam3, fParam4, fParam5, fParam6, getSampleRate()); }
void processReplacing(float** inputs,float** outputs,VstInt32 sampleFrames) { left.process(inputs[0], outputs[0], int(sampleFrames)); right.process(inputs[1], outputs[1], int(sampleFrames)); }
};
}
