#include "../src/RackPilot.hpp"
#include <cstdlib>
#include <iostream>
using namespace mda_rack;
void check(bool v){if(!v)std::abort();}
int main(){
 constexpr size_t n=512;std::array<float,n> l{},r{},a{},b{},x{},y{};
 for(size_t k=0;k<n;++k){l[k]=.13f*std::sin(float(k)*.17f);r[k]=.21f*std::cos(float(k)*.11f);}
 int cases=0,recalls=0;
 for(float sr:{44100.f,48000.f,96000.f})for(bool edit:{false,true})for(bool swapped:{false,true}){
  Rack rack,copy;check(rack.prepare(sr)&&copy.prepare(sr));auto de=rack.add(Fx::DeEss),pan=rack.add(Fx::RoundPan);check(de&&pan);
  rack_deess_dsp::DeEss d(sr);rack_roundpan_dsp::RoundPan p(sr);
  if(edit){check(rack.set(de,0,.3f)&&rack.set(de,2,.8f)&&rack.set(pan,0,.73f)&&rack.set(pan,1,.1f));d.setParameter(0,.3f);d.setParameter(2,.8f);p.setParameter(0,.73f);p.setParameter(1,.1f);}
  check(rack.move(pan,swapped?0:1));check(copy.restore(rack.snapshot()));
  for(int block=0;block<16;++block){bool bypass=block%3==2;check(rack.bypass(de,bypass)&&copy.bypass(copy.at(swapped?1:0),bypass));x=l;y=r;
   const float* in[]{x.data(),y.data()};float* out[]{x.data(),y.data()};
   if(swapped){p.processReplacing(in,out,n);}if(!bypass){d.processReplacing(in,out,n);}if(!swapped){p.processReplacing(in,out,n);}
   check(rack.render(l,r,a,b)==Render::ok&&a==x&&b==y);++cases;
   check(copy.render(l,r,a,b)==Render::ok&&a==x&&b==y);++recalls;
  }
  check(!rack.set(de,3,0)&&!rack.set(pan,2,0));
 }
 std::cout<<cases<<" exact direct chain blocks; "<<recalls<<" exact recall blocks\n";
}
