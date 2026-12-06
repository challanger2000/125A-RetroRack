#include "../src/BeatBoxKitWire.hpp"
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <source_location>
using namespace mda_rack;
namespace wire=beatbox_wire;
static void check(bool b,std::source_location loc=std::source_location::current()){
    if(!b){std::fprintf(stderr,"%u: check failed\n",loc.line());std::abort();}
}
static bool equalKit(BeatBoxKit a,BeatBoxKit b){
    if(a.rate!=b.rate||a.recorded!=b.recorded)return false;
    const std::array x{a.hats,a.kicks,a.snareLeft,a.snareRight},y{b.hats,b.kicks,b.snareLeft,b.snareRight};
    for(unsigned j=0;j<x.size();++j){
        if(x[j].size()!=y[j].size())return false;
        for(std::size_t i=0;i<x[j].size();++i)
            if(std::bit_cast<uint32_t>(x[j][i])!=std::bit_cast<uint32_t>(y[j][i]))return false;
    }return true;
}
static uint32_t word(const uint8_t* p){return uint32_t(p[0])|uint32_t(p[1])<<8|uint32_t(p[2])<<16|uint32_t(p[3])<<24;}
static void render(BeatBoxDSP& d,std::vector<float>& l,std::vector<float>& r,std::vector<float>& a,std::vector<float>& b){
    const float* in[]{l.data(),r.data()};float* out[]{a.data(),b.data()};
    d.processReplacing(in,out,int(l.size()));check(d.finite());
}
static void record(BeatBoxDSP& d,unsigned voice,unsigned count,unsigned block=8192,bool leadingSilence=false){
    d.setParameter(10,voice==0?.5f:voice==1?.7f:1.f);
    if(leadingSilence){
        std::vector<float> l(257),r(257),a(257,7.f),b(257,-7.f);
        const auto initial=d.kit();
        render(d,l,r,a,b);
        check(a==l&&b==r&&equalKit(d.kit(),initial));
    }
    std::vector<float> l(count),r(count),a(count),b(count);
    for(unsigned i=0;i<count;++i){l[i]=float(voice+1)/8.f+float(i%7)/128.f;r[i]=float(voice+1)/16.f-float(i%5)/128.f;}
    for(unsigned first=0;first<count;first+=block){
        const unsigned n=std::min(block,count-first);
        const float* in[]{l.data()+first,r.data()+first};float* out[]{a.data()+first,b.data()+first};
        d.processReplacing(in,out,int(n));check(d.finite());
    }
    auto kit=d.kit();auto samples=voice==0?kit.hats:voice==1?kit.kicks:kit.snareLeft;
    const unsigned limit=voice==2?(kit.rate>49000?119998:59998):(kit.rate>49000?39998:19998);
    check(samples.size()==std::min(count,limit));
    for(unsigned i=0;i<samples.size();++i){check(samples[i]==(voice==2?l[i]:.5f*(l[i]+r[i])));if(voice==2)check(kit.snareRight[i]==r[i]);check(a[i]==.5f*(l[i]+r[i])&&b[i]==a[i]);}
    for(unsigned i=limit;i<count;++i)check(a[i]==0&&b[i]==0);
    d.setParameter(10,0.f);
}
int main(){
    unsigned cases=0,rejections=0,frames=0;
    for(float rate:{44100.f,48000.f,88200.f,96000.f})for(unsigned mask=0;mask<8;++mask){
        auto source=std::make_unique<BeatBoxDSP>(rate),fresh=std::make_unique<BeatBoxDSP>(rate);
        for(unsigned voice=0;voice<3;++voice)if(mask&(1u<<voice))record(*source,voice,257+voice*63);
        auto kit=source->kit();check(kit.recorded==mask);
        std::vector<uint8_t> bytes{11,22};const auto previous=bytes;
        const auto size=24+4*(kit.hats.size()+kit.kicks.size()+2*kit.snareLeft.size());
        check(!wire::encode(kit,size-1,bytes)&&bytes==previous);++rejections;
        check(wire::encode(kit,size,bytes)&&bytes.size()==size);
        check(word(bytes.data())==0x314b4242&&word(bytes.data()+4)==std::bit_cast<uint32_t>(rate));
        check(word(bytes.data()+8)==mask&&word(bytes.data()+12)==kit.hats.size()&&word(bytes.data()+16)==kit.kicks.size()&&word(bytes.data()+20)==kit.snareLeft.size());
        std::size_t offset=24;
        for(auto samples:{kit.hats,kit.kicks,kit.snareLeft,kit.snareRight})for(float value:samples){check(word(bytes.data()+offset)==std::bit_cast<uint32_t>(value));offset+=4;}
        wire::Owned decoded;check(wire::decode(bytes,decoded)&&equalKit(kit,decoded.view()));
        fresh->setParameter(10,1.f);check(fresh->restoreKit(decoded.view()));fresh->setParameter(10,1.f);
        check(equalKit(fresh->kit(),kit));
        std::vector<float> l(512),r(512),a(512),b(512);
        render(*fresh,l,r,a,b);
        for(unsigned i=0;i<l.size();++i){
            const auto j=i+1;constexpr float gain=1.0001f;
            const auto sample=[&](std::span<const float> data){return j<data.size()?data[j]:0.f;};
            float drums=gain*sample(kit.hats);drums+=gain*sample(kit.kicks);
            check(std::abs(a[i]-(drums+gain*sample(kit.snareLeft)))<1e-6f);
            check(std::abs(b[i]-(drums+gain*sample(kit.snareRight)))<1e-6f);++frames;
        }
        // Malformed wire input leaves the decoded kit unchanged.
        for(unsigned field=0;field<7;++field){
            auto altered=bytes;
            wire::put32(altered.data()+4*field,field==6?0x7fc00000u:0xffffffffu);
            check(!wire::decode(altered,decoded)&&equalKit(kit,decoded.view()));++rejections;
        }
        auto altered=bytes;altered.pop_back();check(!wire::decode(altered,decoded)&&equalKit(kit,decoded.view()));++rejections;
        altered=bytes;altered.push_back(0);check(!wire::decode(altered,decoded)&&equalKit(kit,decoded.view()));++rejections;
        auto invalid=decoded.view();invalid.snareRight=invalid.snareRight.first(invalid.snareRight.size()-1);
        check(!fresh->restoreKit(invalid)&&equalKit(fresh->kit(),kit));++rejections;
        invalid=decoded.view();invalid.rate=rate==44100.f?48000.f:44100.f;
        check(!fresh->restoreKit(invalid)&&equalKit(fresh->kit(),kit));++rejections;
        ++cases;
    }
    // Real recordings at both capacity classes, including original limit-2.
    for(float rate:{44100.f,48000.f,88200.f,96000.f})for(unsigned block:{63u,8192u}){
        auto source=std::make_unique<BeatBoxDSP>(rate),fresh=std::make_unique<BeatBoxDSP>(rate);
        for(unsigned voice=0;voice<3;++voice)record(*source,voice,120000,block,true);
        std::vector<uint8_t> bytes;wire::Owned kit;
        check(wire::encode(source->kit(),1280024,bytes)&&wire::decode(bytes,kit)&&fresh->restoreKit(kit.view()));
        check(equalKit(fresh->kit(),source->kit()));
        check(bytes.size()==(rate<=49000.f?639992u:1279992u));
        std::printf("BEATBOX_FULL rate=%.0f block=%u exact record/monitor/kit bytes PASS\n",rate,block);++cases;
    }
    std::printf("%u kit round trips, %u independent stereo playback frames, %u malformed/budget/rollback checks, real full-capacity recordings PASS\n",cases,frames,rejections);
}
