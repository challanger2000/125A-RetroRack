#include "../src/RackPilot.hpp"
#include <bit>
#include <cstdlib>
#include <iostream>
using namespace mda_rack;
void check(bool v){if(!v)std::abort();}
constexpr size_t n=512;
using Buffer=std::array<float,n>;
bool exact(const Buffer& a,const Buffer& b){for(size_t i=0;i<n;++i)if(std::bit_cast<uint32_t>(a[i])!=std::bit_cast<uint32_t>(b[i]))return false;return true;}
template<class D> void direct(D& d,Buffer& l,Buffer& r){const float* in[]={l.data(),r.data()};float* out[]={l.data(),r.data()};d.processReplacing(in,out,int(n));}
// Independent original scalar phase timeline (SA22).
void direct(batch3_dsp::Stereo& d,Buffer& l,Buffer& r){for(size_t i=0;i<n;++i){const float* in[]{l.data()+i,r.data()+i};float* out[]{l.data()+i,r.data()+i};d.processReplacing(in,out,1);}}
int main(){
 Buffer l{},r{},a{},b{},x{},y{};
 int chain=0,recall=0,rollback=0,reset=0;
 for(float sr:{44100.f,48000.f,96000.f})for(int scene=0;scene<5;++scene)for(bool swapped:{false,true}){
  Rack rack,copy;check(rack.prepare(sr)&&copy.prepare(sr));auto sub=rack.add(Fx::SubSynth),st=rack.add(Fx::Stereo);check(sub&&st);
  rack_subsynth_dsp::SubSynth u(sr);batch3_dsp::Stereo v(sr);
  if(scene){float mode=(scene-1)*.3f;check(rack.set(sub,0,mode)&&rack.set(sub,5,.9f)&&rack.set(st,3,.75f)&&rack.set(st,4,.9f));u.setParameter(0,mode);u.setParameter(5,.9f);v.setParameter(3,.75f);v.setParameter(4,.9f);}
  check(rack.move(st,swapped?0:1));auto state=rack.snapshot();check(copy.restore(state));
  check(!rack.set(sub,6,.2f)&&!rack.set(st,5,.2f));
  for(int block=0;block<24;++block){
   for(size_t k=0;k<n;++k){const auto i=float(block*n+k);l[k]=block<16?.16f*std::sin(i*.017f):0.f;r[k]=block<16?.11f*std::cos(i*.043f):0.f;}
   bool skip=block%7==3;check(rack.bypass(st,skip)&&copy.bypass(copy.at(swapped?0:1),skip));x=l;y=r;
   if(swapped&&!skip){direct(v,x,y);}direct(u,x,y);if(!swapped&&!skip){direct(v,x,y);}
   check(rack.render(l,r,a,b)==Render::ok&&exact(a,x)&&exact(b,y));++chain;
   check(copy.render(l,r,a,b)==Render::ok&&exact(a,x)&&exact(b,y));++recall;
   if(block==10){auto bad=copy.snapshot();bad.slots[swapped?0:1].values[9]=.1f;check(!copy.restore(bad));++rollback;}
  }
  check(rack.restore(state)&&copy.restore(state));rack.reset();l.fill(.05f);r.fill(-.02f);check(rack.render(l,r,a,b)==Render::ok&&copy.render(l,r,x,y)==Render::ok&&exact(a,x)&&exact(b,y));++reset;
 }
 // An extreme finite sum overflows in Stereo; reject and latch, then reset.
 Rack fault;check(fault.prepare(48000)&&fault.add(Fx::Stereo));l.fill(std::numeric_limits<float>::max());r=l;
 check(fault.render(l,r,a,b)==Render::numericalFault&&a[0]==0&&b[n-1]==0);l.fill(0);r.fill(0);check(fault.render(l,r,a,b)==Render::numericalFault);fault.reset();check(fault.render(l,r,a,b)==Render::ok&&a==l&&b==r);
 std::cout<<chain<<" exact direct chain blocks; "<<recall<<" exact recalled blocks; "<<rollback<<" invalid state probes; "<<reset<<" reset comparisons; finite-overflow latch/reset PASS\n";
}
