#include "../src/RackLoudnessDSP.hpp"
#include <cmath>
#include <cstdio>
#include <algorithm>
#include <vector>
template<class D> std::vector<float> render(int sr,float p,int split,bool right,float v,float v2){
 int n=8192;D d{float(sr)};d.setParameter(0,p);std::vector<float> l(n),r(n),a(n),b(n);auto& i=right?r:l;i[0]=v;i[1]=v2;
 for(int at=0;at<n;){int len=at==0?split:n-at;const float* in[]={l.data()+at,r.data()+at};float* out[]={a.data()+at,b.data()+at};d.processReplacing(in,out,len);at+=len;}return right?b:a;
}
int main(){unsigned cases=0,fail=0,fixfail=0;double worst=0;
 for(int sr:{44100,48000,88200,96000})for(float p:{.6f,.7f,.8f,.9f,1.f})for(bool right:{false,true})for(float v:{.1f,.5f,1.f}){
  extra_dsp::Loudness d{float(sr)};d.setParameter(0,p);float k=d.A0;float z0=k*v,z1=k*z0;float znew=z1-z1/k;float v2=z0+(znew-z0)/k;
  auto a=render<extra_dsp::Loudness>(sr,p,8192,right,v,v2),b=render<extra_dsp::Loudness>(sr,p,2,right,v,v2),c=render<rack_loudness_dsp::Loudness>(sr,p,2,right,v,v2);
  fixfail+=a!=c;double e=0;for(size_t i=2;i<a.size();++i){if(!std::isfinite(a[i])||!std::isfinite(b[i])||!std::isfinite(c[i]))return 1;e=std::max(e,std::abs(double(a[i])-b[i]));}
  ++cases;fail+=e>0;worst=std::max(worst,e);
 }
 std::printf("LOUDNESS_HISTORY cases=%u oldFail=%u fixFail=%u maxOldError=%.9g FS\n",cases,fail,fixfail,worst);return cases!=120||fixfail||fail!=120;
}
