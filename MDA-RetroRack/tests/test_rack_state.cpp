#include "../src/RackPilot.hpp"
#include <cstdlib>
#include <iostream>
using namespace mda_rack;
void check(bool v){if(!v)std::abort();}
bool equal(const RackState& a,const RackState& b){if(a.version!=b.version||a.count!=b.count)return false;for(size_t j=0;j<a.count;++j){const auto& x=a.slots[j];const auto& y=b.slots[j];if(x.type!=y.type||x.bypass!=y.bypass||x.values!=y.values||x.edited!=y.edited)return false;}return true;}
int main(){
 constexpr size_t n=512;std::array<float,n> l{},r{},a{},b{},x{},y{};
 for(size_t j=0;j<n;++j){l[j]=.5f*std::sin(float(j)*.19f);r[j]=.4f*std::cos(float(j)*.07f);}
 int cases=0;
 for(float sr:{44100.f,48000.f,96000.f})for(int edited=0;edited<2;++edited)for(int bypass=0;bypass<2;++bypass){
  Rack src,dst;check(src.prepare(sr)&&dst.prepare(sr));auto lim=src.add(Fx::Limiter),ring=src.add(Fx::RingMod),im=src.add(Fx::Image);
  if(edited)check(src.set(lim,0,.60f)); // Equal-value setter changes special constructor coefficient.
  check(src.set(ring,0,.33f)&&src.set(im,2,.61f)&&src.move(im,0)&&src.bypass(ring,bypass));
  auto state=src.snapshot();auto old=dst.add(Fx::Transient);check(dst.render(l,r,a,b)==Render::ok);
  check(dst.restore(state)&&equal(state,dst.snapshot())&&!dst.set(old,0,.4f));
  for(int j=0;j<4;++j){check(src.render(l,r,a,b)==Render::ok&&dst.render(l,r,x,y)==Render::ok&&a==x&&b==y);++cases;}
  // Rejected state must leave both graph and existing DSP history intact.
  for(int mutation=0;mutation<7;++mutation){auto bad=state;switch(mutation){case 0:bad.version=2;break;case 1:bad.count=33;break;case 2:bad.slots[2].type=static_cast<Fx>(99);break;case 3:bad.slots[2].values[0]=std::nanf("");break;case 4:bad.slots[2].values[0]=1.01f;break;case 5:bad.slots[1].values[5]=.5f;break;case 6:bad.slots[2].edited=false;bad.slots[2].values[0]=.2f;break;}
   check(!dst.restore(bad)&&equal(dst.snapshot(),state));check(src.render(l,r,a,b)==Render::ok&&dst.render(l,r,x,y)==Render::ok&&a==x&&b==y);
  }
  RackState empty;check(dst.restore(empty)&&dst.size()==0&&dst.render(l,r,x,y)==Render::ok&&x==l&&y==r);
 }
 // Verify touched vs untouched limiter defaults remain detectably distinct.
 Rack untouched,touched,recall;check(untouched.prepare(48000)&&touched.prepare(48000)&&recall.prepare(48000));auto u=untouched.add(Fx::Limiter),t=touched.add(Fx::Limiter);check(u&&t&&touched.set(t,0,.60f));
 check(untouched.render(l,r,a,b)==Render::ok&&touched.render(l,r,x,y)==Render::ok&&a!=x);
 check(recall.restore(untouched.snapshot())&&recall.render(l,r,x,y)==Render::ok&&a==x);
 std::cout<<cases<<" exact recall blocks; 84 invalid-state rollback blocks; empty recall and constructor/edited distinction PASS\n";
}
