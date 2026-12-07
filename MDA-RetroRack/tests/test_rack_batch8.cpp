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
 Buffer l{},r{},a{},b{},x{},y{};size_t blocks=0,recalls=0,rollbacks=0,resets=0,tones=0;
 for(float sr:{44100.f,48000.f,96000.f})for(size_t n:{63,512})for(int scene=0;scene<6;++scene)for(bool swapped:{false,true}){
  auto rack=std::make_unique<Rack>(),copy=std::make_unique<Rack>();check(rack->prepare(sr)&&copy->prepare(sr));auto v=rack->add(Fx::VocInput),t=rack->add(Fx::TalkBox);check(v&&t);
  rack_vocinput_dsp::VocInput vi(sr);batch8_dsp::TalkBox tb(sr);
  auto sv=[&](int k,float p){check(rack->set(v,k,p));vi.setParameter(k,p);};auto st=[&](int k,float p){check(rack->set(t,k,p));tb.setParameter(k,p);};
  if(scene==1){sv(1,.75f);}if(scene==2){sv(1,.8f);sv(0,.5f);sv(1,.3f);}if(scene==3){sv(0,.5f);sv(1,.3f);}if(scene==4){sv(1,.2f);sv(0,.9f);sv(1,.6f);}if(scene==5){sv(0,.9f);sv(1,.6f);}
  if(scene){st(0,.9f);st(1,.1f);st(2,scene%2?.8f:0.f);st(3,scene%2?1.f:.25f);}
  check(rack->move(t,swapped?0:1));auto state=rack->snapshot();check(copy->restore(state));auto cv=copy->at(swapped?1:0),ct=copy->at(swapped?0:1);
  auto ls=std::span(l).first(n),rs=std::span(r).first(n),as=std::span(a).first(n),bs=std::span(b).first(n),xs=std::span(x).first(n),ys=std::span(y).first(n);
  for(int j=0;j<96;++j){if(j==45){sv(2,.5f);check(copy->set(cv,2,.5f));st(3,.8f);check(copy->set(ct,3,.8f));}
   for(size_t k=0;k<n;++k){float i=float(j*n+k);l[k]=j<80?.12f*std::sin(i*.027f):0.f;r[k]=j<80?.1f*std::cos(i*.071f):0.f;}
   x=l;y=r;if(swapped){direct(tb,xs,ys);}direct(vi,xs,ys);if(!swapped){direct(tb,xs,ys);}
   check(rack->render(ls,rs,as,bs)==Render::ok&&exact(as,xs)&&exact(bs,ys));++blocks;
   check(copy->render(ls,rs,as,bs)==Render::ok&&exact(as,xs)&&exact(bs,ys));++recalls;
   if(j==20){auto bad=copy->snapshot();bad.slots[swapped?1:0].seed=2.f;check(!copy->restore(bad));bad=copy->snapshot();bad.slots[swapped?0:1].seed=.5f;check(!copy->restore(bad));++rollbacks;}
  }
  state=rack->snapshot();rack->reset();check(copy->restore(state));check(rack->render(ls,rs,as,bs)==Render::ok&&copy->render(ls,rs,xs,ys)==Render::ok&&exact(as,xs)&&exact(bs,ys));++resets;
 }
 // All nine generator modes, including long enough to cross the original sweep/impulse delay.
 for(float sr:{44100.f,48000.f,96000.f})for(int mode=0;mode<9;++mode){
  auto rack=std::make_unique<Rack>();check(rack->prepare(sr));auto id=rack->add(Fx::TestTone);check(id);tone_dsp::TestTone ref(sr);
  for(auto [k,v]:{std::pair{0,(float(mode)+.25f)/8.9f},std::pair{1,.4f},std::pair{3,.1f},std::pair{4,.8f},std::pair{5,0.f},std::pair{6,.25f}}){check(rack->set(id,k,v));ref.setParameter(k,v);}
  for(int j=0;j<int(sr*4/512)+1;++j){l.fill(.01f);r.fill(-.01f);x=l;y=r;direct(ref,x,y);check(rack->render(l,r,a,b)==Render::ok&&exact(a,x)&&exact(b,y));++tones;}
 }
 std::cout<<blocks<<" exact direct blocks; "<<recalls<<" exact recall blocks; "<<rollbacks<<" rollback pairs; "<<resets<<" reset comparisons; "<<tones<<" TestTone long-mode blocks PASS\n";
}
