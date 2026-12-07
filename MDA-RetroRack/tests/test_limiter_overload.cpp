#include "../research/portable-pilot/Pilot.hpp"
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>
using K=mda_pilot::Kernel;
static void check(bool b){if(!b)std::abort();}
int main(){unsigned cases=0,negative=0,ordinary=0,soft=0;double worst=0;
 constexpr int frames=4096;
 std::vector<float> l(frames),r(frames),x(frames),y(frames),a(frames),b(frames);
 for(float rate:{44100.f,48000.f,88200.f,96000.f})for(float mode:{0.f,1.f})for(float threshold:{0.f,.5f,1.f})for(float attack:{0.f,.25f,.75f})for(float amp:{.5f,1.f,4.f,32.f})for(int block:{1,63,512,4096}){
  K d(mda_pilot::Fx::Limiter);check(d.prepare(rate)&&d.set(0,threshold)&&d.set(1,.5f)&&d.set(2,.5f)&&d.set(3,attack)&&d.set(4,mode));
  for(int i=0;i<frames;++i){l[i]=(i<1024||i>=3072?amp:.125f)*(i%128<64?1.f:-1.f);r[i]=-.75f*l[i];}
  // Independent scalar detector/attenuation oracle with finite gain floor.
  float g=1.f,old=1.f;bool inverted=false;double diff=0;
  auto step=[&](float v,float left,float right){const float det=std::fabs(left)+std::fabs(right);if(mode>.5f){const float target=float(1.0/(1.0+d.c[0]*det));return v>target?v-d.c[2]*(v-target):v+d.c[3]*(target-v);}const float level=.5f*v*det;return level>d.c[0]?v-d.c[2]*(level-d.c[0]):v+float(d.c[3]*(1.0-v));};
  for(int i=0;i<frames;++i){old=step(old,l[i],r[i]);g=std::max(0.f,step(g,l[i],r[i]));a[i]=l[i]*d.c[1]*g;b[i]=r[i]*d.c[1]*g;inverted|=old<0.f;diff=std::max(diff,std::abs(double(a[i])-l[i]*d.c[1]*old));}
  for(int at=0;at<frames;at+=block){const int n=std::min(block,frames-at);check(d.process(std::span(l).subspan(at,n),std::span(r).subspan(at,n),std::span(x).subspan(at,n),std::span(y).subspan(at,n)));}
  check(x==a&&y==b&&d.s[0]==g&&std::isfinite(g)&&g>=0.f);
  for(int i=0;i<frames;++i)check(x[i]*l[i]>=0.f&&y[i]*r[i]>=0.f);
  if(amp<=1.f){check(!inverted&&diff==0);++ordinary;}
  if(mode>.5f){check(!inverted&&diff==0);++soft;}
  negative+=inverted;worst=std::max(worst,diff);++cases;
 }
 std::printf("LIMITER_OVERLOAD cases=%u historical_inversions=%u ordinary_controls=%u soft_controls=%u worst=%.9g FS\n",cases,negative,ordinary,soft,worst);return !negative;
}
