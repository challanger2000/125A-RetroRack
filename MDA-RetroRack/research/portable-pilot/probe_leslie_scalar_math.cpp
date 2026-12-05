// Diagnostic only. Pinned original Leslie process and checked adapter are
// compiled a second time with identical out-of-line scalar math call sites.
// The unmodified original remains an independent numerical oracle.
#include "../../src/RackCheckedBuffers.hpp"
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <bit>
#include <algorithm>
#include <cstdint>
#if defined(_MSC_VER)
#define NEVER_INLINE __declspec(noinline)
#else
#define NEVER_INLINE __attribute__((noinline))
#endif
NEVER_INLINE float scalarCos(float x){return std::cos(x);}
NEVER_INLINE float scalarSin(float x){return std::sin(x);}
using VstInt32=int;
struct FixedOriginal:batch7_dsp::Leslie {
using batch7_dsp::Leslie::Leslie;
void processReplacing(const float* const* inputs,float* const* outputs,VstInt32 sampleFrames) { const float* in1 = inputs[0]; const float* in2 = inputs[1]; float* out1 = outputs[0]; float* out2 = outputs[1]; float a, c, d, g = gain, h, l; float fo = filo, fb1 = fbuf1, fb2 = fbuf2; float hl = hlev, hs = hspd, ht, hm = hmom, hp = hphi, hw = hwid, hd = hdep; float ll = llev, ls = lspd, lt, lm = lmom, lp = lphi, lw = lwid; float hint, k0 = 0.03125f, k1 = 32.f; VstInt32 hdd, hdd2, k = 0, hps = hpos; ht = hset * (1.f - hm); lt = lset * (1.f - lm); chp = (float)scalarCos(hp); chp *= chp * chp; clp = (float)scalarCos(lp); shp = (float)scalarSin(hp); slp = (float)scalarSin(lp); while (--sampleFrames >= 0) { a = *in1++ + *in2++; if (k) k--; else { ls = (lm * ls) + lt; hs = (hm * hs) + ht; lp += k1 * ls; hp += k1 * hs; dchp = (float)scalarCos(hp + k1 * hs); dchp = k0 * (dchp * dchp * dchp - chp); dclp = k0 * ((float)scalarCos(lp + k1 * ls) - clp); dshp = k0 * ((float)scalarSin(hp + k1 * hs) - shp); dslp = k0 * ((float)scalarSin(lp + k1 * ls) - slp); k = (VstInt32)k1; } fb1 = fo * (fb1 - a) + a; fb2 = fo * (fb2 - fb1) + fb1; h = (g - hl * chp) * (a - fb2); l = (g - ll * clp) * fb2; if (hps > 0) hps--; else hps = 200; hint = hps + hd * (1.0f + chp); hdd = (int)hint; hint = hint - hdd; hdd2 = hdd + 1; if (hdd > 199) { if (hdd > 200) hdd -= 201; hdd2 -= 201; } *(hbuf + hps) = h; a = *(hbuf + hdd); h += a + hint * (*(hbuf + hdd2) - a); c = l + h; d = l + h; h *= hw * shp; l *= lw * slp; d += l - h; c += h - l; *out1++ = c; *out2++ = d; chp += dchp; clp += dclp; shp += dshp; slp += dslp; } lspd = ls; hspd = hs; hpos = hps; lphi = (float)fmod(lp + (k1 - k) * ls, twopi); hphi = (float)fmod(hp + (k1 - k) * hs, twopi); if (fabs(fb1) > 1.0e-10) fbuf1 = fb1; else fbuf1 = 0.0f; if (fabs(fb2) > 1.0e-10) fbuf2 = fb2; else fbuf2 = 0.0f; }
};
struct FixedChecked:rack_checked_buffer_dsp::Leslie {
using rack_checked_buffer_dsp::Leslie::Leslie;
void processReplacing(const float* const* inputs,float* const* outputs,VstInt32 sampleFrames) { if(!finite() || sampleFrames<0 || sampleFrames>8192) { fault=true; return; } const float* in1 = inputs[0]; const float* in2 = inputs[1]; float* out1 = outputs[0]; float* out2 = outputs[1]; float a, c, d, g = gain, h, l; float fo = filo, fb1 = fbuf1, fb2 = fbuf2; float hl = hlev, hs = hspd, ht, hm = hmom, hp = hphi, hw = hwid, hd = hdep; float ll = llev, ls = lspd, lt, lm = lmom, lp = lphi, lw = lwid; float hint, k0 = 0.03125f, k1 = 32.f; VstInt32 hdd, hdd2, k = 0, hps = hpos; ht = hset * (1.f - hm); lt = lset * (1.f - lm); chp = (float)scalarCos(hp); chp *= chp * chp; clp = (float)scalarCos(lp); shp = (float)scalarSin(hp); slp = (float)scalarSin(lp); while (--sampleFrames >= 0) { a = *in1++ + *in2++; if (k) k--; else { ls = (lm * ls) + lt; hs = (hm * hs) + ht; lp += k1 * ls; hp += k1 * hs; dchp = (float)scalarCos(hp + k1 * hs); dchp = k0 * (dchp * dchp * dchp - chp); dclp = k0 * ((float)scalarCos(lp + k1 * ls) - clp); dshp = k0 * ((float)scalarSin(hp + k1 * hs) - shp); dslp = k0 * ((float)scalarSin(lp + k1 * ls) - slp); k = (VstInt32)k1; } fb1 = fo * (fb1 - a) + a; fb2 = fo * (fb2 - fb1) + fb1; h = (g - hl * chp) * (a - fb2); l = (g - ll * clp) * fb2; if (hps > 0) hps--; else hps = 200; hint = hps + hd * (1.0f + chp); if(!std::isfinite(hint)||hint<0.f||hint>=457.f){fault=true;return;} hdd = (int)hint; hint = hint - hdd; hdd2 = hdd + 1; if (hdd > 199) { if (hdd > 200) hdd -= 201; hdd2 -= 201; } if(hdd<0||hdd>=256||hdd2<0||hdd2>=256){fault=true;return;} if(!store(hbuf[hps],h))return; a = *(hbuf + hdd); h += a + hint * (*(hbuf + hdd2) - a); c = l + h; d = l + h; h *= hw * shp; l *= lw * slp; d += l - h; c += h - l; *out1++ = c; *out2++ = d; chp += dchp; clp += dclp; shp += dshp; slp += dslp; } lspd = ls; hspd = hs; hpos = hps; lphi = (float)fmod(lp + (k1 - k) * ls, twopi); hphi = (float)fmod(hp + (k1 - k) * hs, twopi); if (fabs(fb1) > 1.0e-10) fbuf1 = fb1; else fbuf1 = 0.0f; if (fabs(fb2) > 1.0e-10) fbuf2 = fb2; else fbuf2 = 0.0f; }
};
static bool exact(float x,float y){return std::bit_cast<std::uint32_t>(x)==std::bit_cast<std::uint32_t>(y);}
template<class D> void run(D& d,const float* l,const float* r,float* a,float* b,int n){const float* in[]{l,r};float* out[]{a,b};d.processReplacing(in,out,n);}
int main(){
size_t blocks=0,words=0,different=0,rawDifferent=0;double worst=0,rawWorst=0,energy=0,err=0,rawErr=0;bool fixedFailed=false;
for(float rate:{44100.f,48000.f,96000.f})for(int n:{1,63,128,512})for(int scene=0;scene<3;++scene){
batch7_dsp::Leslie orig(rate);rack_checked_buffer_dsp::Leslie raw(rate);FixedOriginal ref(rate);FixedChecked cand(rate);
for(auto* d:{static_cast<batch7_dsp::Leslie*>(&orig),static_cast<batch7_dsp::Leslie*>(&raw),static_cast<batch7_dsp::Leslie*>(&ref),static_cast<batch7_dsp::Leslie*>(&cand)})d->setParameter(0,scene==0?0.f:scene==1?.33f:.66f);
std::array<float,512> l{},r{},a{},b{},x{},y{},u{},v{},p{},q{};
for(int block=0;block<400;++block){
float value=.7f+.02f*std::sin(float(block)*.07f);
orig.setParameter(5,value);raw.setParameter(5,value);ref.setParameter(5,value);cand.setParameter(5,value);
for(int i=0;i<n;++i){float j=float(block*n+i);l[i]=block%53<40?.1f*std::sin(j*.0123f):0.f;r[i]=block%53<40?.08f*std::cos(j*.0432f):0.f;}
run(orig,l.data(),r.data(),a.data(),b.data(),n);run(raw,l.data(),r.data(),u.data(),v.data(),n);run(ref,l.data(),r.data(),x.data(),y.data(),n);run(cand,l.data(),r.data(),p.data(),q.data(),n);
if(!raw.finite()||!cand.finite())return 2;
for(int i=0;i<n;++i)for(int ch=0;ch<2;++ch){
float o=ch?b[i]:a[i],rr=ch?v[i]:u[i],f=ch?y[i]:x[i],cc=ch?q[i]:p[i];
if(!std::isfinite(o)||!std::isfinite(rr)||!std::isfinite(f)||!std::isfinite(cc))return 3;
fixedFailed|=!exact(f,cc);different+=!exact(o,f);rawDifferent+=!exact(o,rr);++words;
double e=double(o)-f,e2=double(o)-rr;worst=std::max(worst,std::abs(e));rawWorst=std::max(rawWorst,std::abs(e2));energy+=double(o)*o;err+=e*e;rawErr+=e2*e2;
}
++blocks;
}
for(int i=0;i<256;++i)fixedFailed|=!exact(ref.hbuf[i],cand.hbuf[i]);
}
std::printf("LESLIE_MATH_DIAGNOSTIC blocks=%zu words=%zu fixed_exact=%d original_fixed_diff=%zu max=%g relative_rms=%g original_raw_diff=%zu raw_max=%g raw_relative_rms=%g\n",blocks,words,int(!fixedFailed),different,worst,std::sqrt(err/energy),rawDifferent,rawWorst,std::sqrt(rawErr/energy));return fixedFailed?1:0;
}
