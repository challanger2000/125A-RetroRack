#include "../src/RackPilot.hpp"
#include "AmbienceTailOracle.hpp"
#include "MultiBandOracle.hpp"
#include <bit>
#include <cstdlib>
#include <iostream>
using namespace mda_rack;
void check(bool v){if(!v)std::abort();}
constexpr size_t n=512;
using Buffer=std::array<float,n>;
bool exact(const Buffer& a,const Buffer& b){for(size_t i=0;i<n;++i)if(std::bit_cast<uint32_t>(a[i])!=std::bit_cast<uint32_t>(b[i]))return false;return true;}
template<class D> void direct(D& d,Buffer& l,Buffer& r){const float* in[]={l.data(),r.data()};float* out[]={l.data(),r.data()};d.processReplacing(in,out,int(n));}
int main(){
 Buffer l{},r{},a{},b{},x{},y{};
 size_t blocks=0,recalls=0;
 constexpr std::array fx{Fx::MultiBand,Fx::Ambience,Fx::RePsycho,Fx::Detune};
 for(float sr:{44100.f,48000.f,96000.f})for(int scene=0;scene<3;++scene){
  std::array<int,4> order{0,1,2,3};do{
   Rack rack,copy;check(rack.prepare(sr)&&copy.prepare(sr));std::array<Id,4> ids{};for(size_t k=0;k<4;++k){ids[k]=rack.add(fx[k]);check(ids[k]);}for(size_t k=0;k<4;++k)check(rack.move(ids[order[k]],k));
   MultiBandOracle m(sr);AmbienceTailOracle v(sr);rack_repsycho_dsp::RePsycho p(sr);batch5_dsp::Detune d(sr);
   auto set=[&](size_t f,size_t k,float value){check(rack.set(ids[f],k,value));switch(f){case 0:m.setParameter(int(k),value);break;case 1:v.setParameter(int(k),value);break;case 2:p.setParameter(int(k),value);break;case 3:d.setParameter(int(k),value);break;}};
   if(scene){set(0,12,scene==1?.8f:.2f);set(0,11,.3f);set(1,0,.4f);set(1,3,.4f);set(2,6,scene==1?1.f:0.f);set(2,3,.05f);set(2,4,1.f);set(3,0,.8f);set(3,3,1.f);}
   auto state=rack.snapshot();check(copy.restore(state));check(!rack.set(ids[0],13,.2f)&&!rack.set(ids[2],7,.2f));
   for(int block=0;block<64;++block){for(size_t k=0;k<n;++k){const auto i=float(block*n+k);l[k]=block<40?.21f*std::sin(i*.047f):0.f;r[k]=block<40?.16f*std::cos(i*.071f):0.f;}
    if(block==0){l[0]=.6f;r[0]=.6f;}
    x=l;y=r;for(int f:order)switch(f){case 0:direct(m,x,y);break;case 1:direct(v,x,y);break;case 2:direct(p,x,y);break;case 3:direct(d,x,y);break;}
    check(rack.render(l,r,a,b)==Render::ok&&exact(a,x)&&exact(b,y));++blocks;
    check(copy.render(l,r,a,b)==Render::ok&&exact(a,x)&&exact(b,y));++recalls;
    if(block==30){auto bad=copy.snapshot();for(size_t k=0;k<4;++k)if(bad.slots[k].type==Fx::Detune)bad.slots[k].values[12]=.1f;check(!copy.restore(bad));}
   }
   rack.reset();check(copy.restore(state));check(rack.render(l,r,a,b)==Render::ok&&copy.render(l,r,x,y)==Render::ok&&exact(a,x)&&exact(b,y));
  }while(std::next_permutation(order.begin(),order.end()));
 }
 std::cout<<blocks<<" bit-exact mixed-kernel integration blocks; "<<recalls<<" recall blocks; rollback/reset PASS\n";
}
