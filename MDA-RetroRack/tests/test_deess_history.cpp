#include "../src/RackDeEssDSP.hpp"
#include <array>
#include <vector>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
static void check(bool ok){if(!ok)std::abort();}
constexpr int frames=4096;
template<class D> std::vector<float> render(float rate,int block,float freq,float gain,float level,int edge){
 D d(rate); d.setParameter(1,freq);d.setParameter(2,gain);
 std::vector<float> l(frames),r(frames),a(frames),b(frames);
 l[edge-2]=level;l[edge-1]=-(1.f-d.fil)*level;
 for(int at=0;at<frames;at+=block){const float* in[]{l.data()+at,r.data()+at};float* out[]{a.data()+at,b.data()+at};d.processReplacing(in,out,std::min(block,frames-at));}
 for(int i=0;i<frames;++i)check(std::isfinite(a[i])&&a[i]==b[i]);
 return a;
}
int main(){unsigned cases=0,oldFail=0,fixFail=0;double worst=0,ratio=1;
 for(float rate:{44100.f,48000.f,88200.f,96000.f})for(float freq:{0.f,.5f,.75f,1.f})for(float gain:{.25f,.75f})for(int block:{2,64,128,512}){
 auto ref=render<extra_dsp::DeEss>(rate,frames,freq,gain,.5f,block),old=render<extra_dsp::DeEss>(rate,block,freq,gain,.5f,block),fixed=render<rack_deess_dsp::DeEss>(rate,block,freq,gain,.5f,block);
 double e=0,oldE=0,energy=0,oldEnergy=0;
 for(int i=block;i<frames;++i){e=std::max(e,std::abs(double(ref[i])-fixed[i]));oldE=std::max(oldE,std::abs(double(ref[i])-old[i]));energy+=double(ref[i])*ref[i];oldEnergy+=double(old[i])*old[i];}
 check(energy>0);++cases;oldFail+=oldE!=0;fixFail+=e!=0;worst=std::max(worst,oldE);ratio=std::min(ratio,oldEnergy/energy);
 }
 std::printf("DEESS cases=%u oldFail=%u fixFail=%u maxOldError=%.9g minEnergyRatio=%.9g\n",cases,oldFail,fixFail,worst,ratio);return fixFail||!oldFail;
}
