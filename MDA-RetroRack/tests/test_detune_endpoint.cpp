#include "../src/RackPilot.hpp"
#include <bit>
#include <cstdlib>
#include <iostream>
using namespace mda_rack;
#define check(v) do {if(!(v)){std::cerr<<"failed line "<<__LINE__<<"\n";std::abort();}} while(false)
// Independent per-sample circular-read oracle. Keep physical storage at 4096
// even after shortening the logical buffer, matching defined legacy reads.
struct Oracle : batch5_dsp::Detune {
 using batch5_dsp::Detune::Detune;
 int endpoints=0;
 std::array<float,2> step(float a,float b){
  int mask=buflen-1,half=buflen/2;pos0=(pos0-1)&mask;buf[pos0]=wet*(a+b);
  auto read=[&](float& pos,float advance){pos-=advance;if(pos<0)pos+=float(buflen);int idx=int(pos);check(idx>=0&&idx<=4096);float frac=pos-float(idx);if(idx==4096)++endpoints;
   float x=buf[idx%4096];int next=(idx+1)&mask;x+=frac*(buf[next]-x);int j=(next+half)&mask;float y=buf[j];j=(j+1)&mask;y+=frac*(buf[j]-y);return y+win[(next-pos0)&mask]*(x-y);};
  float x=dry*a,y=dry*b;x+=read(pos1,dpos1);y+=read(pos2,dpos2);return {x,y};
 }
};
int main(){
 constexpr size_t n=512;std::array<float,n> l{},r{},a{},b{};int endpoints=0,blocks=0;
 for(float sr:{44100.f,48000.f,96000.f})for(float setting:{.0071f,.2f,.8f,0.f}){
  Rack rack;check(rack.prepare(sr));auto id=rack.add(Fx::Detune);check(id);auto o=std::make_unique<Oracle>(sr);
  auto set=[&](int k,float v){check(rack.set(id,k,v));o->setParameter(k,v);};set(0,setting);set(3,1.f);
  for(int j=0;j<64;++j){if(j==24)set(3,0.f);if(j==40)set(3,1.f);
   for(size_t k=0;k<n;++k){float t=float(j*n+k);l[k]=.13f*std::sin(t*.031f);r[k]=.08f*std::cos(t*.043f);}
   if(rack.render(l,r,a,b)!=Render::ok){std::cerr<<"fault "<<sr<<" "<<setting<<" "<<j<<"\n";std::abort();}for(size_t k=0;k<n;++k){auto q=o->step(l[k],r[k]);if(std::bit_cast<uint32_t>(a[k])!=std::bit_cast<uint32_t>(q[0])||std::bit_cast<uint32_t>(b[k])!=std::bit_cast<uint32_t>(q[1])){std::cerr<<sr<<" "<<setting<<" "<<j<<" "<<k<<" "<<a[k]<<" "<<q[0]<<" "<<b[k]<<" "<<q[1]<<"\n";std::abort();}}++blocks;
  }endpoints+=o->endpoints;
 }
 check(endpoints>0);std::cout<<blocks<<" exact oracle blocks; "<<endpoints<<" endpoint reads; dynamic buffer changes PASS\n";
}
