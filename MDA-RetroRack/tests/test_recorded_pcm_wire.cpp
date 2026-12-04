#include "../src/RecordedPcmWire.hpp"
#include <array>
#include <cstdio>
#include <cstdlib>
using namespace mda_rack::recorded_pcm;
static void check(bool b){if(!b)std::abort();}
int main(){
    const std::array<std::int16_t,4> pattern{-32768,32767,-1,0x1234};
    const std::vector<std::uint8_t> golden{0x80,0xbb,0,0,10,0,0,0,2,0,0,0,0,0x80,0xff,0x7f,0xff,0xff,0x34,0x12};
    std::vector<std::uint8_t> bytes;
    check(encode({48000,10,pattern},bytes)&&bytes==golden);
    Owned state;check(decode(golden,state));
    check(state.rate==48000&&state.seconds==10&&std::equal(pattern.begin(),pattern.end(),state.samples.begin()));
    unsigned rejected=0;
    auto reject=[&](std::span<const std::uint8_t> b){
        check(!decode(b,state));check(state.rate==48000&&state.seconds==10&&state.samples.size()==4);
        check(std::equal(pattern.begin(),pattern.end(),state.samples.begin()));++rejected;
    };
    for(std::size_t n=0;n<golden.size();++n)reject(std::span(golden).first(n));
    auto bad=golden;bad.push_back(0);reject(bad);
    for(auto offset:{0u,4u,8u})for(auto v:{0u,1u,0xffffffffu}){
        bad=golden;put32(bad.data()+offset,v);reject(bad);
    }
    for(auto pcm:{mda_loop::RecordedPcm{7999,10,pattern},mda_loop::RecordedPcm{192001,10,pattern},mda_loop::RecordedPcm{48000,9,pattern},mda_loop::RecordedPcm{48000,201,pattern},mda_loop::RecordedPcm{48000,10,std::span(pattern).first(3)}}){
        check(!encode(pcm,bytes)&&bytes==golden);++rejected;
    }
    unsigned scenes=0;
    for(unsigned rate:{44100u,48000u,96000u})for(unsigned n:{1u,63u,512u}){
        mda_loop::Loop source, target;check(source.prepare(rate,10)&&target.prepare(rate,10));
        std::vector<float> l(n),r(n),a(n),b(n);
        for(unsigned i=0;i<n;++i){l[i]=float(i%31+1)/64.f;r[i]=-float(i%23+1)/64.f;}
        source.record(true);check(source.render(l,r,a,b));source.record(false);
        check(encode(source.recordedPcm(),bytes)&&decode(bytes,state)&&target.restoreRecordedPcm(state.view()));
        check(state.samples.size()==2*n&&state.rate==rate&&state.seconds==10);
        std::fill(l.begin(),l.end(),0);std::fill(r.begin(),r.end(),0);
        for(int pass=0;pass<2;++pass){
            check(target.render(l,r,a,b));
            for(unsigned i=0;i<n;++i){check(a[i]==float(state.samples[2*i])/32768.f&&b[i]==float(state.samples[2*i+1])/32768.f);check(std::abs(a[i]-float(i%31+1)/64.f)<.0001f&&std::abs(b[i]+float(i%23+1)/64.f)<.0001f);}
        }
        check(encode({rate,10,{}},bytes)&&bytes.size()==12&&decode(bytes,state)&&state.samples.empty());
        check(target.restoreRecordedPcm(state.view())&&target.render(l,r,a,b)&&a==l&&b==r);++scenes;
    }
    // Maximum supported product-rate recording, plus a one-frame excess.
    std::vector<std::int16_t> full(2u*96000u*200u);
    for(std::size_t i=0;i<full.size();++i)full[i]=pattern[i%pattern.size()];
    check(encode({96000,200,full},bytes)&&bytes.size()==76800012u);
    check(decode(bytes,state)&&state.samples==full&&state.rate==96000&&state.seconds==200);
    full.push_back(0);full.push_back(0);
    check(!encode({96000,200,full},bytes)&&bytes.size()==76800012u);++rejected;
    std::printf("%u PCM round trips, %u rejection/rollback cases, exact wire oracle and maximum capacity PASS\n",scenes,rejected);
}
