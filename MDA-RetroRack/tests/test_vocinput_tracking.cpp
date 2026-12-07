#include "../src/RackVocInputDSP.hpp"
#include <cmath>
#include <vector>
#include <cstdio>
#include <algorithm>
template<class D> std::vector<float> render(int sr,int block,float mode,int scene){
 D d{float(sr)};d.setParameter(1,.5f);d.setParameter(0,mode);d.setParameter(4,.75f);
 int n=sr;std::vector<float> l(n),r(n),a(n),b(n);double phase=0.;
 for(int i=0;i<n;++i){double hz=scene==0?100.+400.*i/n:scene==1?(i<n/2?80.:450.):scene==2?220.:50.+1000.*i/n;phase+=6.283185307179586*hz/sr;l[i]=float(.5*std::sin(phase));}
 for(int at=0;at<n;at+=block){const float* in[]{l.data()+at,r.data()+at};float* out[]{a.data()+at,b.data()+at};d.processReplacing(in,out,std::min(block,n-at));}
 return b;
}
int main(){unsigned cases=0,failed=0,fixfail=0;double worst=0;
 for(int sr:{44100,48000,88200,96000})for(float m:{.5f,1.f})for(int scene=0;scene<4;++scene){
  auto a=render<batch8_dsp::VocInput>(sr,sr,m,scene);
  for(int block:{1,64,512,8192}){
   auto b=render<batch8_dsp::VocInput>(sr,block,m,scene),c=render<rack_vocinput_dsp::VocInput>(sr,block,m,scene);
   bool different=a!=b;++cases;failed+=different;fixfail+=a!=c;
   for(size_t i=0;i<a.size();++i){if(!std::isfinite(a[i])||!std::isfinite(b[i])||!std::isfinite(c[i]))return 2;worst=std::max(worst,std::abs(double(a[i])-b[i]));}
  }
 }
 std::printf("VOCINPUT_TRACKING cases=%u historicalFail=%u fixedFail=%u maxOldError=%.9g FS\n",cases,failed,fixfail,worst);
 return cases!=128||!failed||fixfail;
}
