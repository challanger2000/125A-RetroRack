#include "../src/RackLoudnessDSP.hpp"
#include <array>
#include <vector>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
static void check(bool ok){if(!ok)std::abort();}
constexpr int frames=8192;
using Stereo=std::array<std::vector<float>,2>;
template<class D> Stereo render(float rate,int block,float cut,bool right){
 D d(rate); d.setParameter(0,cut);
 Stereo in{std::vector<float>(frames),std::vector<float>(frames)},out=in;
 for(int i=0;i<frames;++i)in[right][i]=i<4096?.25f*std::sin(float(i)*.005f):0.f;
 for(int at=0;at<frames;at+=block){const float* a[]{in[0].data()+at,in[1].data()+at};float* b[]{out[0].data()+at,out[1].data()+at};d.processReplacing(a,b,std::min(block,frames-at));}
 for(int i=0;i<frames;++i)check(std::isfinite(out[0][i])&&std::isfinite(out[1][i]));
 return out;
}
int main(){unsigned cases=0,oldFail=0,fixFail=0,boost=0;double worst=0;
 for(float rate:{44100.f,48000.f,88200.f,96000.f})for(float setting:{0.f,.25f,.45f,.55f,.75f,1.f})for(int block:{1,64,512,8192}){
 auto oldL=render<extra_dsp::Loudness>(rate,block,setting,false),oldR=render<extra_dsp::Loudness>(rate,block,setting,true);
 auto refL=render<extra_dsp::Loudness>(rate,frames,setting,false),refR=render<extra_dsp::Loudness>(rate,frames,setting,true);
 auto fixL=render<rack_loudness_dsp::Loudness>(rate,block,setting,false),fixR=render<rack_loudness_dsp::Loudness>(rate,block,setting,true);
 double leak=0;bool oldOk=true,fixOk=true;for(int i=0;i<frames;++i){leak=std::max(leak,std::abs(double(oldL[1][i])));oldOk&=oldL[1][i]==0.f&&oldR[0][i]==0.f&&oldL[0][i]==oldR[1][i];fixOk&=fixL[1][i]==0.f&&fixR[0][i]==0.f&&fixL[0][i]==fixR[1][i]&&fixL[0][i]==refL[0][i];if(setting>.5f)check(fixL[0][i]==refL[0][i]&&fixL[1][i]==refL[1][i]&&fixR[0][i]==refR[0][i]&&fixR[1][i]==refR[1][i]);}
 check(std::any_of(fixL[0].begin(),fixL[0].end(),[](float v){return std::abs(v)>.001f;}));
 ++cases;oldFail+=!oldOk;fixFail+=!fixOk;worst=std::max(worst,leak);boost+=setting>.5f;
 }
 std::printf("LOUDNESS cases=%u oldFail=%u fixFail=%u boostUnchanged=%u maxLeak=%.9g\n",cases,oldFail,fixFail,boost,worst);return fixFail||oldFail!=48;
}
