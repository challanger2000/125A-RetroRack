#include "RezFilterGuard.hpp"
#include <array>
#include <bit>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <limits>
using namespace rez_guard;
void check(bool v){if(!v)std::abort();}
struct Original {
 float b0=0,b1=0;
 float step(float a,float i,float q,float g){float t=q+q*(1.0f+i*(1.0f+1.1f*i));b0+=i*(g*a-b0+t*(b0-b1));b1+=i*(b0-b1);return b1;}
};
int main(){
 constexpr Budget b{1.f,4.f,.5f};
 int cases=0;uint64_t samples=0;float peak=0;
 for(float q:{0.f,.3f,.6f,.9f,.99f})for(float i:{0.f,.01f,.05f,.1f,.2f,.5f,.8f,1.f})for(int fixture=0;fixture<4;++fixture){
  Core c(b);Original ref;uint32_t rng=1;
  for(int n=0;n<8192;++n){rng=rng*1664525u+1013904223u;
   float x=fixture==0?(n==0?.001f:0.f):fixture==1?.001f*std::sin(float(n)*.07f):fixture==2?.001f*(float(rng>>8)/8388608.f-1.f):.0001f;
   float y=ref.step(x,i,q,.5f),z=c.step(x,i,q,.5f);
   check(c.status()==Fault::none&&std::bit_cast<uint32_t>(y)==std::bit_cast<uint32_t>(z));peak=std::max(peak,std::abs(z));++samples;
  }++cases;
 }
 std::cout<<"Frozen positive cases: "<<cases<<", exact samples: "<<samples<<", peak FS: "<<peak<<'\n';
 int modCases=0;uint64_t modSamples=0;
 for(float q:{0.f,.3f,.6f,.9f,.99f})for(float speed:{.0001f,.001f,.01f})for(float center:{.15f,.5f,.8f}){
  Core c(b);Original ref;
  for(int n=0;n<8192;++n){float i=center+.05f*std::sin(float(n)*speed),a=.001f*std::sin(float(n)*.07f);
   float y=ref.step(a,i,q,.5f),z=c.step(a,i,q,.5f);
   check(c.status()==Fault::none&&std::bit_cast<uint32_t>(y)==std::bit_cast<uint32_t>(z));++modSamples;
  }++modCases;
 }
 std::cout<<"Smooth modulation cases: "<<modCases<<", exact samples: "<<modSamples<<'\n';
 Core staticBad(b);check(staticBad.step(.001f,1.287f,.99f,.5f)==0.f&&staticBad.status()==Fault::poles);
 Core switched(b);int first=-1;float switchPeak=0;
 for(int n=0;n<10000;++n){float z=switched.step(n==0?.001f:0.f,n%2?1.f:.5f,.99f,.5f);check(std::isfinite(z)&&std::abs(z)<=b.output);switchPeak=std::max(switchPeak,std::abs(z));if(first<0&&switched.status()!=Fault::none)first=n;}
 check(first>=0&&switched.status()==Fault::output);check(switched.step(.01f,.5f,.99f,.5f)==0.f);
 switched.reset();Core fresh(b);for(int n=0;n<128;++n)check(switched.step(.001f,.5f,.9f,.5f)==fresh.step(.001f,.5f,.9f,.5f));
 std::cout<<"Static fault before output; switching fault at zero-based sample "<<first<<", prior peak FS "<<switchPeak<<"; latch and reset PASS\n";
 Core invalid(b);check(invalid.step(std::numeric_limits<float>::quiet_NaN(),.1f,.5f,.5f)==0.f&&invalid.status()==Fault::input);
 Core wrong({1.f,1.f,2.f});check(wrong.status()==Fault::policy&&wrong.step(0,.1f,.5f,.5f)==0.f);
 Core internal({1.f,.001f,.001f});check(internal.step(1.f,.5f,.99f,5.f)==0.f&&internal.status()==Fault::state);
 // Arbitrary normalized coefficient switching: invariant of containment, NOT filter stability.
 uint32_t rng=123;int tripped=0,clean=0;uint64_t count=0,accepted=0;
 auto rand01=[&](){rng=rng*1664525u+1013904223u;return float(rng>>8)/16777215.f;};
 for(int scene=0;scene<1000;++scene){Core c(b);for(int n=0;n<2048;++n){float a=(2*rand01()-1)*.25f,i=1.29f*rand01(),q=.99f*rand01(),g=5.f*rand01();float y=c.step(a,i,q,g);check(std::isfinite(y)&&std::abs(y)<=b.output);++count;if(c.status()==Fault::none)++accepted;}if(c.status()!=Fault::none)++tripped;else ++clean;}
 check(tripped>0&&accepted>0);std::cout<<"Random switching samples "<<count<<", accepted before latch "<<accepted<<", tripped "<<tripped<<", clean "<<clean<<"; invalid input/policy/internal state checks PASS\n";
}
