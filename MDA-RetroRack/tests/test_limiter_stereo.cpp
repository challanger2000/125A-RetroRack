#include "../research/portable-pilot/Pilot.hpp"
#include <array>
#include <vector>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <algorithm>
using K=mda_pilot::Kernel;
using Pcm=std::array<std::vector<float>,2>;
static void check(bool b){if(!b)std::abort();}
static Pcm render(float sr,float mode,float threshold,float attack,float amp,int block,bool opposing,bool historical){
 constexpr int n=8192;K d(mda_pilot::Fx::Limiter);check(d.prepare(sr));check(d.set(0,threshold)&&d.set(1,.5f)&&d.set(2,.5f)&&d.set(3,attack)&&d.set(4,mode));
 Pcm in{std::vector<float>(n),std::vector<float>(n)},out=in;
 for(int i=0;i<n;++i){const float v=(i<4096?amp:amp*.25f)*((i/96)%2?-1.f:1.f);in[0][i]=v;in[1][i]=(opposing?-1.f:1.f)*v*.75f;}
 if(historical){ // Historical detector: same gain law as positive-polarity reference driven by the signed sum.
  for(int i=0;i<n;++i){float a=in[0][i],b=in[1][i],g=d.s[0];if(mode>.5f){float lev=float(1.0/(1.0+d.c[0]*std::fabs(a+b)));if(g>lev)g=g-d.c[2]*(g-lev);else g=g+d.c[3]*(lev-g);}else{float lev=float(.5*g*std::fabs(a+b));if(lev>d.c[0])g=g-d.c[2]*(lev-d.c[0]);else g=g+float(d.c[3]*(1.0-g));}d.s[0]=g;out[0][i]=a*d.c[1]*g;out[1][i]=b*d.c[1]*g;}
 }else for(int i=0;i<n;i+=block){const auto len=std::min(block,n-i);check(d.process(std::span(in[0]).subspan(i,len),std::span(in[1]).subspan(i,len),std::span(out[0]).subspan(i,len),std::span(out[1]).subspan(i,len)));}
 return out;
}
int main(){unsigned cases=0,oldFail=0,fixFail=0,sameFail=0;double worst=0;
 for(float sr:{44100.f,48000.f,88200.f,96000.f})for(float mode:{0.f,1.f})for(float th:{.2f,.5f,.8f})for(float attack:{0.f,.5f,1.f})for(float amp:{.5f,1.f})for(int block:{1,63,512,8192}){
 auto ref=render(sr,mode,th,attack,amp,block,false,true),same=render(sr,mode,th,attack,amp,block,false,false),old=render(sr,mode,th,attack,amp,block,true,true),fixed=render(sr,mode,th,attack,amp,block,true,false);
 bool bad=false,fail=false;for(size_t i=0;i<ref[0].size();++i){check(std::isfinite(fixed[0][i])&&std::isfinite(fixed[1][i]));bad|=old[0][i]!=ref[0][i]||old[1][i]!=-ref[1][i];fail|=fixed[0][i]!=ref[0][i]||fixed[1][i]!=-ref[1][i];worst=std::max(worst,std::abs(double(old[0][i])-ref[0][i]));}++cases;oldFail+=bad;fixFail+=fail;sameFail+=same!=ref;
 }
 std::printf("LIMITER_STEREO cases=%u historicalFail=%u fixFail=%u samePolarityFail=%u maxOldError=%.9g FS\n",cases,oldFail,fixFail,sameFail,worst);return !oldFail||fixFail||sameFail;
}
