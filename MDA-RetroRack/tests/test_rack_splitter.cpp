#include "../src/RackPilot.hpp"
#include <bit>
#include <cstdlib>
#include <iostream>
using namespace mda_rack;
void check(bool v){if(!v)std::abort();}
constexpr size_t n=256;
using Buffer=std::array<float,n>;
bool exact(const Buffer& a,const Buffer& b){for(size_t i=0;i<n;++i)if(std::bit_cast<uint32_t>(a[i])!=std::bit_cast<uint32_t>(b[i]))return false;return true;}
void direct(batch3_dsp::Splitter& d,Buffer& l,Buffer& r){const float* in[]={l.data(),r.data()};float* out[]={l.data(),r.data()};d.processReplacing(in,out,int(n));}
int main(){
 Buffer l{},r{},a{},b{},x{},y{};
 int chain=0,recall=0,rollback=0,resumeDifference=0;
 for(float sr:{44100.f,48000.f,96000.f})for(float fmode:{.1f,.5f,.9f})for(float lmode:{.1f,.5f,.9f})for(int order=0;order<3;++order){
  Rack rack,copy;check(rack.prepare(sr)&&copy.prepare(sr));auto id=rack.add(Fx::Splitter);check(id);
  batch3_dsp::Splitter ref(sr),resumed(sr);
  const std::array<float,7> params{.6f,.55f,fmode,.85f,lmode,.3f,.6f};
  for(int j=0;j<7;++j){int k=order==0?j:order==1?6-j:(j*3)%7;check(rack.set(id,k,params[k]));ref.setParameter(k,params[k]);resumed.setParameter(k,params[k]);}
  // Original resume can recalculate pp and ll differently from incremental setters.
  resumed.resume();auto state=rack.snapshot();check(copy.restore(state));check(!rack.set(id,7,.2f));
  for(int block=0;block<8;++block){for(size_t k=0;k<n;++k){const auto i=float(block*n+k);l[k]=.4f*std::sin(i*.15f);r[k]=.3f*std::cos(i*.071f);}
   x=l;y=r;direct(ref,x,y);check(rack.render(l,r,a,b)==Render::ok&&exact(a,x)&&exact(b,y));++chain;
   check(copy.render(l,r,a,b)==Render::ok&&exact(a,x)&&exact(b,y));++recall;
   a=l;b=r;direct(resumed,a,b);if(!exact(a,x)||!exact(b,y))++resumeDifference;
   if(block==3){auto bad=copy.snapshot();bad.slots[0].values[9]=.1f;check(!copy.restore(bad));++rollback;}
  }
  rack.reset();check(copy.restore(state));check(rack.render(l,r,a,b)==Render::ok&&copy.render(l,r,x,y)==Render::ok&&exact(a,x)&&exact(b,y));
 }
 check(resumeDifference>0);
 std::cout<<chain<<" exact direct blocks; "<<recall<<" exact recall blocks; "<<rollback<<" rollback probes; "<<resumeDifference<<" blocks distinguish original resume from setter replay\n";
}
