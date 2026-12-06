#include "../src/RackPilot.hpp"
#include <bit>
#include <cstdlib>
#include <iostream>
using namespace mda_rack;
void check(bool v){if(!v)std::abort();}
using Buffer=std::array<float,8192>;
bool exact(std::span<const float> a,std::span<const float> b){for(size_t i=0;i<a.size();++i)if(std::bit_cast<uint32_t>(a[i])!=std::bit_cast<uint32_t>(b[i]))return false;return true;}
int main(){
 Buffer l{},r{},a{},b{},x{},y{};
 size_t blocks=0,tail=0,recall=0;
 for(float sr:{44100.f,48000.f,96000.f})for(size_t n:{512,8192})for(int scene=0;scene<3;++scene){
  Rack rack,copy;check(rack.prepare(sr)&&copy.prepare(sr));auto id=rack.add(Fx::DubDelay);check(id);
  rack_dub_delay_dsp::DubDelay d(sr);
  auto set=[&](size_t p,float v){check(rack.set(id,p,v));d.setParameter(int(p),v);};
  if(scene==1){set(0,1.f);set(3,1.f);set(4,1.f);set(5,1.f);}
  if(scene==2){set(0,.15f);set(1,.95f);set(3,.8f);set(5,.8f);}
  check(copy.restore(rack.snapshot())&&!rack.set(id,7,.2f));
  auto cid=copy.at(0);auto ls=std::span(l).first(n),rs=std::span(r).first(n),as=std::span(a).first(n),bs=std::span(b).first(n),xs=std::span(x).first(n),ys=std::span(y).first(n);
  for(size_t off=0;off<786432;off+=n){
   if(scene==2&&(off==65536||off==131072||off==262144)){float v=off==65536?1.f:off==131072?0.f:.5f;set(0,v);check(copy.set(cid,0,v));}
   for(size_t k=0;k<n;++k){const auto i=float(off+k);bool active=off+k>=393216&&off+k<409600; l[k]=active?.2f*std::sin(i*.027f):0.f;r[k]=active?.1f*std::cos(i*.034f):0.f;}
   bool skip=(off/n)%31==17;check(rack.bypass(id,skip)&&copy.bypass(cid,skip));
   std::copy(ls.begin(),ls.end(),xs.begin());std::copy(rs.begin(),rs.end(),ys.begin());
   if(!skip){const float* in[]={x.data(),y.data()};float* out[]={x.data(),y.data()};d.processReplacing(in,out,int(n));}
   check(rack.render(ls,rs,as,bs)==Render::ok&&exact(as,xs)&&exact(bs,ys));++blocks;
   check(copy.render(ls,rs,as,bs)==Render::ok&&exact(as,xs)&&exact(bs,ys));++recall;
   if(off>=409600&&rack.lastPeak()>1.e-7f)++tail;
  }
  auto state=rack.snapshot();rack.reset();check(rack.prepare(sr)&&copy.restore(state));
  ls[0]=.2f;rs[0]=.1f;check(rack.render(ls,rs,as,bs)==Render::ok&&copy.render(ls,rs,xs,ys)==Render::ok&&exact(as,xs)&&exact(bs,ys));
 }
 check(tail>0);
 std::cout<<blocks<<" exact corrected-kernel integration blocks; "<<recall<<" exact recall blocks; "<<tail<<" nonzero tail blocks; reset PASS\n";
}
