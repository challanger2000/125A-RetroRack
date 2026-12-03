#include "../src/RackPilot.hpp"
#include <cstdlib>
#include <iostream>
#include <numeric>
#include <vector>
using namespace mda_rack;
void check(bool v){if(!v)std::abort();}
constexpr std::array types{Fx::Overdrive,Fx::RingMod,Fx::Envelope,Fx::Transient,Fx::Image,Fx::Limiter};
int main(){
 constexpr size_t n=128;
 std::array<float,n> l{},r{},a{},b{},x{},y{};
 for(size_t k=0;k<n;++k){l[k]=.05f*std::sin(float(k)*.17f);r[k]=.03f*std::cos(float(k)*.11f);}
 int cases=0;
 for(float sr:{44100.f,48000.f,96000.f}){
  std::array<int,6> perm{0,1,2,3,4,5};
  do{Rack rack;check(rack.prepare(sr));std::array<Id,6> ids{};for(size_t j=0;j<6;++j)ids[j]=rack.add(types[j]);
   x=l;y=r;
   for(size_t j=0;j<6;++j){auto k=perm[j];check(rack.move(ids[k],j));mda_pilot::Kernel ref(static_cast<mda_pilot::Fx>(types[k]));check(ref.prepare(sr));check(rack.set(ids[k],0,.65f)&&ref.set(0,.65f));check(ref.process(x,y,x,y));}
   for(size_t j=0;j<6;++j)check(rack.at(j)==ids[perm[j]]);
   check(rack.render(l,r,a,b)==Render::ok&&a==x&&b==y);++cases;
  }while(std::next_permutation(perm.begin(),perm.end()));
 }
 std::cout<<"Six actual DSP kernels, chain permutations: "<<cases<<" exact stereo comparisons\n";
 Rack rack;check(rack.prepare(48000));auto id=rack.add(Fx::RingMod),id2=rack.add(Fx::RingMod);check(id&&id2&&id!=id2);
 mda_pilot::Kernel u(mda_pilot::Fx::RingMod),v(mda_pilot::Fx::RingMod);check(u.prepare(48000)&&v.prepare(48000));
 check(rack.set(id,0,.2f)&&u.set(0,.2f));check(rack.set(id2,0,.7f)&&v.set(0,.7f));
 for(int block=0;block<40;++block){bool swapped=block%3==0,skip=block%5==0;check(rack.move(id,swapped?1:0)&&rack.bypass(id2,skip));x=l;y=r;
  if(swapped&&!skip){check(v.process(x,y,x,y));}check(u.process(x,y,x,y));if(!swapped&&!skip){check(v.process(x,y,x,y));}
  a=l;b=r;check(rack.render(a,b,a,b)==Render::ok&&a==x&&b==y);
 }
 check(rack.remove(id)&&!rack.set(id,0,.1f)&&!rack.bypass(id,true)&&!rack.move(id,0));auto fresh=rack.add(Fx::Image);check(fresh&&fresh!=id&&!rack.remove(id));
 check(!rack.prepare(0)&&rack.size()==2);check(!rack.set(fresh,999,0)&&!rack.set(fresh,0,std::nanf("")));
 while(rack.size()<Rack::capacity){check(rack.add(Fx::Overdrive)!=0);}check(!rack.add(Fx::Image));check(!rack.add(static_cast<Fx>(99)));
 std::cout<<"40 live reorder/bypass/in-place blocks, independent same-type state, stale IDs and capacity PASS\n";
 Rack dry;check(dry.prepare(44100));check(dry.render(l,r,a,b)==Render::ok&&a==l&&b==r);
 a=l;b=r;check(dry.render(a,b,b,a)==Render::ok&&a==r&&b==l);a.fill(7.f);check(dry.render(l,r,a,a)==Render::invalidBlock&&a[0]==7.f);
 check(dry.render(l,r,std::span(a).first(3),b)==Render::invalidBlock&&a[0]==7.f);
 // Finite overload is not a numerical error or limiter.
 l.fill(2.f);r.fill(-3.f);check(dry.render(l,r,a,b)==Render::ok&&a==l&&b==r&&dry.lastPeak()==3.f);
 l[0]=std::numeric_limits<float>::quiet_NaN();check(dry.render(l,r,a,b)==Render::numericalFault&&a[0]==0&&b[n-1]==0);l.fill(.01f);check(dry.render(l,r,a,b)==Render::numericalFault&&a[n-1]==0);dry.reset();check(dry.render(l,r,a,b)==Render::ok&&a==l);
 auto env=dry.add(Fx::Envelope);check(env);l.fill(std::numeric_limits<float>::max());r=l;check(dry.render(l,r,a,b)==Render::numericalFault&&a[0]==0&&b[n-1]==0);
 std::cout<<"Dry/crossed buffers, invalid block, finite overload and NaN/internal overflow containment PASS\n";
}
