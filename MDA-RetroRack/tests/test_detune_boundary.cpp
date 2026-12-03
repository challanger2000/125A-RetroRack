#include "../src/RackPilot.hpp"
#include <cstdlib>
#include <iostream>
using namespace mda_rack;
void check(bool v){if(!v)std::abort();}
int main(){
 auto model=std::make_unique<batch5_dsp::Detune>(48000.f);model->setParameter(0,.0071f);model->setParameter(3,1.f);
 float a=0,b=0;int first=-1;for(int k=0;k<8192;++k){a-=model->dpos1;if(a<0)a+=4096.f;b-=model->dpos2;if(b<0)b+=4096.f;if(a>=4096||b>=4096){first=k;break;}}
 check(first==4095);
 Rack rack;check(rack.prepare(48000));auto id=rack.add(Fx::Detune);check(id&&rack.set(id,0,.0071f)&&rack.set(id,3,1.f));
 std::array<float,4096> l{},r{},x{},y{};l.fill(.1f);r.fill(-.05f);
 check(rack.render(l,r,x,y)==Render::ok&&std::all_of(x.begin(),x.end(),[](float v){return std::isfinite(v);})&&std::all_of(y.begin(),y.end(),[](float v){return std::isfinite(v);}));
 check(rack.render(l,r,x,y)==Render::ok&&std::all_of(x.begin(),x.end(),[](float v){return std::isfinite(v);})&&std::all_of(y.begin(),y.end(),[](float v){return std::isfinite(v);}));
 check(rack.set(id,0,0));rack.reset();check(rack.render(l,r,x,y)==Render::ok);
 std::cout<<"Detune legal control .0071, max buffer: original float position 4096 at frame "<<first<<"; circular endpoint correction, continued render and reset PASS\n";
}
