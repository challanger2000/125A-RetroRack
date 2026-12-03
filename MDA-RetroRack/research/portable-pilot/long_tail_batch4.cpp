#include "OriginalBatch4.hpp"
#include "Batch4DSP.hpp"
#include "ExtraAdapter.hpp"
#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <vector>
using namespace mda_pilot;
void check(bool v,const char* s){if(!v){std::cerr<<s<<'\n';std::exit(1);}}
template<class R,class D,std::size_t N> void run(const char* name,std::array<float,N> defaults,std::size_t mix){
 constexpr std::size_t n=720000, start=360000, burst=4096;
 std::vector<float> l(n+1),r(n+1),a(n+1),b(n+1),x(n+1),y(n+1);
 for(std::size_t i=start+1;i<=start+burst;++i){l[i]=.22f*std::sin(float(i-start)*.123f);r[i]=.17f*std::cos(float(i-start)*.073f);}
 unsigned cases=0;std::size_t minTail=n;
 for(float sr:{44100.f,48000.f,96000.f})for(int block:{63,128,512})for(float setting:{.25f,1.f}){
  auto k=std::make_unique<ExtraKernel<D,N>>(sr,defaults);auto ref=std::make_unique<R>(sr);
  check(k->set(0,setting)&&k->set(mix,.75f),"set");ref->setParameter(0,setting);ref->setParameter(int(mix),.75f);
  for(std::size_t off=1;off<=n;){std::size_t len=std::min(std::size_t(block),n-off+1);float* in[]={l.data()+off,r.data()+off};float* out[]={a.data()+off,b.data()+off};ref->processReplacing(in,out,int(len));check(k->process({l.data()+off,len},{r.data()+off,len},{x.data()+off,len},{y.data()+off,len}),"render");off+=len;}
  std::size_t tail=0;for(std::size_t i=1;i<=n;++i){check(std::isfinite(a[i])&&std::isfinite(b[i])&&std::bit_cast<uint32_t>(a[i])==std::bit_cast<uint32_t>(x[i])&&std::bit_cast<uint32_t>(b[i])==std::bit_cast<uint32_t>(y[i]),"PCM mismatch");if(i>start+burst&&std::max(std::abs(a[i]),std::abs(b[i]))>1.e-7f)++tail;}
  check(tail>0,"no observable delayed tail");minTail=std::min(minTail,tail);++cases;
 }
 std::cout<<name<<","<<cases<<",0,"<<minTail<<"\n";
}
int main(){std::cout<<"effect,cases,mismatches,min_tail_samples_over_1e-7\n";run<original_batch4::Delay,batch4_dsp::Delay>("Delay",std::array{.5f,.27f,.7f,.5f,.33f,.5f},4);run<original_batch4::DubDelay,batch4_dsp::DubDelay>("DubDelay",std::array{.5f,.7f,.4f,0.f,.5f,.33f,.5f},5);run<original_batch4::ThruZero,batch4_dsp::ThruZero>("ThruZero",std::array{.3f,.43f,.47f,.3f,1.f},2);}
