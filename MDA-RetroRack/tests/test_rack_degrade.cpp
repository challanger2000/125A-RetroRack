#include "../src/RackPilot.hpp"
#define batch4_dsp original_batch4_dsp
#include "../research/portable-pilot/Batch4DSP.hpp"
#undef batch4_dsp
#include <bit>
#include <cstdlib>
#include <iostream>
using namespace mda_rack;
void check(bool v){if(!v)std::abort();}
bool exact(std::span<const float> a,std::span<const float> b){for(size_t i=0;i<a.size();++i)if(std::bit_cast<uint32_t>(a[i])!=std::bit_cast<uint32_t>(b[i]))return false;return true;}
int main(){
 std::array<float,512> l{},r{},a{},b{},x{},y{};
 size_t blocks=0,recalls=0,faults=0;
 for(float sr:{44100.f,48000.f,96000.f})for(size_t n:{1,63,512})for(int scene=0;scene<5;++scene){
  auto rack=std::make_unique<Rack>(),copy=std::make_unique<Rack>();check(rack->prepare(sr)&&copy->prepare(sr));auto id=rack->add(Fx::Degrade);check(id);
  rack_degrade_dsp::Degrade d(sr);
  if(scene){float v=(scene-1)/3.f;check(rack->set(id,2,v)&&rack->set(id,1,1.f)&&rack->set(id,5,.65f));d.setParameter(2,v);d.setParameter(1,1.f);d.setParameter(5,.65f);}
  check(copy->restore(rack->snapshot()));auto cid=copy->at(0);auto ls=std::span(l).first(n),rs=std::span(r).first(n),as=std::span(a).first(n),bs=std::span(b).first(n),xs=std::span(x).first(n),ys=std::span(y).first(n);
  for(size_t block=0;block<256;++block){for(size_t k=0;k<n;++k){float t=float(block*n+k);l[k]=block<192?.2f*std::sin(t*.037f):0.f;r[k]=block<192?.12f*std::cos(t*.043f):0.f;}
   bool skip=block%17==5;check(rack->bypass(id,skip)&&copy->bypass(cid,skip));std::copy(ls.begin(),ls.end(),xs.begin());std::copy(rs.begin(),rs.end(),ys.begin());
   if(!skip){const float* in[]={x.data(),y.data()};float* out[]={x.data(),y.data()};d.processReplacing(in,out,int(n));}
   check(rack->render(ls,rs,as,bs)==Render::ok&&exact(as,xs)&&exact(bs,ys));++blocks;
   check(copy->render(ls,rs,as,bs)==Render::ok&&exact(as,xs)&&exact(bs,ys));++recalls;
  }
 }
 for(float level:{1.e7f,-1.e7f,std::numeric_limits<float>::max(),-std::numeric_limits<float>::max()})for(bool left:{false,true}){
  auto rack=std::make_unique<Rack>();check(rack->prepare(48000));auto id=rack->add(Fx::Degrade);check(id&&rack->set(id,1,1.f)&&rack->set(id,2,.5f));l.fill(left?level:0.f);r.fill(left?0.f:level);
  check(rack->render(l,r,a,b)==Render::numericalFault);for(size_t i=0;i<a.size();++i)check(a[i]==0&&b[i]==0);
  l.fill(0);r.fill(0);check(rack->render(l,r,a,b)==Render::numericalFault);rack->reset();check(rack->render(l,r,a,b)==Render::ok&&a==l&&b==r);++faults;
 }
 std::cout<<blocks<<" bit-exact corrected-kernel integration blocks; "<<recalls<<" bit-exact recall blocks; "<<faults<<" invalid conversion fault/reset probes PASS\n";
}
