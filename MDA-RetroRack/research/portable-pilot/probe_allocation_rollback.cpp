#include "src/BeatBoxKitRate.hpp"
#include "src/RecordedPcmRate.hpp"
#include "src/SpecMeterDSP.hpp"
#include "src/RackPilot.hpp"
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <source_location>
static int remaining=-1, attempts=0;
[[gnu::noinline]] void* operator new(size_t n){if(remaining>=0){++attempts;if(remaining--==0)throw std::bad_alloc{};}if(auto* p=std::malloc(n?n:1))return p;throw std::bad_alloc{};}
[[gnu::noinline]] void operator delete(void* p)noexcept{std::free(p);}
void operator delete(void* p,size_t)noexcept{::operator delete(p);}
static void check(bool b,std::source_location l=std::source_location::current()){if(!b){std::fprintf(stderr,"FAIL %u\n",l.line());std::abort();}}
static unsigned failures=0,positives=0;
template<class Op,class Retained>void exercise(Op op,Retained retained,int expectedAllocations){
 for(int f=0;f<expectedAllocations;++f){remaining=f;attempts=0;bool ok=op();int got=attempts;remaining=-1;check(!ok&&got==f+1&&retained());++failures;}
 remaining=expectedAllocations;attempts=0;bool ok=op();int got=attempts;remaining=-1;check(ok&&got==expectedAllocations);++positives;
}
int main(int argc,char**){
 using namespace mda_rack;
 namespace pcm=recorded_pcm;namespace kit=beatbox_wire;
 unsigned finiteFaults=0,meterCases=0,rezCases=0;
 for(unsigned sr:{44100u,48000u,88200u,96000u}){
  const std::vector<int16_t> samples{1200,-1300,500,-700,8000,-9000,32767,-32768};
  mda_loop::RecordedPcm v{sr,10,samples};std::vector<uint8_t> bytes{99,22};const auto retainedBytes=bytes;
  exercise([&]{return pcm::encode(v,bytes);},[&]{return bytes==retainedBytes;},1);
  check(bytes.size()==12+samples.size()*2);
  pcm::Owned decoded{48000,20,{111,-222}};
  auto unchanged=[&]{return decoded.rate==48000&&decoded.seconds==20&&decoded.samples.size()==2&&decoded.samples[0]==111&&decoded.samples[1]==-222;};
  exercise([&]{return pcm::decode(bytes,decoded);},unchanged,1);check(decoded.rate==sr&&decoded.seconds==10&&decoded.samples==samples);
  for(unsigned target:{44100u,48000u,88200u,96000u}){
   decoded={48000,20,{111,-222}};
   exercise([&]{return pcm::convertRate(v,target,decoded);},unchanged,target==sr?1:2);
   check(decoded.rate==target&&decoded.seconds==10&&decoded.samples.size()==2*std::max<size_t>(1,(4ull*target+sr/2)/sr));
   if(target==sr)check(decoded.samples==samples);
  }
  const std::vector<float> h{.1f,-.2f,.3f},k{-.7f,.4f},l{.6f,.2f},r{-.3f,.8f};BeatBoxKit bv{float(sr),7,h,k,l,r};bytes=retainedBytes;
  exercise([&]{return kit::encode(bv,1024,bytes);},[&]{return bytes==retainedBytes;},1);
  kit::Owned owned{48000,1,{.99f},{.88f},{.77f},{.66f}};
  exercise([&]{return kit::decode(bytes,owned);},[&]{return owned.rate==48000&&owned.recorded==1&&owned.hats==std::vector<float>{.99f}&&owned.kicks==std::vector<float>{.88f}&&owned.snareLeft==std::vector<float>{.77f}&&owned.snareRight==std::vector<float>{.66f};},4);
  check(owned.rate==sr&&owned.recorded==7&&owned.hats==h&&owned.kicks==k&&owned.snareLeft==l&&owned.snareRight==r);
  for(float target:{44100.f,48000.f,88200.f,96000.f}){
   std::vector<float> dest{.9f,-.8f};
   exercise([&]{return beatbox_rate::convert(h,float(sr),target,100,dest);},[&]{return dest==std::vector<float>{.9f,-.8f};},target==sr?1:2);
   check(dest.size()==std::max<size_t>(1,std::llround(double(h.size())*target/sr)));if(target==sr)check(dest==h);
  }
  auto rack=std::make_unique<Rack>();check(rack->prepare(float(sr)));check(rack->add(Fx::BeatBox)!=0);
  std::array<float,8> a{},b{},x{},y{};a.fill(std::numeric_limits<float>::max());b=a;
  auto raw=std::make_unique<BeatBoxDSP>(float(sr));const float* in[]{a.data(),b.data()};float* out[]{x.data(),y.data()};raw->processReplacing(in,out,1);check(!raw->finite());
  check(rack->render(a,b,x,y)==Render::numericalFault);for(auto z:x)check(z==0);for(auto z:y)check(z==0);
  a.fill(.01f);b.fill(-.01f);check(rack->render(a,b,x,y)==Render::numericalFault);rack->reset();check(rack->render(a,b,x,y)==Render::ok);++finiteFaults;
  SpecMeterDSP meter{float(sr)};
  const size_t window=sr>64000?4096:2048;std::vector<float> signal(window,.25f), result(window), right(window);const float* meterIn[]{signal.data(),signal.data()};float* meterOut[]{result.data(),right.data()};
  meter.processReplacing(meterIn,meterOut,int(window));check(meter.spectrum().channels[0].meanSquare>0&&meter.spectrum().channels[1].peak>0);
  // Second callback denormal is +1e-8, hence every internal sample is exactly zero.
  std::fill(signal.begin(),signal.end(),-1.e-8f);meter.processReplacing(meterIn,meterOut,int(window));
  check(result==signal&&right==signal&&meter.finite());for(auto& channel:meter.spectrum().channels)check(channel.peak==0&&channel.meanSquare==0);++meterCases;
  for(float tiny:{1.e-20f,1.e-30f,std::numeric_limits<float>::min()}){
   RezFilterDSP rez{float(sr)};rez.setParameter(0,1.f);rez.setParameter(1,.5f);rez.setParameter(3,.5f);rez.setParameter(6,.5f);rez.setParameter(9,1.f);
   a.fill(.5f);b.fill(-.125f);rez.processReplacing(in,out,int(a.size()));for(size_t i=0;i<a.size();++i)check(x[i]==.1875f&&y[i]==.1875f);
   rez.setParameter(9,tiny);a.fill(-.5f);b.fill(.125f);rez.processReplacing(in,out,int(a.size()));check(rez.finite());for(size_t i=0;i<a.size();++i)check(x[i]==.1875f&&y[i]==.1875f);
   rez.setParameter(9,1.f);rez.processReplacing(in,out,int(a.size()));check(rez.finite());for(size_t i=0;i<a.size();++i)check(x[i]==-.1875f&&y[i]==-.1875f);++rezCases;
  }
 }
 for(size_t n:{1u,255u,256u,257u,1024u}){
  mda_snapshot::Storage store(n);for(size_t i=0;i<n;++i)store.write(i,0x80007fffu);std::vector<int16_t> out{11,22};
  exercise([&]{return store.copyLiveStereo(n,out);},[&]{return out==std::vector<int16_t>{11,22};},1);
  check(out.size()==n*2);for(size_t i=0;i<n;++i)check(out[2*i]==32767&&out[2*i+1]==-32768);
 }
 if(argc>1){ // actual failing allocation: independent expected rejection, not a forced exit
  std::vector<uint8_t> out{1};std::array<int16_t,2> samples{4,-4};remaining=0;bool ok=pcm::encode({48000,10,samples},out);remaining=-1;check(ok); // deliberately wrong expected result
 }
 std::printf("%u injected allocation failures with retained state, %u positive controls, %u BeatBox fault latch/recovery and %u SpecMeter zero-internal-peak cases and %u RezFilter near-zero hold/recovery cases PASS\n",failures,positives,finiteFaults,meterCases,rezCases);
}
