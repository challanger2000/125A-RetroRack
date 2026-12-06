#include "../src/RackPilot.hpp"
#include <bit>
#include <cstdlib>
#include <iostream>
#include <source_location>
using namespace mda_rack;
void check(bool v,std::source_location loc=std::source_location::current()){if(!v){std::cerr<<"SPLITTER_RACK_FAIL line="<<loc.line()<<"\n";std::abort();}}
constexpr size_t n=256;
using Buffer=std::array<float,n>;
bool exact(const Buffer& a,const Buffer& b){for(size_t i=0;i<n;++i)if(std::bit_cast<uint32_t>(a[i])!=std::bit_cast<uint32_t>(b[i]))return false;return true;}
void direct(batch3_dsp::Splitter& d,Buffer& l,Buffer& r){const float* in[]={l.data(),r.data()};float* out[]={l.data(),r.data()};d.processReplacing(in,out,int(n));}
int main(){
 Buffer l{},r{},a{},b{},x{},y{};
 int chain=0,recall=0,rollback=0,resumeDifference=0;
 for(float sr:{44100.f,48000.f,88200.f,96000.f})for(float fmode:{.1f,.5f,.9f})for(float lmode:{.1f,.5f,.9f})for(int order=0;order<3;++order){
  Rack rack,copy;check(rack.prepare(sr)&&copy.prepare(sr));auto id=rack.add(Fx::Splitter);check(id);
  batch3_dsp::Splitter ref(sr),resumed(sr);
  const std::array<float,7> params{.6f,.55f,fmode,.85f,lmode,.3f,.6f};
  for(int j=0;j<7;++j){int k=order==0?j:order==1?6-j:(j*3)%7;check(rack.set(id,k,params[k]));ref.setParameter(k,params[k]);resumed.setParameter(k,params[k]);}
  // Original full resume is the intended mapping (SA12); calculate the
  // entire signal continuously so the historical callback tail loss (SA11)
  // cannot contaminate the reference. Incremental original remains a negative.
  resumed.resume();auto state=rack.snapshot();check(copy.restore(state));check(!rack.set(id,7,.2f));
  std::array<float,8*n> fullL{},fullR{},expectedL{},expectedR{};
  for(size_t i=0;i<fullL.size();++i){fullL[i]=.4f*std::sin(float(i)*.15f);fullR[i]=.3f*std::cos(float(i)*.071f);}
  const float* originalIn[]{fullL.data(),fullR.data()};float* originalOut[]{expectedL.data(),expectedR.data()};
  resumed.processReplacing(originalIn,originalOut,int(fullL.size()));
  for(int block=0;block<8;++block){
   std::copy_n(fullL.data()+block*n,n,l.data());std::copy_n(fullR.data()+block*n,n,r.data());
   std::copy_n(expectedL.data()+block*n,n,x.data());std::copy_n(expectedR.data()+block*n,n,y.data());
   check(rack.render(l,r,a,b)==Render::ok&&exact(a,x)&&exact(b,y));++chain;
   check(copy.render(l,r,a,b)==Render::ok&&exact(a,x)&&exact(b,y));++recall;
   a=l;b=r;direct(ref,a,b);if(!exact(a,x)||!exact(b,y))++resumeDifference;
   if(block==3){auto bad=copy.snapshot();bad.slots[0].values[9]=.1f;check(!copy.restore(bad));++rollback;}
  }
  rack.reset();check(copy.restore(state));check(rack.render(l,r,a,b)==Render::ok&&copy.render(l,r,x,y)==Render::ok&&exact(a,x)&&exact(b,y));
 }
 check(chain==864&&recall==864&&rollback==108&&resumeDifference>0);
 std::cout<<chain<<" exact direct blocks; "<<recall<<" exact recall blocks; "<<rollback<<" rollback probes; "<<resumeDifference<<" blocks reject historical incremental original\n";
}
