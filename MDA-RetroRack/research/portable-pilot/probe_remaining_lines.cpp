// Coverage-driven failure and boundary controls. Actual production headers,
// no JUCE/DAW claims. Allocation injection confined to this executable.
#include "src/RecordedPcmRate.hpp"
#include "src/BeatBoxKitRate.hpp"
#include "src/RezFilterDSP.hpp"
#include "src/SpecMeterDSP.hpp"
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <new>
#include <source_location>
#include <string_view>
using namespace mda_rack;
static thread_local int deny=-1, calls=0;
void* operator new(std::size_t n){if(deny>=0&&calls++==deny)throw std::bad_alloc();if(auto* p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
void operator delete(void* p) noexcept{std::free(p);}
void operator delete(void* p,std::size_t) noexcept{std::free(p);}
static void check(bool b,std::source_location l=std::source_location::current()){if(!b){std::fprintf(stderr,"FAIL %u\n",l.line());std::abort();}}
template<class Run,class Reject,class Accept> unsigned exercise(const char* name,Run run,Reject reject,Accept accept){
    for(int at=0;at<32;++at){calls=0;deny=at;const bool ok=run();deny=-1;
        if(ok){check(calls==at);accept();std::printf("%s: %d allocation rejections, positive control PASS\n",name,at);return unsigned(at);}
        check(calls==at+1);reject();}
    std::abort();
}
static bool same(float a,float b){return std::bit_cast<uint32_t>(a)==std::bit_cast<uint32_t>(b);}
static unsigned allocation(){
    unsigned n=0;
    {mda_snapshot::Storage s(257);for(size_t i=0;i<257;++i)s.write(i,0x80007fffu);std::vector<int16_t> out{11,-12};
     n+=exercise("live PCM copy",[&]{return s.copyLiveStereo(257,out);},[&]{check(out==std::vector<int16_t>({11,-12}));},[&]{check(out.size()==514);for(size_t i=0;i<257;++i)check(out[2*i]==32767&&out[2*i+1]==-32768);});}
    const std::array<int16_t,514> pcm=[] {std::array<int16_t,514> a{};for(size_t i=0;i<257;++i){a[2*i]=1234;a[2*i+1]=-2345;}return a;}();
    const mda_loop::RecordedPcm source{48000,10,pcm};
    std::vector<uint8_t> bytes{11,22};
    n+=exercise("PCM wire encode",[&]{return recorded_pcm::encode(source,bytes);},[&]{check(bytes==std::vector<uint8_t>({11,22}));},[&]{check(bytes.size()==12+1028&&recorded_pcm::get32(bytes.data())==48000&&recorded_pcm::get32(bytes.data()+8)==257);});
    {recorded_pcm::Owned out{44100,11,{7,-8}};
     n+=exercise("PCM wire decode",[&]{return recorded_pcm::decode(bytes,out);},[&]{check(out.rate==44100&&out.seconds==11&&out.samples==std::vector<int16_t>({7,-8}));},[&]{check(out.rate==48000&&out.seconds==10&&std::equal(out.samples.begin(),out.samples.end(),pcm.begin(),pcm.end()));});}
    for(unsigned rate:{48000u,96000u}){recorded_pcm::Owned out{44100,11,{7,-8}};
     n+=exercise(rate==48000?"PCM same-rate copy":"PCM rate conversion",[&]{return recorded_pcm::convertRate(source,rate,out);},[&]{check(out.rate==44100&&out.seconds==11&&out.samples==std::vector<int16_t>({7,-8}));},[&]{check(out.rate==rate&&out.seconds==10&&out.samples.size()==514*(rate/48000));for(size_t i=0;i<out.samples.size();i+=2)check(out.samples[i]==1234&&out.samples[i+1]==-2345);});}
    const std::array<float,17> h=[] {std::array<float,17> a{};a.fill(.25f);return a;}();
    const std::array<float,23> k=[] {std::array<float,23> a{};a.fill(-.125f);return a;}();
    const std::array<float,31> sl=[] {std::array<float,31> a{};a.fill(.5f);return a;}(),sr=[] {std::array<float,31> a{};a.fill(-.375f);return a;}();
    const BeatBoxKit kit{48000,7,h,k,sl,sr};
    {std::vector<uint8_t> out{55,66};n+=exercise("BeatBox wire encode",[&]{return beatbox_wire::encode(kit,8192,out);},[&]{check(out==std::vector<uint8_t>({55,66}));},[&]{beatbox_wire::Shape s;check(beatbox_wire::inspect(out,s)&&s.mask==7&&s.hats==17&&s.kicks==23&&s.snare==31);});}
    for(float rate:{48000.f,96000.f}){std::vector<float> out{.75f,-.5f};n+=exercise(rate==48000?"BeatBox same-rate copy":"BeatBox rate conversion",[&]{return beatbox_rate::convert(h,48000,rate,100,out);},[&]{check(out==std::vector<float>({.75f,-.5f}));},[&]{check(out.size()==17*(rate/48000));for(float v:out)check(std::isfinite(v));if(rate==48000)check(std::equal(h.begin(),h.end(),out.begin(),out.end()));});}
    {auto box=std::make_unique<BeatBoxDSP>(96000);std::vector<uint8_t> before;check(beatbox_wire::encode(box->kit(),1280024,before));
     n+=exercise("BeatBox four-voice migration",[&]{return beatbox_rate::restoreAtRate(kit,*box);},[&]{std::vector<uint8_t> after;check(beatbox_wire::encode(box->kit(),1280024,after)&&after==before);},[&]{auto after=box->kit();check(after.recorded==7&&after.rate==96000&&after.hats.size()==34&&after.kicks.size()==46&&after.snareLeft.size()==62&&after.snareRight.size()==62&&validBeatBoxKit(after));});}
    return n;
}
static void boundaries(bool negative){
    {auto box=std::make_unique<BeatBoxDSP>(48000);std::array<float,1> l{std::numeric_limits<float>::max()},r=l,a{},b{};const float* in[]{l.data(),r.data()};float* out[]{a.data(),b.data()};check(box->finite());box->processReplacing(in,out,1);check(!box->finite());box=std::make_unique<BeatBoxDSP>(48000);l[0]=.25f;r[0]=-.125f;box->processReplacing(in,out,1);check(box->finite()&&std::isfinite(a[0])&&std::isfinite(b[0]));}
    for(float rate:{44100.f,48000.f,88200.f,96000.f}){SpecMeterDSP meter(rate);const int n=rate>64000?4096:2048;std::vector<float> l(n,.25f),r(n,-.5f),a(n),b(n);const float* in[]{l.data(),r.data()};float* out[]{a.data(),b.data()};meter.processReplacing(in,out,n);check(meter.spectrum().channels[0].peak>0&&meter.spectrum().channels[1].meanSquare>0);
        std::fill(l.begin(),l.end(),-1.e-8f);std::fill(r.begin(),r.end(),-1.e-8f);meter.processReplacing(in,out,n);for(int i=0;i<n;++i)check(same(l[i],a[i])&&same(r[i],b[i]));for(auto& ch:meter.spectrum().channels)check(ch.peak==0&&ch.meanSquare==0);check(meter.finite());}
    {RezFilterDSP f(48000);f.setParameter(0,.9f);f.setParameter(1,1.f);f.setParameter(3,1.f);f.setParameter(4,0.f);f.setParameter(6,.5f);f.setParameter(9,1.f);
     std::array<float,1> l{.125f},r{},a{},b{};const float* in[]{l.data(),r.data()};float* out[]{a.data(),b.data()};f.processReplacing(in,out,1);const float previous=a[0];check(previous!=0&&a==b&&f.finite());f.setParameter(0,0.f);
     const double attack=std::pow(10.,-.01),e0=.125*attack,want=e0+(.3-e0)/attack;float high=float(want),low=float(want-high);bool found=false;double cutoff=0.;
     for(int i=-64;i<=64&&!found;++i){float candidate=low;for(int j=0;j<std::abs(i);++j)candidate=std::nextafter(candidate,i<0?-INFINITY:INFINITY);const double signal=double(high)+double(candidate),e=e0+attack*(signal-e0);cutoff=-.15+.5*e;rez_lattice::Coeff c;if(cutoff>0&&!rez_lattice::coefficients(cutoff,.99,.5,c)){l[0]=high;r[0]=candidate;found=true;}}
     check(found);f.processReplacing(in,out,1);check(f.finite()&&a==b&&same(a[0],negative?0.f:previous));std::printf("RezFilter positive near-zero cutoff %.17g, retained PCM %.9g PASS\n",cutoff,a[0]);}
}
int main(int argc,char** argv){const bool negative=argc==2&&std::string_view(argv[1])=="--wrong-hold";const auto n=allocation();check(n==18);boundaries(negative);std::printf("%u allocation rejection/rollback cases, BeatBox finite overload, four exact-zero meter windows and RezFilter hold PASS\n",n);}
