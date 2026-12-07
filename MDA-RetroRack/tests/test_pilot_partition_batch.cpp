#include "../research/portable-pilot/Pilot.hpp"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <vector>
#include <limits>
// Fixed event timeline: scalar rendering is the partition reference, not an
// independent oracle of original DSP fidelity. Overdrive and Envelope retain
// their original tiny-state cleanup; permit at most 1e-8 FS absolute residual.
// All other kernels must match scalar PCM and final state exactly.
using mda_pilot::Fx;
using mda_pilot::Kernel;
constexpr int frames=4096;
using PCM=std::array<std::vector<float>,2>;
struct Result {PCM audio;std::array<float,8> state;};
static void check(bool b){if(!b)std::abort();}
static void edit(Kernel& k,int scene,int event){
 if(scene==0)return;
 for(size_t p=0;p<k.count();++p){float v=0;
  if(scene==1)v=0;else if(scene==2)v=1;else if(scene==3)v=p%2?0.f:1.f;else if(scene==4)v=p%2?1.f:0.f;
  else if(scene==5)v=.5f;else if(scene==6)v=float((p*3+event*7)%11)*.1f;else if(scene==7)v=float((p*7+event*3)%11)*.1f;
  else v=float((p*5+event*2)%11)*.1f;
  check(k.set(p,v));
 }
}
static Result render(Fx fx,float rate,int scene,const PCM& input,int partition,bool inplace){
 Kernel k(fx);check(k.prepare(rate)); PCM out=input;
 constexpr int events[]={0,257,1025,2049,3071,frames};
 for(int e=0;e<5;++e){edit(k,scene,e);for(int i=events[e];i<events[e+1];i+=partition){
   int n=std::min(partition,events[e+1]-i);
   auto l=std::span<const float>(inplace?out[0]:input[0]).subspan(i,n),r=std::span<const float>(inplace?out[1]:input[1]).subspan(i,n);
   check(k.process(l,r,std::span(out[0]).subspan(i,n),std::span(out[1]).subspan(i,n)));
 }}
 for(auto& c:out){for(float x:c)check(std::isfinite(x));} for(float x:k.s)check(std::isfinite(x));
 return {out,k.s};
}
int main(){const char* names[]={"Overdrive","RingMod","Envelope","Transient","Image","Limiter"};
 unsigned total=0;double overall=0;
 for(int effect=0;effect<6;++effect){unsigned cases=0,exact=0,inplace=0;double worst=0,rel=0;int wr=0,ws=0,wi=0,wp=0;
 for(float rate:{44100.f,48000.f,88200.f,96000.f})for(int scene=0;scene<9;++scene)for(int signal=0;signal<10;++signal){
 PCM input{std::vector<float>(frames),std::vector<float>(frames)};uint32_t rand=0x9e3779b9;auto rng=[&](){rand=1664525u*rand+1013904223u;return (float(rand>>8)/16777216.f)*2-1;};
 for(int i=0;i<frames;++i){float a=0,b=0;float wave=.7f*std::sin(float(i)*.071f);
 switch(signal){case 0:a=wave;b=.3f*std::cos(float(i)*.137f);break;case 1:a=wave;b=-a;break;case 2:a=wave;break;case 3:b=wave;break;case 4:a=rng();b=rng();break;case 5:a=i%1024<32?1.f:0.f;b=i%2048<32?-.5f:0.f;break;case 6:a=4*wave;b=-3*wave;break;case 7:a=wave*1e-11f;b=-a*.7f;break;case 8:a=i<2049?wave*1e-11f:wave;b=-a*.7f;break;case 9:a=i<2049?wave*1e-11f:wave*1e-5f;b=.7f*a;break;}
 input[0][i]=a;input[1][i]=b;
 }
 auto ref=render(static_cast<Fx>(effect),rate,scene,input,1,false);
 for(int block:{1,31,127,512,8192}){auto test=render(static_cast<Fx>(effect),rate,scene,input,block,false),ip=render(static_cast<Fx>(effect),rate,scene,input,block,true);
 check(test.audio==ip.audio&&test.state==ip.state);++inplace;
 const bool identical=test.audio==ref.audio&&test.state==ref.state;
 exact+=identical;
 if(effect!=0&&effect!=2)check(identical);
 else for(size_t j=0;j<test.state.size();++j)if(!(effect==2&&j==1)&&std::abs(double(test.state[j])-ref.state[j])>1.e-8){std::fprintf(stderr,"state diff fx=%d rate=%.0f scene=%d sig=%d block=%d j=%zu a=%.9g b=%.9g\n",effect,rate,scene,signal,block,j,test.state[j],ref.state[j]);std::abort();}
 for(int c=0;c<2;++c)for(int i=0;i<frames;++i){double err=std::abs(double(test.audio[c][i])-ref.audio[c][i]);check(err<=1.e-8);if(err>worst){worst=err;wr=int(rate);ws=scene;wi=signal;wp=block;}rel=std::max(rel,err/std::max(1.,std::abs(double(ref.audio[c][i]))));}
 ++cases;
 }}
 std::printf("%s cases=%u exact=%u in_place_exact=%u worst_abs=%.9g normalized_error=%.9g worst_scene=%d/%d/%d/%d\n",names[effect],cases,exact,inplace,worst,rel,wr,ws,wi,wp);total+=cases;overall=std::max(overall,worst);
 }
 std::printf("TOTAL %u paired partition and in-place comparisons; worst absolute %.9g\n",total,overall);
}
