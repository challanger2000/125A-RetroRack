#include "../src/RackMultiBandDSP.hpp"
#include "MultiBandOracle.hpp"
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <vector>
using PCM=std::vector<float>;
using Stereo=std::array<PCM,2>;
static void check(bool b){if(!b)std::abort();}
constexpr int frames=8192;
template<class D> Stereo render(float rate,int n,float listen,float low,float high,bool side){
 D d(rate);d.setParameter(0,listen);d.setParameter(3,low);d.setParameter(5,high);d.setParameter(12,side?1.f:0.f);
 Stereo in{PCM(frames),PCM(frames)},out=in;
 for(int i=0;i<frames;++i){in[0][i]=.3f*std::sin(float(i)*.005f)+.15f*std::sin(float(i)*.9f);in[1][i]=.2f*std::cos(float(i)*.009f)-.15f*std::sin(float(i)*.3f);}
 for(int at=0;at<frames;at+=n){const float* a[]{in[0].data()+at,in[1].data()+at};float* b[]{out[0].data()+at,out[1].data()+at};d.processReplacing(a,b,std::min(n,frames-at));}
 for(int i=0;i<frames;++i)check(std::isfinite(out[0][i])&&std::isfinite(out[1][i]));
 return out;
}
int main(){unsigned cases=0,oldFails=0,controls=0,oracleCases=0;double worst=0;
 for(float rate:{44100.f,48000.f,88200.f,96000.f})for(bool side:{false,true})for(int block:{1,64,512,8192}){
 auto oldA=render<batch5_dsp::MultiBand>(rate,block,0.f,.54f,0.f,side),oldB=render<batch5_dsp::MultiBand>(rate,block,0.f,.54f,1.f,side);
 auto fixA=render<rack_multiband_dsp::MultiBand>(rate,block,0.f,.54f,0.f,side),fixB=render<rack_multiband_dsp::MultiBand>(rate,block,0.f,.54f,1.f,side);
 check(fixA==fixB&&fixA!=oldA&&std::any_of(fixA[0].begin(),fixA[0].end(),[](float v){return std::abs(v)>.001f;}));oldFails+=oldA!=oldB;++cases;
 for(int i=0;i<frames;++i)worst=std::max(worst,std::abs(double(oldA[0][i])-oldB[0][i]));
 for(float listen:{.2f,.4f}){check(render<batch5_dsp::MultiBand>(rate,block,listen,.54f,.6f,side)==render<rack_multiband_dsp::MultiBand>(rate,block,listen,.54f,.6f,side));++controls;}
 for(float listen:{0.f,.2f,.4f,1.f})for(float low:{.1f,.9f})for(float high:{.1f,.9f}){
  const auto wanted=render<MultiBandOracle>(rate,block,listen,low,high,side);
  check(wanted==render<rack_multiband_dsp::MultiBand>(rate,block,listen,low,high,side));++oracleCases;
 }
 // High drive has no effect on a low-only output; low drive does.
 check(fixA!=render<rack_multiband_dsp::MultiBand>(rate,block,0.f,1.f,0.f,side));
 }
 std::printf("MULTIBAND_GAIN cases=%u old_fail=%u unchanged_mid_high=%u oracle_cases=%u max_old_leak=%.9g PASS\n",cases,oldFails,controls,oracleCases,worst);return oldFails!=cases;
}
