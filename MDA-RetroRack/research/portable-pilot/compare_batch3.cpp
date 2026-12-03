#include "OriginalBatch3.hpp"
#include "ExtraAdapter.hpp"
#include "Batch3DSP.hpp"
#include <algorithm>
#include <bit>
#include <cstdint>
#include <iostream>
#include <vector>
#include <cstdlib>
using namespace mda_pilot;
constexpr size_t n=8192;
uint32_t bits(float x){return std::bit_cast<uint32_t>(x);}
uint32_t seed=12345678;
float noise(){seed=1664525u*seed+1013904223u;return float(seed>>8)/8388608.f-1.f;}
void check(bool x,const char* why){if(!x){std::cerr<<why<<'\n';std::exit(2);}}
template<class R,class D,std::size_t N> int run(const char* name,std::array<float,N> defaults){
 int cases=0,failed=0;float maxError=0,peak=0;size_t firstDiff=0;
 for(float sr:{44100.f,48000.f,96000.f})for(int block:{1,16,63,128,512,8192})for(int signal=0;signal<4;++signal){
  for(int scene=-1;scene<int(N)*4+8;++scene){
   ExtraKernel<D,N> k(sr,defaults);R ref(sr);
   if(scene>=0){if(scene<int(N)*4){int p=scene/4;float v=std::array{0.f,.2f,.8f,1.f}[scene%4];check(k.set(p,v),"set");ref.setParameter(p,v);}else for(size_t p=0;p<N;++p){float v=(noise()+1.f)*.5f;check(k.set(p,v),"set joint");ref.setParameter(int(p),v);}}
   // Padded reference avoids undefined one-before-buffer pointer formation.
   std::vector<float> l(n+1),r(n+1),a(n+1),b(n+1),x(n+1),y(n+1);
   for(size_t i=1;i<=n;++i){switch(signal){case 0:l[i]=.25f*std::sin(float(i)*.07f);r[i]=.19f*std::cos(float(i)*.035f);break;case 1:l[i]=.4f*noise();r[i]=.3f*noise();break;case 2:l[i]=(i==1||i==1025)?.6f:0.f;r[i]=(i==2||i==1026)?-.4f:0.f;break;default:l[i]=(i<4096?.12f*std::sin(float(i)*.31f):0);r[i]=(i<4096?.1f*std::cos(float(i)*.29f):0);}}
   const auto before=k.values();check(!k.set(N,.5f)&&!k.set(0,std::numeric_limits<float>::quiet_NaN())&&!k.set(0,-.01f)&&!k.prepare(0)&&k.values()==before,"invalid controls");
   check(!k.process({l.data()+1,1},{r.data()+1,2},{x.data()+1,1},{y.data()+1,1}),"invalid block");check(k.process({},{},{},{}),"empty block");
   auto same=k;
   for(size_t off=1;off<=n;){size_t len=std::min(size_t(block),n-off+1);float* in[]={l.data()+off,r.data()+off};float* out[]={a.data()+off,b.data()+off};ref.processReplacing(in,out,int(len));check(k.process({l.data()+off,len},{r.data()+off,len},{x.data()+off,len},{y.data()+off,len}),"render");off+=len;}
   bool ok=true;for(size_t i=1;i<=n;++i){if(!std::isfinite(a[i])||!std::isfinite(b[i])||bits(a[i])!=bits(x[i])||bits(b[i])!=bits(y[i])){if(ok&&failed==0){firstDiff=i;std::cerr<<name<<" first mismatch rate="<<sr<<" block="<<block<<" signal="<<signal<<" scene="<<scene<<" frame="<<i<<" L="<<a[i]<<"/"<<x[i]<<" R="<<b[i]<<"/"<<y[i]<<"\n";}ok=false;}maxError=std::max({maxError,std::abs(a[i]-x[i]),std::abs(b[i]-y[i])});peak=std::max({peak,std::abs(a[i]),std::abs(b[i])});}++cases;if(!ok)++failed;
   // In-place (same-channel exact alias) and independent instance comparison.
   for(size_t off=1;off<=n;){size_t len=std::min(size_t(block),n-off+1);check(same.process({l.data()+off,len},{r.data()+off,len},{l.data()+off,len},{r.data()+off,len}),"in-place render");off+=len;}
   for(size_t i=1;i<=n;++i)check(bits(l[i])==bits(x[i])&&bits(r[i])==bits(y[i]),"in-place mismatch");
  }
 }
 std::cout<<name<<","<<cases<<","<<failed<<","<<maxError<<","<<firstDiff<<","<<peak<<"\n";return failed;
}
int main(){std::cout<<"effect,cases,bit_mismatches,max_absolute_error,first_diff_frame,original_peak_fs\n";int f=0;f+=run<original_batch3::Dynamics,batch3_dsp::Dynamics>("Dynamics",std::array{.6f,.4f,.1f,.18f,.55f,1.f,0.f,.1f,.5f,1.f});f+=run<original_batch3::Splitter,batch3_dsp::Splitter>("Splitter",std::array{.1f,.5f,.25f,.5f,.5f,.5f,.5f});f+=run<original_batch3::SubSynth,batch3_dsp::SubSynth>("SubSynth",std::array{0.f,.3f,.6f,1.f,.6f,.65f});f+=run<original_batch3::Stereo,batch3_dsp::Stereo>("Stereo",std::array{.78f,.43f,.5f,0.f,.5f});return f?1:0;}
