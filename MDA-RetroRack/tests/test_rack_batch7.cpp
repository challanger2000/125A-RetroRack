#include "../src/RackPilot.hpp"
#include "ComboStereoOracle.hpp"
#include <bit>
#include <cstdlib>
#include <iostream>
using namespace mda_rack;
#define check(v) do {if(!(v)){std::cerr<<"failed line "<<__LINE__<<"\n";std::abort();}} while(false)
using Buffer=std::array<float,512>;
bool exact(std::span<const float> a,std::span<const float> b){for(size_t i=0;i<a.size();++i)if(std::bit_cast<uint32_t>(a[i])!=std::bit_cast<uint32_t>(b[i]))return false;return true;}
template<class D> void direct(D& d,std::span<float> l,std::span<float> r){const float* in[]={l.data(),r.data()};float* out[]={l.data(),r.data()};d.processReplacing(in,out,int(l.size()));}
int main(){
 Buffer l{},r{},a{},b{},x{},y{};
 size_t blocks=0,recalls=0,rollbacks=0,resets=0;
 constexpr std::array fx{Fx::Combo,Fx::Leslie,Fx::Shepard,Fx::Dither};
 for(float sr:{44100.f,48000.f,96000.f})for(size_t n:{63,512})for(int scene=0;scene<8;++scene){
  std::array<int,4> order{0,1,2,3};do{
   auto rack=std::make_unique<Rack>(),copy=std::make_unique<Rack>();check(rack->prepare(sr)&&copy->prepare(sr));std::array<Id,4> id{};for(size_t k=0;k<4;++k){id[k]=rack->add(fx[k]);check(id[k]);}
   for(size_t k=0;k<4;++k)check(rack->move(id[order[k]],k));
   ComboStereoOracle co(sr);rack_checked_buffer_dsp::Leslie le(sr);batch7_dsp::Shepard sh(sr);batch7_dsp::Dither di(sr);
   auto set=[&](size_t k,int p,float v){check(rack->set(id[k],p,v));switch(k){case 0:co.setParameter(p,v);break;case 1:le.setParameter(p,v);break;case 2:sh.setParameter(p,v);break;case 3:di.setParameter(p,v);break;}};
   if(scene){set(0,0,float(scene-1)/6);set(0,4,scene%2?.8f:.2f);set(0,1,scene%2?.35f:.8f);set(1,0,float(scene%3)*.4f);set(1,4,1.f);set(1,8,1.f);set(2,0,float(scene%3)*.5f);set(2,1,scene%2?.5f:.85f);set(3,0,float(scene-1)/6);set(3,1,float(scene%4)/3);}
   auto state=rack->snapshot();check(copy->restore(state));std::array<Id,4> cid{};for(size_t k=0;k<4;++k)cid[order[k]]=copy->at(k);
   auto ls=std::span(l).first(n),rs=std::span(r).first(n),as=std::span(a).first(n),bs=std::span(b).first(n),xs=std::span(x).first(n),ys=std::span(y).first(n);
   for(int j=0;j<20;++j){
    if(j==6){set(1,7,.6f);check(copy->set(cid[1],7,.6f));set(3,2,.8f);check(copy->set(cid[3],2,.8f));}
    for(size_t k=0;k<n;++k){float i=float(j*n+k);l[k]=j<16?.08f*std::sin(i*.027f):0.f;r[k]=j<16?.06f*std::cos(i*.071f):0.f;}
    bool skip=j%9==3;check(rack->bypass(id[2],skip)&&copy->bypass(cid[2],skip));x=l;y=r;
    for(int k:order)switch(k){case 0:direct(co,xs,ys);break;case 1:direct(le,xs,ys);break;case 2:if(!skip)direct(sh,xs,ys);break;case 3:direct(di,xs,ys);break;}
    check(rack->render(ls,rs,as,bs)==Render::ok&&exact(as,xs)&&exact(bs,ys));++blocks;
    check(copy->render(ls,rs,as,bs)==Render::ok&&exact(as,xs)&&exact(bs,ys));++recalls;
    if(j==10){auto bad=copy->snapshot();bad.slots[0].values[12]=.1f;check(!copy->restore(bad));++rollbacks;}
   }
   state=rack->snapshot();rack->reset();check(copy->restore(state));check(rack->render(ls,rs,as,bs)==Render::ok&&copy->render(ls,rs,xs,ys)==Render::ok&&exact(as,xs)&&exact(bs,ys));++resets;
  }while(std::next_permutation(order.begin(),order.end()));
 }
 // The defined quantizer boundary is preserved; out-of-range conversion becomes a rack fault.
 using D=rack_dither_dsp::Dither;check(D::quantize(-2147483648.f,1.f)==-2147483648.f);check(std::isfinite(D::quantize(std::nextafter(2147483648.f,0.f),1.f)));check(std::isnan(D::quantize(2147483648.f,1.f)));check(std::isnan(D::quantize(std::nextafter(-2147483648.f,-INFINITY),1.f)));
 Rack fault;check(fault.prepare(48000));auto id=fault.add(Fx::Dither);check(id&&fault.set(id,0,1.f));l.fill(512.f);r.fill(-512.f);check(fault.render(l,r,a,b)==Render::numericalFault&&a[0]==0&&b.back()==0);l.fill(0);r.fill(0);check(fault.render(l,r,a,b)==Render::numericalFault);fault.reset();check(fault.render(l,r,a,b)==Render::ok);
 std::cout<<blocks<<" exact mixed-kernel integration blocks; "<<recalls<<" exact recall blocks; "<<rollbacks<<" rollback probes; "<<resets<<" reset comparisons; Dither conversion guard PASS\n";
}
