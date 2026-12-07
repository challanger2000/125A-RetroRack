#include "../research/portable-pilot/Pilot.hpp"
#include <array>
#include <vector>
#include <cmath>
#include <cstdio>
#include <cstdlib>
using K=mda_pilot::Kernel;
using PCM=std::array<std::vector<float>,2>;
static void check(bool b){if(!b)std::abort();}
// Independent scalar transcription of the original filter and envelope laws.
// Only the linked detector differs in the corrected reference. No block reset.
static PCM reference(K d,const PCM& in,bool historical){
 PCM out=in;float e1=0,e2=0,e3=0,e4=0,f1=0,f2=0;
 const auto& c=d.c;
 for(size_t i=0;i<in[0].size();++i){
  const float a=in[0][i],b=in[1][i];
  f1=c[2]*f1+c[1]*a;f2=c[2]*f2+c[1]*b;
  const float e=f1+c[3]*a,f=f2+c[3]*b;
  const float j=historical?std::abs(a+b):(a<0?-a:a)+(b<0?-b:b);
  e1=j>e1?e1+c[4]*(j-e1):e1*c[6];e2=j>e2?e2+c[5]*(j-e2):e2*c[6];
  e3=j>e3?e3+c[7]*(j-e3):e3*d.release3;e4=j>e4?e4+c[7]*(j-e4):e4*d.release4;
  const float g=e1-e2+e3-e4;
  out[0][i]=c[0]*(a+e*g);out[1][i]=c[0]*(b+f*g);
 }
 return out;
}
static PCM render(K d,const PCM& in,size_t block){
 PCM out=in;for(size_t i=0;i<in[0].size();i+=block){const auto n=std::min(block,in[0].size()-i);check(d.process(std::span(in[0]).subspan(i,n),std::span(in[1]).subspan(i,n),std::span(out[0]).subspan(i,n),std::span(out[1]).subspan(i,n)));}return out;
}
int main(){unsigned cases=0,oldFail=0,aligned=0,engaged=0;double worst=0;
 constexpr size_t n=8192;PCM l{std::vector<float>(n),std::vector<float>(n)};
 for(float rate:{44100.f,48000.f,88200.f,96000.f})for(float attack:{0.f,.2f,.8f,1.f})for(float release:{.2f,.8f})for(float filter:{.1f,.9f})for(float amp:{.2f,.8f})for(int scene:{0,1,2}){
  K d(mda_pilot::Fx::Transient);check(d.prepare(rate)&&d.set(0,attack)&&d.set(1,release)&&d.set(3,filter));
  for(size_t i=0;i<n;++i){const float v=(i%1024<128?amp:amp*.05f)*((i/47)%2?-1.f:1.f);l[0][i]=v;l[1][i]=scene==0?v*.75f:scene==1?-v*.75f:((i/113)%2?-1.f:1.f)*v;}
  const auto ref=reference(d,l,false),old=reference(d,l,true);
  if(scene==0){check(old==ref);++aligned;}else{check(old!=ref);++oldFail;}
  check(ref!=l);++engaged;
  for(size_t block:{1u,63u,512u,8192u}){const auto out=render(d,l,block);check(out==ref);++cases;for(size_t i=0;i<n;++i){check(std::isfinite(out[0][i])&&std::isfinite(out[1][i]));worst=std::max(worst,std::abs(double(old[0][i])-ref[0][i]));}}
  PCM flipped=l;for(auto& x:flipped[1])x=-x;auto out=render(d,flipped,63);for(size_t i=0;i<n;++i)check(out[0][i]==ref[0][i]&&out[1][i]==-ref[1][i]);
 }
 std::printf("TRANSIENT_POLARITY comparisons=%u old_negative_scenes=%u aligned_controls=%u engaged_scenes=%u max_old_error=%.9g FS\n",cases,oldFail,aligned,engaged,worst);return !(cases==1536&&oldFail==256&&aligned==128&&engaged==384);
}
