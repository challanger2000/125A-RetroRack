#include "../src/RackVocInputDSP.hpp"
#include <array>
#include <vector>
#include <cstdio>
#include <cmath>
using PCM=std::array<std::vector<float>,2>;
// Restore only the historical grouped low-filter reset. SA23 is retained
// so this negative control isolates the new correction.
struct Historical : rack_vocinput_dsp::VocInput {
 using rack_vocinput_dsp::VocInput::VocInput;
 void processReplacing(const float* const* in,float* const* out,int n){
  rack_vocinput_dsp::VocInput::processReplacing(in,out,n);
  if(std::fabs(lbuf1)<=1.0e-10)lbuf0=lbuf1=lenv=0.f;
 }
};
template<class D> PCM run(int sr,float mode,float vu,const PCM& in,int split){
 D d{float(sr)};d.setParameter(1,.5f);d.setParameter(0,mode);d.setParameter(3,vu);d.setParameter(4,.75f);
 PCM o=in;int n=int(in[0].size());for(int at=0;at<n;){int len=at==0?split:n-at;
  const float* a[]{in[0].data()+at,in[1].data()+at};float* b[]{o[0].data()+at,o[1].data()+at};d.processReplacing(a,b,len);at+=len;}
 return o;
}
int main(){unsigned cases=0,old=0,fail=0;double worst=0.;
 for(int sr:{44100,48000,88200,96000})for(float mode:{.25f,.5f,1.f})for(float v:{.1f,.5f,1.f})for(float vu:{0.f,.1f,.5f,1.f}){
  int n=8192;PCM in{std::vector<float>(n),std::vector<float>(n)};
  // Two samples cancel the second integrator without cancelling the first.
  float lf=660.f*(1.f/float(sr)),l0=-lf*v,l1=lf*l0,target=l1-l1/lf,v2=(l0-target)/lf-l1;
  in[0][0]=v;in[0][1]=v2;for(int i=128;i<n;++i)in[0][i]=.15f*std::sin(float(i)*.031f);
  auto a=run<batch8_dsp::VocInput>(sr,mode,vu,in,n),b=run<Historical>(sr,mode,vu,in,2),c=run<rack_vocinput_dsp::VocInput>(sr,mode,vu,in,2);
  ++cases;old+=a!=b;fail+=a!=c;
  for(int i=0;i<n;++i){if(!std::isfinite(a[1][i])||!std::isfinite(b[1][i])||!std::isfinite(c[1][i])||c[0][i]!=in[0][i])return 2;worst=std::fmax(worst,std::abs(double(a[1][i])-b[1][i]));}
 }
 std::printf("VOCINPUT_HISTORY cases=%u historicalFail=%u fixedFail=%u maxOldError=%.9g FS\n",cases,old,fail,worst);
 return cases!=144||old<100||fail;
}
