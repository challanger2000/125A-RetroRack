#include "OriginalReference.hpp"
#include "Pilot.hpp"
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
template<class R> int run(Fx fx,const char* name){
 int cases=0,failed=0;float maxError=0;size_t firstDiff=0;
 for(float sr:{44100.f,48000.f,96000.f})for(int block:{1,16,63,128,512,8192})for(int signal=0;signal<4;++signal){
  Kernel meta(fx);for(int scene=-1;scene<int(meta.count())*4+8;++scene){
   Kernel k(fx);k.prepare(sr);R ref(sr);
   if(scene>=0){if(scene<int(k.count())*4){int p=scene/4;float v=std::array{0.f,.2f,.8f,1.f}[scene%4];k.set(p,v);ref.setParameter(p,v);}else for(size_t p=0;p<k.count();++p){float v=(noise()+1.f)*.5f;k.set(p,v);ref.setParameter(int(p),v);}}
   // One valid preceding element allows the original pre-decrement idiom.
   std::vector<float> l(n+1),r(n+1),a(n+1),b(n+1),x(n+1),y(n+1);
   for(size_t i=1;i<=n;++i){switch(signal){case 0:l[i]=.25f*std::sin(float(i)*.07f);r[i]=.19f*std::cos(float(i)*.035f);break;case 1:l[i]=.4f*noise();r[i]=.3f*noise();break;case 2:l[i]=(i==1||i==1025)?.6f:0.f;r[i]=(i==2||i==1026)?-.4f:0.f;break;default:l[i]=(i<4096?.12f*std::sin(float(i)*.31f):0);r[i]=(i<4096?.1f*std::cos(float(i)*.29f):0);}}
   for(size_t off=1;off<=n;){size_t len=std::min(size_t(block),n-off+1);float* in[]={l.data()+off,r.data()+off};float* out[]={a.data()+off,b.data()+off};ref.processReplacing(in,out,int(len));if(!k.process({l.data()+off,len},{r.data()+off,len},{x.data()+off,len},{y.data()+off,len}))std::exit(2);off+=len;}
   bool ok=true;for(size_t i=1;i<=n;++i){if(!std::isfinite(a[i])||!std::isfinite(b[i])||bits(a[i])!=bits(x[i])||bits(b[i])!=bits(y[i])){if(ok&&failed==0){firstDiff=i;std::cerr<<name<<" first mismatch rate="<<sr<<" block="<<block<<" signal="<<signal<<" scene="<<scene<<" frame="<<i<<" L="<<a[i]<<"/"<<x[i]<<" R="<<b[i]<<"/"<<y[i]<<"\n";}ok=false;}maxError=std::max({maxError,std::abs(a[i]-x[i]),std::abs(b[i]-y[i])});}++cases;if(!ok)++failed;
  }
 }
 std::cout<<name<<","<<cases<<","<<failed<<","<<maxError<<","<<firstDiff<<"\n";return failed;
}
int main(){std::cout<<"effect,cases,bit_mismatches,max_absolute_error,first_diff_frame\n";int f=0;f+=run<original_reference::Overdrive>(Fx::Overdrive,"Overdrive");f+=run<original_reference::RingMod>(Fx::RingMod,"RingMod");f+=run<original_reference::Envelope>(Fx::Envelope,"Envelope");f+=run<original_reference::Transient>(Fx::Transient,"Transient");f+=run<original_reference::Image>(Fx::Image,"Image");f+=run<original_reference::Limiter>(Fx::Limiter,"Limiter");return f?1:0;}
