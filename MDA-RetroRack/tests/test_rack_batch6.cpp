#include "../src/RackPilot.hpp"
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
 size_t blocks=0,recalls=0,rollback=0,resets=0;
 for(float sr:{44100.f,48000.f,96000.f})for(size_t n:{63,128,512})for(int scene=0;scene<6;++scene)for(bool swapped:{false,true}){
  auto rack=std::make_unique<Rack>(),copy=std::make_unique<Rack>();check(rack->prepare(sr)&&copy->prepare(sr));auto t=rack->add(Fx::Tracker),v=rack->add(Fx::Vocoder);check(t&&v);
  rack_tracker_dsp::Tracker tr(sr);rack_vocoder_dsp::Vocoder vo(sr);
  auto st=[&](size_t k,float p){check(rack->set(t,k,p));tr.setParameter(int(k),p);};auto sv=[&](size_t k,float p){check(rack->set(v,k,p));vo.setParameter(int(k),p);};
  if(scene){st(0,float(scene-1)*.25f);st(7,.5f);sv(7,scene%2?.2f:.8f);sv(0,scene%2?.8f:.2f);}
  check(rack->move(v,swapped?0:1));auto state=rack->snapshot();check(copy->restore(state));auto ct=copy->at(swapped?1:0),cv=copy->at(swapped?0:1);
  check(!rack->set(t,8,0)&&!rack->set(v,8,0));
  auto ls=std::span(l).first(n),rs=std::span(r).first(n),as=std::span(a).first(n),bs=std::span(b).first(n),xs=std::span(x).first(n),ys=std::span(y).first(n);
  for(int j=0;j<64;++j){
   if(j==12||j==28||j==44){float p=j==28?.1f:.9f;sv(7,p);check(copy->set(cv,7,p));sv(0,1-p);check(copy->set(cv,0,1-p));st(6,.2f+.1f*(j%3));check(copy->set(ct,6,.2f+.1f*(j%3)));}
   for(size_t k=0;k<n;++k){float i=float(j*n+k);l[k]=j<48?.22f*std::sin(i*.027f):0.f;r[k]=j<48?.14f*std::cos(i*.071f):0.f;}
   bool skip=j%11==3;check(rack->bypass(v,skip)&&copy->bypass(cv,skip));x=l;y=r;
   if(swapped&&!skip){direct(vo,xs,ys);}direct(tr,xs,ys);if(!swapped&&!skip){direct(vo,xs,ys);}
   check(rack->render(ls,rs,as,bs)==Render::ok&&exact(as,xs)&&exact(bs,ys));++blocks;
   check(copy->render(ls,rs,as,bs)==Render::ok&&exact(as,xs)&&exact(bs,ys));++recalls;
   if(j==20){auto bad=copy->snapshot();bad.slots[0].values[12]=.1f;check(!copy->restore(bad));++rollback;}
  }
  state=rack->snapshot();rack->reset();check(copy->restore(state));check(rack->render(ls,rs,as,bs)==Render::ok&&copy->render(ls,rs,xs,ys)==Render::ok&&exact(as,xs)&&exact(bs,ys));++resets;
 }
 std::cout<<blocks<<" exact direct blocks; "<<recalls<<" exact recall blocks; "<<rollback<<" rollback probes; "<<resets<<" reset comparisons PASS\n";
}
