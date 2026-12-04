#include "../src/RackRePsychoDSP.hpp"
#include <array>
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
  auto original=std::make_unique<batch5_dsp::RePsycho>(sr);auto tested=std::make_unique<rack_repsycho_dsp::RePsycho>(sr);
  for(int block=0;block<600;++block){
   if(scene&&block%47==0)for(int k=0;k<7;++k){const float v=float((scene*13+block*7+k*19)%101)/100.f;original->setParameter(k,v);tested->setParameter(k,v);}
   for(int i=0;i<n;++i){const auto j=float(block*n+i);l[i]=block%53<33?.41f*std::sin(j*.0123f):0.f;r[i]=block%53<33?.32f*std::cos(j*.043f):0.f;}
   run(*original,l.data(),r.data(),a.data(),b.data(),n);run(*tested,l.data(),r.data(),x.data(),y.data(),n);
   check(tested->finite()&&exact(original->gai,tested->gai)&&exact(original->buf,tested->buf)&&exact(original->buf2,tested->buf2)&&original->tim==tested->tim);
   for(int i=0;i<n;++i)check(exact(a[i],x[i])&&exact(b[i],y[i]));
   ++blocks;
  }
  for(int i=0;i<22050;++i)check(exact(original->buffer[i],tested->buffer[i])&&exact(original->buffer2[i],tested->buffer2[i]));
 }
 for(float sr:{44100.f,48000.f,96000.f})for(float sign:{-1.f,1.f}){
  auto d=std::make_unique<rack_repsycho_dsp::RePsycho>(sr);d->tim=100;d->setParameter(6,0.f);
  l.fill(sign*std::numeric_limits<float>::max());r=l;
  run(*d,l.data(),r.data(),x.data(),y.data(),1);check(!d->finite()&&d->fault);
  for(float v:d->buffer)check(std::isfinite(v));
  for(float v:d->buffer2)check(std::isfinite(v));
  l.fill(.1f);r.fill(-.05f);x.fill(123.f);y.fill(456.f);run(*d,l.data(),r.data(),x.data(),y.data(),128);check(x[0]==123.f&&y[0]==456.f);
  d=std::make_unique<rack_repsycho_dsp::RePsycho>(sr);run(*d,l.data(),r.data(),x.data(),y.data(),128);check(d->finite());
 }
 std::printf("%u bit-exact stereo blocks and final ring states; six signed fault/latch/reset cases\n",blocks);
}
