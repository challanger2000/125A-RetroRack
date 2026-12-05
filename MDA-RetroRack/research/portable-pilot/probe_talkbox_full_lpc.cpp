// Copyright (c) 2008 Paul Kellett; MIT, see LICENSE-mda.txt.
// Scoped TalkBox LPC frame diagnostic; no product integration.
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <chrono>
using VstInt32=int;
struct Original {
static constexpr int ORD_MAX=50;
void lpc(float* buf,float* car,VstInt32 n,VstInt32 o) { float z[ORD_MAX]{}, r[ORD_MAX]{}, k[ORD_MAX]{}, G, x; VstInt32 i, j, nn = n; for (j = 0; j <= o; j++, nn--) { z[j] = r[j] = 0.0f; for (i = 0; i < nn; i++) r[j] += buf[i] * buf[i + j]; } r[0] *= 1.001f; float min = 0.00001f; if (r[0] < min) { for (i = 0; i < n; i++) buf[i] = 0.0f; return; } lpc_durbin(r, o, k, &G); for (i = 0; i <= o; i++) { if (k[i] > 0.995f) k[i] = 0.995f; else if (k[i] < -0.995f) k[i] = -.995f; } for (i = 0; i < n; i++) { x = G * car[i]; for (j = o; j > 0; j--) { x -= k[j] * z[j - 1]; z[j] = z[j - 1] + k[j] * x; } buf[i] = z[0] = x; } }
void lpc_durbin(float* r,int p,float* k,float* g) { int i, j; float a[ORD_MAX], at[ORD_MAX], e = r[0]; for (i = 0; i <= p; i++) a[i] = at[i] = 0.0f; for (i = 1; i <= p; i++) { k[i] = -r[i]; for (j = 1; j < i; j++) { at[j] = a[j]; k[i] -= a[j] * r[i - j]; } if (fabs(e) < 1.0e-20f) { e = 0.0f; break; } k[i] /= e; a[i] = k[i]; for (j = 1; j < i; j++) a[j] = at[j] + k[i] * at[i - j]; e *= 1.0f - k[i] * k[i]; } if (e < 1.0e-20f) e = 0.0f; *g = (float)sqrt(e); }
};
struct Candidate:Original {
void lpc(float* buf,float* car,VstInt32 n,VstInt32 o) { float z[ORD_MAX]{}, r[ORD_MAX]{}, k[ORD_MAX]{}, G, x; VstInt32 i, j; const int common=n-o; for(i=0;i<common;++i){const float v=buf[i];for(j=0;j<=o;++j)r[j]+=v*buf[i+j];}for(i=common;i<n;++i){const float v=buf[i];for(j=0;j<n-i;++j)r[j]+=v*buf[i+j];} r[0] *= 1.001f; float min = 0.00001f; if (r[0] < min) { for (i = 0; i < n; i++) buf[i] = 0.0f; return; } lpc_durbin(r, o, k, &G); for (i = 0; i <= o; i++) { if (k[i] > 0.995f) k[i] = 0.995f; else if (k[i] < -0.995f) k[i] = -.995f; } for (i = 0; i < n; i++) { x = G * car[i]; for (j = o; j > 0; j--) { x -= k[j] * z[j - 1]; z[j] = z[j - 1] + k[j] * x; } buf[i] = z[0] = x; } }
};
using B=std::array<float,1600>;
int main(){Original ref;Candidate test; std::mt19937 rng(1739);std::uniform_real_distribution<float>d(-1,1);size_t frames=0,samples=0,nonzero=0;B b{},car{};
for(int n:{130,720,783,1567,1600})for(int o=0;o<50;++o)for(int scene=0;scene<24;++scene){for(int i=0;i<1600;++i){const float t=float(i);car[i]=.1f*d(rng);switch(scene%8){case 0:b[i]=0;break;case 1:b[i]=i==n/2?.7f:0.f;break;case 2:b[i]=.1f*std::sin(t*.031f);break;case 3:b[i]=.1f;break;case 4:b[i]=.1f*d(rng);break;case 5:b[i]=1.e-6f*d(rng);break;case 6:b[i]=.2f*std::sin(t*.09f)+.1f*std::sin(t*.023f);break;default:b[i]=.5f*d(rng)*std::sin(t*.005f);break;}b[i]*=float(scene/8+1);}
auto a=b,c=b;ref.lpc(a.data(),car.data(),n,o);test.lpc(c.data(),car.data(),n,o);if(std::memcmp(a.data(),c.data(),sizeof(B))){std::fprintf(stderr,"mismatch n=%d o=%d scene=%d\n",n,o,scene);return 1;}for(int i=0;i<n;++i){if(!std::isfinite(a[i]))return 2;nonzero+=a[i]!=0;}++frames;samples+=n;}
std::printf("%zu exact LPC frames, %zu active output samples, %zu nonzero\n",frames,samples,nonzero);
using Clock=std::chrono::steady_clock;volatile float sink=0;for(int order:{9,28,47}){std::array<double,1000> a{},c{};for(int k=0;k<1000;++k){for(int i=0;i<1567;++i){b[i]=.1f*d(rng);car[i]=.1f*d(rng);}auto x=b,y=b;auto measure=[&](auto& dsp,auto& buf,double& time){auto s=Clock::now();dsp.lpc(buf.data(),car.data(),1567,order);auto e=Clock::now();sink=buf[k%1567];time=std::chrono::duration<double,std::micro>(e-s).count();};if(k%2){measure(ref,x,a[k]);measure(test,y,c[k]);}else{measure(test,y,c[k]);measure(ref,x,a[k]);}if(std::memcmp(x.data(),y.data(),sizeof(B)))return 3;}std::sort(a.begin(),a.end());std::sort(c.begin(),c.end());std::printf("order=%d p99 old/new %.3f/%.3f us, max %.3f/%.3f us\n",order,a[989],c[989],a.back(),c.back());}return sink==123456.f;}
