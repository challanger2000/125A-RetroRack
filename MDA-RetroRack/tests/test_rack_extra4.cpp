#include "../src/RackPilot.hpp"
#include <cstdlib>
#include <iostream>
using namespace mda_rack;
void check(bool v){if(!v)std::abort();}
constexpr size_t n=512;
using Buffer=std::array<float,n>;
template<class D> void direct(D& d,Buffer& l,Buffer& r){const float* in[]={l.data(),r.data()};float* out[]={l.data(),r.data()};d.processReplacing(in,out,int(n));}
int main(){
 Buffer l{},r{},a{},b{},x{},y{};
 for(size_t i=0;i<n;++i){l[i]=.08f*std::sin(float(i)*.21f);r[i]=.07f*std::cos(float(i)*.13f);}
 constexpr std::array fx{Fx::DeEss,Fx::RoundPan,Fx::Bandisto,Fx::Loudness};
 int cases=0,recalls=0;
 for(float sr:{44100.f,48000.f,96000.f})for(int scene=0;scene<3;++scene){
  std::array<int,4> order{0,1,2,3};do {
   Rack rack,copy;check(rack.prepare(sr)&&copy.prepare(sr));
   std::array<Id,4> id{};for(size_t i=0;i<4;++i){id[i]=rack.add(fx[i]);check(id[i]!=0);}
   for(size_t i=0;i<4;++i)check(rack.move(id[order[i]],i));
   rack_deess_dsp::DeEss de(sr);rack_roundpan_dsp::RoundPan pan(sr);extra_dsp::Bandisto band(sr);rack_loudness_dsp::Loudness loud(sr);
   if(scene==1){check(rack.set(id[0],2,.7f)&&rack.set(id[1],1,.8f)&&rack.set(id[2],9,1.f)&&rack.set(id[3],0,.6f));de.setParameter(2,.7f);pan.setParameter(1,.8f);band.setParameter(9,1.f);loud.setParameter(0,.6f);}
   if(scene==2){for(size_t i=0;i<10;++i){float v=.2f+float(i)*.06f;check(rack.set(id[2],i,v));band.setParameter(int(i),v);}check(rack.set(id[1],0,.3f)&&rack.set(id[1],1,.2f));pan.setParameter(0,.3f);pan.setParameter(1,.2f);}
   check(!rack.set(id[2],10,.5f)&&!rack.set(id[1],2,.5f));auto state=rack.snapshot();check(copy.restore(state));
   for(int block=0;block<4;++block){x=l;y=r;for(int f:order)switch(f){case 0:direct(de,x,y);break;case 1:direct(pan,x,y);break;case 2:direct(band,x,y);break;case 3:direct(loud,x,y);break;}
    check(rack.render(l,r,a,b)==Render::ok&&a==x&&b==y);++cases;
    check(copy.render(l,r,a,b)==Render::ok&&a==x&&b==y);++recalls;
   }
   auto bad=state;bad.slots[0].type=static_cast<Fx>(99);check(!copy.restore(bad));
   for(size_t j=0;j<4;++j)if(state.slots[j].type==Fx::RoundPan){bad=state;bad.slots[j].values[9]=.1f;check(!copy.restore(bad));}
   check(rack.render(l,r,a,b)==Render::ok&&copy.render(l,r,x,y)==Render::ok&&a==x&&b==y);
   rack.reset();check(copy.restore(state));check(rack.render(l,r,a,b)==Render::ok&&copy.render(l,r,x,y)==Render::ok&&a==x&&b==y);
  }while(std::next_permutation(order.begin(),order.end()));
 }
 // Mixed old/new chain, independent instances, reorder and bypass without state reset.
 Rack mixed;check(mixed.prepare(48000));auto old=mixed.add(Fx::RingMod),pan1=mixed.add(Fx::RoundPan),pan2=mixed.add(Fx::RoundPan);
 check(old&&pan1&&pan2&&mixed.set(pan1,0,.2f)&&mixed.set(pan2,0,.7f));
 mda_pilot::Kernel ring(mda_pilot::Fx::RingMod);check(ring.prepare(48000));rack_roundpan_dsp::RoundPan p1(48000),p2(48000);p1.setParameter(0,.2f);p2.setParameter(0,.7f);
 for(int block=0;block<40;++block){bool first=block%2==0,skip=block%3==0;check(mixed.move(old,first?0:2)&&mixed.bypass(pan2,skip));x=l;y=r;
  if(first){check(ring.process(x,y,x,y));}direct(p1,x,y);if(!skip)direct(p2,x,y);if(!first){check(ring.process(x,y,x,y));}
  a=l;b=r;check(mixed.render(a,b,a,b)==Render::ok&&a==x&&b==y);
 }
 std::cout<<cases<<" exact four-effect chain blocks; "<<recalls<<" exact recall blocks; rejected states, reset and 40 mixed chain blocks PASS\n";
}
