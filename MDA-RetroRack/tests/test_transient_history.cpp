#include "../research/portable-pilot/Pilot.hpp"
#include <vector>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
using PCM=std::vector<float>;
using Stereo=std::array<PCM,2>;
static void check(bool b){if(!b)std::abort();}
constexpr int frames=8192,edge=4096;
// Exact historical block-end reset, isolated as a negative control.
struct Before : mda_pilot::Kernel {
 using mda_pilot::Kernel::Kernel;
 bool process(std::span<const float> l,std::span<const float> r,std::span<float> a,std::span<float> b) noexcept {
  const bool ok=Kernel::process(l,r,a,b);
  if(ok&&!l.empty()&&s[0]<1.e-10)s.fill(0);
  return ok;
 }
};
template<class D> Stereo render(D d,float rate,int n,float filter,float attack){
 check(d.prepare(rate)&&d.set(0,attack)&&d.set(3,filter));
 Stereo in{PCM(frames),PCM(frames)},out=in;
 for(int i=0;i<edge;++i){in[0][i]=.3f;in[1][i]=-.3f;}
 for(int i=edge;i<frames;++i)in[0][i]=in[1][i]=.1f*std::sin(float(i-edge)*.05f);
 for(int at=0;at<frames;at+=n){const auto count=std::min(n,frames-at);check(d.process(std::span(in[0]).subspan(at,count),std::span(in[1]).subspan(at,count),std::span(out[0]).subspan(at,count),std::span(out[1]).subspan(at,count)));}
 for(int i=0;i<frames;++i)check(std::isfinite(out[0][i])&&std::isfinite(out[1][i]));
 return out;
}
int main(){unsigned cases=0,oldFail=0;double worst=0;
 for(float rate:{44100.f,48000.f,88200.f,96000.f})for(float filter:{.1f,.9f})for(float attack:{.1f,.9f})for(int block:{1,64,512,2048}){
 auto original=Before(mda_pilot::Fx::Transient);auto candidate=mda_pilot::Kernel(mda_pilot::Fx::Transient);
 auto ref=render(original,rate,frames,filter,attack),old=render(original,rate,block,filter,attack),fixed=render(candidate,rate,block,filter,attack);
 check(fixed==ref);oldFail+=old!=ref;++cases;
 for(int i=edge;i<frames;++i)worst=std::max(worst,std::abs(double(old[0][i])-ref[0][i]));
 }
 std::printf("TRANSIENT_HISTORY cases=%u old_fail=%u max_error=%.9g PASS\n",cases,oldFail,worst);return oldFail!=cases;
}
