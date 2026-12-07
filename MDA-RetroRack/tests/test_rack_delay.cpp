#include "../src/RackPilot.hpp"
#include "ThruZeroHistoryOracle.hpp"
#include <bit>
#include <cstdlib>
#include <iostream>
using namespace mda_rack;
static int failAfter=-1;
static size_t allocs=0,frees=0;
#if defined(_MSC_VER)
#define MDA_NOINLINE __declspec(noinline)
#else
#define MDA_NOINLINE __attribute__((noinline))
#endif
MDA_NOINLINE void* operator new(size_t n){if(failAfter==0)throw std::bad_alloc();if(failAfter>0)--failAfter;if(auto* p=std::malloc(n)){++allocs;return p;}throw std::bad_alloc();}
MDA_NOINLINE void operator delete(void* p) noexcept{if(p)++frees;std::free(p);}
void operator delete(void* p,size_t) noexcept{::operator delete(p);}
void check(bool v){if(!v)std::abort();}
constexpr size_t n=512;
using Buffer=std::array<float,n>;
bool exact(const Buffer& a,const Buffer& b){for(size_t i=0;i<n;++i)if(std::bit_cast<uint32_t>(a[i])!=std::bit_cast<uint32_t>(b[i]))return false;return true;}
template<class D> void direct(D& d,Buffer& l,Buffer& r){const float* in[]={l.data(),r.data()};float* out[]={l.data(),r.data()};d.processReplacing(in,out,int(n));}
int main(){
 Buffer l{},r{},a{},b{},x{},y{};
 int chain=0,recall=0,tail=0;
 for(float sr:{44100.f,48000.f,96000.f})for(bool edited:{false,true})for(bool swapped:{false,true}){
  Rack rack,copy;check(rack.prepare(sr)&&copy.prepare(sr));auto delay=rack.add(Fx::Delay),fl=rack.add(Fx::ThruZero);check(delay&&fl);
  batch4_dsp::Delay d(sr);ThruZeroHistoryOracle z(sr);
  if(edited){check(rack.set(delay,0,.8f)&&rack.set(delay,4,.9f)&&rack.set(fl,3,.8f)&&rack.set(fl,1,.8f));d.setParameter(0,.8f);d.setParameter(4,.9f);z.setParameter(3,.8f);z.setParameter(1,.8f);}
  check(rack.move(fl,swapped?0:1));auto state=rack.snapshot();check(copy.restore(state));check(!rack.set(delay,6,0)&&!rack.set(fl,5,0));
  for(int block=0;block<100;++block){for(size_t k=0;k<n;++k){const auto i=float(block*n+k);l[k]=block<8?.12f*std::sin(i*.017f):0.f;r[k]=block<8?.09f*std::cos(i*.043f):0.f;}
   bool skip=block%13==3;check(rack.bypass(fl,skip)&&copy.bypass(copy.at(swapped?0:1),skip));x=l;y=r;
   if(swapped&&!skip){direct(z,x,y);}direct(d,x,y);if(!swapped&&!skip){direct(z,x,y);}
   auto m=allocs,f=frees;check(rack.render(l,r,a,b)==Render::ok&&exact(a,x)&&exact(b,y));++chain;
   check(copy.render(l,r,a,b)==Render::ok&&exact(a,x)&&exact(b,y));++recall;check(m==allocs&&f==frees);
   if(block>16&&rack.lastPeak()>1.e-7f)++tail;
  }
  auto m=allocs,f=frees;rack.reset();check(rack.prepare(sr));check(allocs==m&&frees==f);
  check(copy.restore(state));check(rack.bypass(fl,false)&&copy.bypass(copy.at(swapped?0:1),false));l.fill(.05f);r.fill(-.01f);
  check(rack.render(l,r,a,b)==Render::ok&&copy.render(l,r,x,y)==Render::ok&&exact(a,x)&&exact(b,y));
 }
 check(tail>0);
 // Allocation failure must preserve live IDs, graph, history, and peak.
 Rack live,ref,target;check(live.prepare(48000)&&ref.prepare(48000)&&target.prepare(48000));auto id=live.add(Fx::Delay);check(id&&ref.restore(live.snapshot()));check(target.add(Fx::Delay)&&target.add(Fx::Delay));
 l.fill(.1f);r.fill(.03f);for(int j=0;j<20;++j)check(live.render(l,r,a,b)==Render::ok&&ref.render(l,r,x,y)==Render::ok&&exact(a,x)&&exact(b,y));
 auto state=target.snapshot();auto peak=live.lastPeak();auto outstanding=allocs-frees;
 failAfter=0;check(!live.add(Fx::Delay));failAfter=-1;check(live.size()==1&&live.at(0)==id&&live.lastPeak()==peak&&allocs-frees==outstanding);
 for(int fail:{0,1}){failAfter=fail;check(!live.restore(state));failAfter=-1;check(live.size()==1&&live.at(0)==id&&live.lastPeak()==peak&&allocs-frees==outstanding);check(live.render(l,r,a,b)==Render::ok&&ref.render(l,r,x,y)==Render::ok&&exact(a,x)&&exact(b,y));peak=live.lastPeak();}
 check(live.restore(state)&&live.size()==2&&!live.remove(id));check(live.at(0)==id+1&&live.at(1)==id+2);
 std::cout<<chain<<" bit-exact direct blocks; "<<recall<<" bit-exact recall blocks; "<<tail<<" nonzero tail blocks; zero render/reset/prepare allocations; allocation failure rollback PASS\n";
}
