// Copyright (c) 2008 Paul Kellett; MIT, see LICENSE-mda.txt.
// Extracted original setter and replacing bodies, comments/whitespace removed.
#pragma once
#include <math.h>
namespace original_extra {
using VstInt32=int;
// 6c55fa0ed6f4afee0f6afcdcce1e9d10e5dae0af
struct DeEss {
float fParam1=.15f,fParam2=.60f,fParam3=.50f,fbuf1=0,fbuf2=0,gai=0,thr=0,att=0,rel=0,env=0,fil=0;
explicit DeEss(float){setParameter(0,.5f);}
void setParameter(VstInt32 index,float value) { switch (index) { case 0: fParam1 = value; break; case 1: fParam2 = value; break; case 2: fParam3 = value; break; } thr = (float)pow(10.0f, 3.f * fParam1 - 3.f); att = 0.01f; rel = 0.992f; fil = 0.05f + 0.94f * fParam2 * fParam2; gai = (float)pow(10.0f, 2.f * fParam3 - 1.f); }
void processReplacing(float** inputs,float** outputs,VstInt32 sampleFrames) { float* in1 = inputs[0]; float* in2 = inputs[1]; float* out1 = outputs[0]; float* out2 = outputs[1]; float a, b; float f1 = fbuf1, f2 = fbuf2, tmp, fi = fil, fo = (1.f - fil); float at = att, re = rel, en = env, th = thr, g, gg = gai; --in1; --in2; --out1; --out2; while (--sampleFrames >= 0) { a = *++in1; b = *++in2; tmp = 0.5f * (a + b); f1 = fo * f1 + fi * tmp; tmp -= f1; f2 = fo * f2 + fi * tmp; tmp = gg * (tmp - f2); en = (tmp > en) ? en + at * (tmp - en) : en * re; if (en > th) g = f1 + f2 + tmp * (th / en); else g = f1 + f2 + tmp; *++out1 = g; *++out2 = g; } if (fabs(f1) < 1.0e-10) { fbuf1 = 0.f; fbuf2 = 0.f; } else { fbuf1 = f1; fbuf2 = f2; } if (fabs(en) < 1.0e-10) env = 0.f; else env = en; }
};
// 710097ba1578c5eef6fcf48cde4b26d25d31057e
struct RoundPan {
float fParam1=.5f,fParam2=.8f,phi=0,dphi=0,rate;
float getSampleRate() const {return rate;}
explicit RoundPan(float sr):rate(sr){dphi=(float)(5.0/getSampleRate());}
void setParameter(VstInt32 index,float value) { switch (index) { case 0: fParam1 = value; phi = (float)(6.2831853 * (fParam1 - 0.5)); break; case 1: fParam2 = value; break; } if (fParam2 > 0.55) { dphi = (float)(20.0 * (fParam2 - 0.55) / getSampleRate()); } else { if (fParam2 < 0.45) { dphi = (float)(-20.0 * (0.45 - fParam2) / getSampleRate()); } else { dphi = 0.0; } } }
void processReplacing(float** inputs,float** outputs,VstInt32 sampleFrames) { float* in1 = inputs[0]; float* in2 = inputs[1]; float* out1 = outputs[0]; float* out2 = outputs[1]; float a, c, d, x = 0.5, y = (float)0.7854; float ph, dph, fourpi = (float)12.566371; ph = phi; dph = dphi; --in1; --in2; --out1; --out2; while (--sampleFrames >= 0) { a = x * (*++in1 + *++in2); c = (float)(a * -sin((x * ph) - y)); d = (float)(a * sin((x * ph) + y)); ph = ph + dph; *++out1 = c; *++out2 = d; } if (ph < 0.0) ph = ph + fourpi; else if (ph > fourpi) ph = ph - fourpi; phi = ph; }
};
// 536f3ee435bf73cedf37545704586cdcced2a832
struct Bandisto {
float fParam1=1.f,fParam2=.40f,fParam3=.50f,fParam4=.50f,fParam5=.50f,fParam6=.50f,fParam7=.50f,fParam8=.50f,fParam9=.50f,fParam10=.4f;
float driv1=0,trim1=0,driv2=0,trim2=0,driv3=0,trim3=0,fi1=0,fb1=0,fo1=0,fi2=0,fb2=0,fo2=0,fb3=0,slev=0;int valve=0;
explicit Bandisto(float){setParameter(0,1.f);}
void setParameter(VstInt32 index,float value) { switch(index) { case 0: fParam1 = value; break; case 1: fParam2 = value; break; case 2: fParam3 = value; break; case 3: fParam4 = value; break; case 4: fParam5 = value; break; case 5: fParam6 = value; break; case 6: fParam7 = value; break; case 7: fParam8 = value; break; case 8: fParam9 = value; break; case 9: fParam10 = value; break; } driv1 = (float)pow(10.0,(6.0 * fParam4 * fParam4) - 1.0); driv2 = (float)pow(10.0,(6.0 * fParam5 *fParam5) - 1.0); driv3 = (float)pow(10.0,(6.0 * fParam6 *fParam6) - 1.0); valve = int(1.99 * fParam10); if(valve) { trim1 = (float)(0.5); trim2 = (float)(0.5); trim3 = (float)(0.5); } else { trim1 = 0.3f*(float)pow(10.0,(4.0 * pow(fParam4,3.f))); trim2 = 0.3f*(float)pow(10.0,(4.0 * pow(fParam5,3.f))); trim3 = 0.3f*(float)pow(10.0,(4.0 * pow(fParam6,3.f))); } trim1 = (float)(trim1 * pow(10.0, 2.0 * fParam7 - 1.0)); trim2 = (float)(trim2 * pow(10.0, 2.0 * fParam8 - 1.0)); trim3 = (float)(trim3 * pow(10.0, 2.0 * fParam9 - 1.0)); switch(int(fParam1*5.0)) { case 0: trim2=0.0; trim3=0.0; slev=0.0; break; case 1: trim1=0.0; trim3=0.0; slev=0.0; break; case 2: trim1=0.0; trim2=0.0; slev=0.0; break; default: slev=0.5; break; } fi1 = (float)pow(10.0,fParam2 - 1.70); fo1=(float)(1.0 - fi1); fi2 = (float)pow(10.0,fParam3 - 1.05); fo2=(float)(1.0 - fi2); }
void processReplacing(float** inputs,float** outputs,VstInt32 sampleFrames) { float *in1 = inputs[0]; float *in2 = inputs[1]; float *out1 = outputs[0]; float *out2 = outputs[1]; float a, b, c, d, g, l=fb3, m, h, s, sl=slev; float f1i=fi1, f1o=fo1, f2i=fi2, f2o=fo2, b1=fb1, b2=fb2; float g1, d1=driv1, t1=trim1; float g2, d2=driv2, t2=trim2; float g3, d3=driv3, t3=trim3; int v=valve; --in1; --in2; --out1; --out2; while(--sampleFrames >= 0) { a = *++in1; b = *++in2; s = (a - b) * sl; a += (float)(b + 0.00002); b2 = (f2i * a) + (f2o * b2); b1 = (f1i * b2) + (f1o * b1); l = (f1i * b1) + (f1o * l); m=b2-l; h=a-b2; g = (l>0)? l : -l; g = (float)(1.0 / (1.0 + d1 * g) ); g1=g; g = (m>0)? m : -m; g = (float)(1.0 / (1.0 + d2 * g) ); g2=g; g = (h>0)? h : -h; g = (float)(1.0 / (1.0 + d3 * g) ); g3=g; if(v) { if(l>0)g1=1.0; if(m>0)g2=1.0; if(h>0)g3=1.0; } a = (l*g1*t1) + (m*g2*t2) + (h*g3*t3); c = a + s; d = a - s; *++out1 = c; *++out2 = d; } fb1=b1; fb2=b2, fb3=l; }
};
// 01e9b6d467ee914c66f459e75a25aa1055c02aa2
struct Loudness {
struct Program{float param[3]{.70f,.50f,.35f};};
Program programs[1];int curProgram=0;float rate,Z0=0,Z1=0,Z2=0,Z3=0,A0=0,A1=0,A2=0,gain=0,igain=0,ogain=0;int mode=0;
float getSampleRate() const{return rate;}
explicit Loudness(float sr):rate(sr){resume();}
inline static constexpr float loudness[14][3] = { {402.f, 0.0025f, 0.00f}, {334.f, 0.0121f, 0.00f}, {256.f, 0.0353f, 0.00f}, {192.f, 0.0900f, 0.00f}, {150.f, 0.2116f, 0.00f}, {150.f, 0.5185f, 0.00f}, { 1.0f, 0.0f, 0.00f}, {33.7f, 5.5f, 1.00f}, {92.0f, 8.7f, 0.62f}, {63.7f, 18.4f, 0.44f}, {42.9f, 48.2f, 0.30f}, {37.6f, 116.2f, 0.18f}, {22.9f, 428.7f, 0.09f}, { 0.0f, 0.0f, 0.00f} };
void resume() { float* param = programs[curProgram].param; float f, tmp; VstInt32 i; tmp = param[0] + param[0] - 1.0f; igain = 60.0f * tmp * tmp; if (tmp < 0.0f) igain *= -1.0f; tmp = param[1] + param[1] - 1.0f; ogain = 60.0f * tmp * tmp; if (tmp < 0.0f) ogain *= -1.0f; f = 0.1f * igain + 6.0f; i = (VstInt32)f; f -= (float)i; tmp = loudness[i][0]; A0 = tmp + f * (loudness[i + 1][0] - tmp); tmp = loudness[i][1]; A1 = tmp + f * (loudness[i + 1][1] - tmp); tmp = loudness[i][2]; A2 = tmp + f * (loudness[i + 1][2] - tmp); A0 = 1.0f - (float)exp(-6.283153f * A0 / getSampleRate()); if (igain > 0) { mode = 1; } else { mode = 0; } tmp = ogain; if (param[2] > 0.5f) { tmp -= igain; if (tmp > 0.0f) tmp = 0.0f; } gain = (float)pow(10.0f, 0.05f * tmp); }
void setParameter(VstInt32 index,float value) { programs[curProgram].param[index] = value; resume(); }
void processReplacing(float** inputs,float** outputs,VstInt32 sampleFrames) { float* in1 = inputs[0]; float* in2 = inputs[1]; float* out1 = outputs[0]; float* out2 = outputs[1]; float a, b, c, d; float z0 = Z0, z1 = Z1, z2 = Z2, z3 = Z3; float a0 = A0, a1 = A1, a2 = A2, g = gain; --in1; --in2; --out1; --out2; if (mode == 0) { while (--sampleFrames >= 0) { a = *++in1; b = *++in2; z0 += a0 * (a - z0 + 0.3f * z1); a -= z0; z1 += a0 * (a - z1); a -= z1; a -= z0 * a1; z2 += a0 * (b - z2 + 0.3f * z1); b -= z2; z3 += a0 * (b - z3); b -= z3; b -= z2 * a1; c = a * g; d = b * g; *++out1 = c; *++out2 = d; } } else { while (--sampleFrames >= 0) { a = *++in1; b = *++in2; z0 += a0 * (a - z0); z1 += a0 * (z0 - z1); a += a1 * (z1 - a2 * z0); z2 += a0 * (b - z2); z3 += a0 * (z2 - z3); b += a1 * (z3 - a2 * z2); c = g * a; d = g * b; *++out1 = c; *++out2 = d; } } if (fabs(z1) < 1.0e-10 || fabs(z1) > 100.0f) { Z0 = Z1 = 0.0f; } else { Z0 = z0; Z1 = z1; } if (fabs(z3) < 1.0e-10 || fabs(z3) > 100.0f) { Z2 = Z3 = 0.0f; } else { Z2 = z2; Z3 = z3; } }
};
}
