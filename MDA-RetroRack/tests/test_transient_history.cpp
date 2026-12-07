#include "../research/portable-pilot/Pilot.hpp"
#include "TransientOracle.hpp"
#include <vector>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <type_traits>
using PCM=std::vector<float>;
using Stereo=std::array<PCM,2>;
static void check(bool b){if(!b)std::abort();}
constexpr int frames=8192,edge=4096;
template<class D> Stereo render(D d,int n){
 Stereo in{PCM(frames),PCM(frames)},out=in;
 for(int i=0;i<edge;++i){in[0][i]=.3f;in[1][i]=-.3f;}
 for(int i=edge;i<frames;++i)in[0][i]=in[1][i]=.1f*std::sin(float(i-edge)*.05f);
 for(int at=0;at<frames;at+=n){const auto count=std::min(n,frames-at);
  if constexpr(std::is_same_v<D,mda_pilot::Kernel>)check(d.process(std::span(in[0]).subspan(at,count),std::span(in[1]).subspan(at,count),std::span(out[0]).subspan(at,count),std::span(out[1]).subspan(at,count)));
  else{const float* a[]{in[0].data()+at,in[1].data()+at};float* b[]{out[0].data()+at,out[1].data()+at};d.processReplacing(a,b,count);}
 }
 for(int i=0;i<frames;++i)check(std::isfinite(out[0][i])&&std::isfinite(out[1][i]));
 return out;
}
int main(){unsigned cases=0,oldFail=0;double worst=0;
 for(float rate:{44100.f,48000.f,88200.f,96000.f})for(float filter:{.1f,.9f})for(float attack:{.1f,.9f})for(int block:{1,64,512,2048}){
 TransientOracle ref(rate);ref.setParameter(0,attack);ref.setParameter(3,filter);
 auto historical=ref;historical.magnitude=false;historical.cleanup=true;
 auto uninterrupted=render(historical,frames),old=render(historical,block);oldFail+=old!=uninterrupted;
 mda_pilot::Kernel candidate(mda_pilot::Fx::Transient);check(candidate.prepare(rate)&&candidate.set(0,attack)&&candidate.set(3,filter));
 check(render(candidate,block)==render(ref,frames));++cases;
 for(int i=edge;i<frames;++i)worst=std::max(worst,std::abs(double(old[0][i])-uninterrupted[0][i]));
 }
 std::printf("TRANSIENT_HISTORY cases=%u old_fail=%u max_error=%.9g PASS\n",cases,oldFail,worst);return oldFail!=cases;
}
