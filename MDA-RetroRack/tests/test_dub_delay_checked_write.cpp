#include "../src/RackDubDelayDSP.hpp"
#include <array>
#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <limits>
#include <memory>
static void check(bool b){if(!b)std::abort();}
static bool exact(float a,float b){return std::bit_cast<std::uint32_t>(a)==std::bit_cast<std::uint32_t>(b);}
template<class D> void run(D& d,const float* l,const float* r,float* a,float* b,int n){const float* in[]{l,r};float* out[]{a,b};d.processReplacing(in,out,n);}
int main(){
 unsigned blocks=0;std::array<float,512> l{},r{},a{},b{},x{},y{};
 for(float sr:{44100.f,48000.f,96000.f})for(int n:{63,128,512})for(int scene=0;scene<8;++scene){
  auto partitioned=std::make_unique<rack_dub_delay_dsp::DubDelay>(sr);auto tested=std::make_unique<rack_dub_delay_dsp::DubDelay>(sr);
  for(int block=0;block<900;++block){
   if(scene&&block%47==0)for(int k=0;k<7;++k){const float v=float((scene*13+block*7+k*19)%101)/100.f;partitioned->setParameter(k,v);tested->setParameter(k,v);}
   for(int i=0;i<n;++i){const auto j=float(block*n+i);l[i]=block%53<33?.41f*std::sin(j*.0123f):0.f;r[i]=block%53<33?.32f*std::cos(j*.043f):0.f;}
   for(int at=0;at<n;){const int count=std::min(17,n-at);run(*partitioned,l.data()+at,r.data()+at,a.data()+at,b.data()+at,count);at+=count;}
   run(*tested,l.data(),r.data(),x.data(),y.data(),n);
   check(tested->finite()&&exact(partitioned->fil0,tested->fil0)&&exact(partitioned->env,tested->env)&&exact(partitioned->dlbuf,tested->dlbuf)&&exact(partitioned->phi,tested->phi)&&partitioned->ipos==tested->ipos);
   for(int i=0;i<n;++i)check(exact(a[i],x[i])&&exact(b[i],y[i]));
   ++blocks;
  }
  for(int i=0;i<323768;++i)check(exact(partitioned->buffer[i],tested->buffer[i]));
 }
 for(float sr:{44100.f,48000.f,96000.f}){
  auto d=std::make_unique<rack_dub_delay_dsp::DubDelay>(sr);
  d->dlbuf=std::numeric_limits<float>::quiet_NaN();
  run(*d,l.data(),r.data(),x.data(),y.data(),1);check(!d->finite()&&d->fault);
  for(float v:d->buffer)check(std::isfinite(v));
  x.fill(123.f);y.fill(456.f);run(*d,l.data(),r.data(),x.data(),y.data(),128);check(x[0]==123.f&&y[0]==456.f);
  d=std::make_unique<rack_dub_delay_dsp::DubDelay>(sr);d->fil0=std::numeric_limits<float>::infinity();
  run(*d,l.data(),r.data(),x.data(),y.data(),1);check(!d->finite()&&d->fault);for(float v:d->buffer)check(std::isfinite(v));
  d=std::make_unique<rack_dub_delay_dsp::DubDelay>(sr);run(*d,l.data(),r.data(),x.data(),y.data(),128);check(d->finite());
 }
 std::printf("%u bit-exact cross-partition stereo blocks and final ring states; six injected state fault/latch/reset cases\n",blocks);
}
