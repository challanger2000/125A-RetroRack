#include "../src/RackCheckedBuffers.hpp"
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <random>
using B=std::array<float,1600>;
int main(){batch8_dsp::TalkBox ref(96000.f);rack_checked_buffer_dsp::TalkBox test(96000.f); std::mt19937 rng(1739);std::uniform_real_distribution<float>d(-1,1);size_t frames=0,samples=0,nonzero=0;B b{},car{};
for(int n:{130,720,783,1567,1600})for(int o=0;o<50;++o)for(int scene=0;scene<24;++scene){for(int i=0;i<1600;++i){const float t=float(i);car[i]=.1f*d(rng);switch(scene%8){case 0:b[i]=0;break;case 1:b[i]=i==n/2?.7f:0.f;break;case 2:b[i]=.1f*std::sin(t*.031f);break;case 3:b[i]=.1f;break;case 4:b[i]=.1f*d(rng);break;case 5:b[i]=1.e-6f*d(rng);break;case 6:b[i]=.2f*std::sin(t*.09f)+.1f*std::sin(t*.023f);break;default:b[i]=.5f*d(rng)*std::sin(t*.005f);break;}b[i]*=float(scene/8+1);}
auto a=b,c=b;ref.lpc(a.data(),car.data(),n,o);test.lpc(c.data(),car.data(),n,o);if(std::memcmp(a.data(),c.data(),sizeof(B))){std::fprintf(stderr,"mismatch n=%d o=%d scene=%d\n",n,o,scene);return 1;}for(int i=0;i<n;++i){if(!std::isfinite(a[i]))return 2;nonzero+=a[i]!=0;}++frames;samples+=n;}
std::printf("%zu exact LPC frames, %zu active output samples, %zu nonzero\n",frames,samples,nonzero);
return nonzero==0?4:0;}
