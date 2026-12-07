// Copyright (c) 2008 Paul Kellett; MIT, see LICENSE-mda.txt.
#pragma once
#include <math.h>
#include <cstring>
#include <cstdint>
namespace tone_dsp {
using VstInt32=int;
struct TestTone {
uint32_t randomState=1;
int rand(){randomState=randomState*214013u+2531011u;return int((randomState>>16)&32767u);}
float fParam0=.47f,fParam1=.71f,fParam2=.50f,fParam3=.57f,fParam4=.50f,fParam5=0,fParam6=.30f,fParam7=1.f;
float rate,thru=0,left=0,right=0,len=0,zz0=0,zz1=0,zz2=0,zz3=0,zz4=0,zz5=0,phi=0,dphi=0,sw=0,swd=0,swx=0,fscale=0,cal=0,calx=0;
// Absolute sample clock prevents float accumulation from stalling narrow sweeps.
VstInt32 sweepLength=0,sweepRemaining=0;
double sweepStart=0,sweepStep=0;
VstInt32 swt=0;int mode=0;uint32_t updateTx=0,updateRx=0;
char disp1[16]{},disp2[16]{};
// Display strings are outside this source-routine audio comparison.
void midi2string(float,char*){} void int2strng(VstInt32,char*){} void iso2string(float,char*){} void float2strng(float,char*){}
float getSampleRate() const{return rate;}
explicit TestTone(float sr):rate(sr){setParameter(6,0.f);}
void setParameter(VstInt32 index,float value) { switch (index) { case 0: fParam0 = value; break; case 1: fParam1 = value; break; case 2: fParam2 = value; break; case 3: fParam3 = value; break; case 4: fParam4 = value; break; case 6: fParam5 = value; break; case 5: fParam6 = value; break; case 7: fParam7 = value; break; } mode = int(8.9 * fParam0); float f, df = 0.0f; if (fParam4 > 0.6) df = 1.25f * fParam4 - 0.75f; if (fParam4 < 0.4) df = 1.25f * fParam4 - 0.50f; switch (mode) { case 0: f = (float)floor(128.f * fParam3); midi2string(f, disp1); int2strng((VstInt32)(100.f * df), disp2); break; case 1: case 2: case 3: case 4: strcpy(disp1, "--"); strcpy(disp2, "--"); break; case 5: f = 13.f + (float)floor(30.f * fParam3); iso2string(f, disp1); f = (float)pow(10.0f, 0.1f * (f + df)); float2strng(f, disp2); break; case 6: case 7: sw = 13.f + (float)floor(30.f * fParam3); swx = 13.f + (float)floor(30.f * fParam4); iso2string(sw, disp1); iso2string(swx, disp2); break; case 8: sw = 200.f * (float)floor(100.f * fParam3); swx = 200.f * (float)floor(100.f * fParam4); int2strng((VstInt32)sw, disp1); int2strng((VstInt32)swx, disp2); break; } updateTx++; }
void update() { updateRx = updateTx; float f, df, twopi = 6.2831853f; mode = int(8.9 * fParam0); left = 0.05f * (float)int(60.f * fParam1); left = (float)pow(10.0f, left - 3.f); if (mode == 2) left *= 0.0000610f; if (mode == 3) left *= 0.0000243f; if (fParam2 < 0.3f) right = 0.f; else right = left; if (fParam2 > 0.6f) left = 0.f; len = 1.f + 0.5f * (float)int(62 * fParam6); swt = (VstInt32)(len * getSampleRate()); if (fParam7 > 0.8) { if (fParam7 > 0.96) cal = 0.f; else if (fParam7 > 0.92) cal = -0.01000001f; else if (fParam7 > 0.88) cal = -0.02000001f; else if (fParam7 > 0.84) cal = -0.1f; else cal = -0.2f; calx = (float)pow(10.0f, 0.05f * cal); left *= calx; right *= calx; calx = 0.f; } else { cal = (float)int(25.f * fParam7 - 21.1f); calx = cal; } df = 0.f; if (fParam4 > 0.6) df = 1.25f * fParam4 - 0.75f; if (fParam4 < 0.4) df = 1.25f * fParam4 - 0.50f; switch (mode) { case 0: f = (float)floor(128.f * fParam3); midi2string(f, disp1); int2strng((VstInt32)(100.f * df), disp2); dphi = 51.37006f * (float)pow(1.0594631f, f + df) / getSampleRate(); break; case 1: case 2: case 3: case 4: strcpy(disp1, "--"); strcpy(disp2, "--"); break; case 5: f = 13.f + (float)floor(30.f * fParam3); iso2string(f, disp1); f = (float)pow(10.0f, 0.1f * (f + df)); float2strng(f, disp2); dphi = twopi * f / getSampleRate(); break; case 6: case 7: sw = 13.f + (float)floor(30.f * fParam3); swx = 13.f + (float)floor(30.f * fParam4); iso2string(sw, disp1); iso2string(swx, disp2); if (sw > swx) { swd = swx; swx = sw; sw = swd; } if (mode == 7) swx += 1.f; swd = (swx - sw) / (len * getSampleRate()); swt = 2 * (VstInt32)getSampleRate(); break; case 8: sw = 200.f * (float)floor(100.f * fParam3); swx = 200.f * (float)floor(100.f * fParam4); int2strng((VstInt32)sw, disp1); int2strng((VstInt32)swx, disp2); if (sw > swx) { swd = swx; swx = sw; sw = swd; } sw = twopi * sw / getSampleRate(); swx = twopi * swx / getSampleRate(); swd = (swx - sw) / (len * getSampleRate()); swt = 2 * (VstInt32)getSampleRate(); break; }
    if(mode>=6&&mode<=8){
        sweepLength=sweepRemaining=(VstInt32)(len*getSampleRate());
        sweepStart=sw; sweepStep=(double(swx)-sweepStart)/sweepLength;
    }else sweepLength=sweepRemaining=0;
    thru = (float)pow(10.0f, (0.05f * (float)int(40.f * fParam5)) - 2.f); if (fParam5 == 0.0f) thru = 0.0f; fscale = twopi / getSampleRate(); }
void processReplacing(const float* const* inputs,float* const* outputs,VstInt32 sampleFrames) { if (updateRx != updateTx) update(); const float* in1 = inputs[0]; const float* in2 = inputs[1]; float* out1 = outputs[0]; float* out2 = outputs[1]; float a, b, x = 0.0f, twopi = 6.2831853f; float z0 = zz0, z1 = zz1, z2 = zz2, z3 = zz3, z4 = zz4, z5 = zz5; float ph = phi, dph = dphi, l = left, r = right, t = thru; float s = sw, fsc = fscale; VstInt32 st = swt; int m = mode; while (--sampleFrames >= 0) { a = *in1++; b = *in2++; switch (m) { case 1: if (st > 0) { st--; x = 0.f; } else { x = 1.f; st = (VstInt32)(len * getSampleRate()); } break; case 2: case 3: x = (float)((rand() & 0x7FFF) - 16384); if (m == 3) { z0 = 0.997f * z0 + 0.029591f * x; z1 = 0.985f * z1 + 0.032534f * x; z2 = 0.950f * z2 + 0.048056f * x; z3 = 0.850f * z3 + 0.090579f * x; z4 = 0.620f * z4 + 0.108990f * x; z5 = 0.250f * z5 + 0.255784f * x; x = z0 + z1 + z2 + z3 + z4 + z5; } break; case 4: x = 0.f; break; case 0: case 5: case 9: ph = (float)fmod(ph + dph, twopi); x = (float)sin(ph); break; case 6: case 7: if (st > 0) { st--; ph = 0.f; x = 0.f; } else { s = (--sweepRemaining == 0) ? swx : float(sweepStart+sweepStep*(sweepLength-sweepRemaining)); if (m == 7) dph = fsc * (float)pow(10.0f, 0.1f * (float)int(s)); else dph = fsc * (float)pow(10.0f, 0.1f * s); x = (float)sin(ph); ph = (float)fmod(ph + dph, twopi); } break; case 8: if (st > 0) { st--; ph = 0.f; x = 0.f; } else { s = (--sweepRemaining == 0) ? swx : float(sweepStart+sweepStep*(sweepLength-sweepRemaining)); x = (float)sin(ph); ph = (float)fmod(ph + s, twopi); } break; } *out1++ = t * a + l * x; *out2++ = t * b + r * x;
        // Restart on the exact sample boundary, not the next host block.
        // Same original update/setter law and two-second pause.
        if (m >= 6 && m <= 8 && sweepRemaining == 0) {
            setParameter(0, fParam0); update();
            s=sw; st=swt; l=left; r=right; dph=dphi; fsc=fscale; t=thru; x=0.f;
        }
    } zz0 = z0; zz1 = z1; zz2 = z2; zz3 = z3, zz4 = z4; zz5 = z5; phi = ph; sw = s; swt = st; }
};
}
