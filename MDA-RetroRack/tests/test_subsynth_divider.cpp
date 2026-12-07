#include "../src/RackSubSynthDSP.hpp"
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>
using PCM=std::vector<float>;
using Stereo=std::array<PCM,2>;
static void check(bool b){if(!b)std::abort();}
constexpr int frames=16384;
template<class D> Stereo render(float rate,int block,float type,bool edit,bool reference){
 D d(rate);d.setParameter(0,type);d.setParameter(1,1.f);d.setParameter(2,.8f);d.setParameter(3,0.f);d.setParameter(4,0.f);
 Stereo in{PCM(frames),PCM(frames)},out=in;
 for(int i=0;i<frames;++i)in[0][i]=in[1][i]=.35f*std::sin(float(i)*.013f);
 for(int at=0;at<frames;){
  const int count=std::min({block,frames-at,127-at%127});
  if(at%127==0&&edit){
   const float wet=(at/127)%2?.5f:1.f;
   if(reference)d.wet=wet;else d.setParameter(1,wet);
  }
  const float* a[]{in[0].data()+at,in[1].data()+at};float* b[]{out[0].data()+at,out[1].data()+at};d.processReplacing(a,b,count);at+=count;
 }
 for(int i=0;i<frames;++i)check(std::isfinite(out[0][i])&&out[0][i]==out[1][i]);
 return out;
}
int main(){unsigned cases=0,oldFail=0,controls=0;double worst=0;
 for(float rate:{44100.f,48000.f,88200.f,96000.f})for(float type:{.35f,.65f})for(int block:{1,64,512,8192}){
 auto ref=render<batch3_dsp::SubSynth>(rate,block,type,true,true),old=render<batch3_dsp::SubSynth>(rate,block,type,true,false),fixed=render<rack_subsynth_dsp::SubSynth>(rate,block,type,true,false);
 check(fixed==ref&&std::any_of(ref[0].begin(),ref[0].end(),[](float v){return std::abs(v)>.001f;}));oldFail+=old!=ref;++cases;
 for(int i=0;i<frames;++i)worst=std::max(worst,std::abs(double(old[0][i])-ref[0][i]));
 check(render<batch3_dsp::SubSynth>(rate,block,type,false,false)==render<rack_subsynth_dsp::SubSynth>(rate,block,type,false,false));++controls;
 }
 // An actual type change retains the original explicit divider reset.
 rack_subsynth_dsp::SubSynth d(44100.f);d.setParameter(0,.35f);d.dvd=-1.f;d.phs=-1.f;d.setParameter(0,.65f);check(d.dvd==1.f&&d.phs==1.f);
 std::printf("SUBSYNTH_DIVIDER cases=%u old_fail=%u unchanged_static=%u max_old_error=%.9g PASS\n",cases,oldFail,controls,worst);return oldFail!=cases;
}
