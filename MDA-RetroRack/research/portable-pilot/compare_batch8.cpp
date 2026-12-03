#include "OriginalBatch8.hpp"
#include "Batch8DSP.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <vector>
using namespace std;
constexpr size_t n=8192;
uint32_t bits(float x){return bit_cast<uint32_t>(x);}
uint32_t seed=12345678;
float noise(){seed=1664525u*seed+1013904223u;return float(seed>>8)/8388608.f-1.f;}
template<class R,class D,size_t N> int run(const char* name){
 int cases=0,failed=0;float peak=0;size_t firstDiff=0; int nonfinite=0;
 for(float sr:{44100.f,48000.f,96000.f})for(int block:{1,16,63,128,512,8192})for(int signal=0;signal<4;++signal){
  for(int scene=-1;scene<int(N)*4+8;++scene){
   original_batch8::reference_seed=1;auto ref=make_unique<R>(sr);auto k=make_unique<D>(sr);
   if(scene>=0){if(scene<int(N)*4){int p=scene/4;float v=array{0.f,.2f,.8f,1.f}[scene%4];k->setParameter(p,v);ref->setParameter(p,v);}else for(size_t p=0;p<N;++p){float v=(noise()+1.f)*.5f;k->setParameter(int(p),v);ref->setParameter(int(p),v);}}
   vector<float> l(n+1),r(n+1),a(n+1),b(n+1),x(n+1),y(n+1);
   for(size_t i=1;i<=n;++i){switch(signal){case 0:l[i]=.25f*sin(float(i)*.07f);r[i]=.19f*cos(float(i)*.035f);break;case 1:l[i]=.4f*noise();r[i]=.3f*noise();break;case 2:l[i]=(i==1)?.6f:0.f;r[i]=(i==1)?.4f:0.f;break;default:l[i]=(i<4096?.12f*sin(float(i)*.31f):0);r[i]=(i<4096?.1f*cos(float(i)*.29f):0);}}
   for(size_t off=1;off<=n;){size_t len=min(size_t(block),n-off+1);float* in[]={l.data()+off,r.data()+off};float* out[]={a.data()+off,b.data()+off};ref->processReplacing(in,out,int(len));const float* ci[]={l.data()+off,r.data()+off};float* co[]={x.data()+off,y.data()+off};k->processReplacing(ci,co,int(len));off+=len;}
   bool ok=true;bool nf=false;for(size_t i=1;i<=n;++i){if(!isfinite(a[i])||!isfinite(b[i]))nf=true;if(!isfinite(a[i])||!isfinite(b[i])||bits(a[i])!=bits(x[i])||bits(b[i])!=bits(y[i])){if(ok&&failed==0){firstDiff=i;cerr<<name<<" mismatch "<<sr<<","<<block<<","<<signal<<","<<scene<<","<<i<<" L "<<a[i]<<"/"<<x[i]<<" R "<<b[i]<<"/"<<y[i]<<"\n";}ok=false;}peak=max({peak,abs(a[i]),abs(b[i])});}++cases;if(!ok)++failed;if(nf){++nonfinite;cerr<<name<<" nonfinite reference: "<<sr<<","<<block<<","<<signal<<","<<scene<<"\n";}
  }
 }
 cout<<name<<","<<cases<<","<<failed<<","<<firstDiff<<","<<peak<<","<<nonfinite<<endl;return failed;
}
int main(){cout<<"effect,cases,mismatches,first_diff_frame,reference_peak_fs,nonfinite_reference_cases"<<endl;int f=0;f+=run<original_batch8::VocInput,batch8_dsp::VocInput,5>("VocInput");f+=run<original_batch8::TalkBox,batch8_dsp::TalkBox,4>("TalkBox");f+=run<original_batch8::RezFilter,batch8_dsp::RezFilter,10>("RezFilter");return f?1:0;}
