#include "../src/ProjectPcmRecords.hpp"
#include <cstdio>
#include <cstdlib>
using namespace mda_rack::project_pcm;
using mda_rack::recorded_pcm::Owned;
using mda_rack::recorded_pcm::decode;
static void check(bool b){if(!b)std::abort();}
// Independent bitwise CRC, same polynomial as the existing Processor.
static uint32_t referenceCrc(Bytes b){uint32_t c=~0u;for(auto x:b){c^=x;for(int bit=0;bit<8;++bit)c=(c>>1)^((c&1)?0xedb88320u:0u);}return ~c;}
static void seal(std::vector<uint8_t>& b){put32(b.data()+b.size()-4,referenceCrc(Bytes(b).first(b.size()-4)));}
static std::vector<uint8_t> configuration(std::span<const std::array<unsigned,2>> rows){
    std::vector<uint8_t> b(24+58*rows.size()+4);put32(b.data(),0x3152444d);put32(b.data()+4,920);put32(b.data()+8,0x3f800000);
    uint32_t reserved=0;put32(b.data()+20,uint32_t(rows.size()));
    for(size_t i=0;i<rows.size();++i){const auto [type,bank]=rows[i];b[24+58*i]=uint8_t(type);b[25+58*i]=uint8_t(bank);reserved|=1u<<bank;}
    put32(b.data()+16,reserved);seal(b);return b;
}
int main(){
    const std::array<uint8_t,9> crcFixture{'1','2','3','4','5','6','7','8','9'};
    check(crc32(crcFixture)==0xcbf43926u&&crc32(crcFixture)==referenceCrc(crcFixture));
    const std::array<std::array<unsigned,2>,3> rows{{{32,7},{0,1},{32,31}}};
    const auto config=configuration(rows);View view;
    check(inspect(config,hostLimit,view)&&view.legacy&&view.configuration.size()==config.size());
    for(auto p:view.payloads)check(p.empty());
    unsigned roundTrips=0,rejections=0;
    for(unsigned rate:{44100u,48000u,96000u})for(unsigned n:{0u,1u,63u,512u}){
        mda_loop::Loop source,target;check(source.prepare(rate,10)&&target.prepare(rate,10));
        std::vector<float> l(n),r(n),a(n),b(n);
        for(unsigned i=0;i<n;++i){l[i]=float(i%31+1)/64.f;r[i]=-float(i%23+1)/64.f;}
        source.record(true);check(source.render(l,r,a,b));source.record(false);
        std::array<Record,2> records{{{31,{rate,10,{}}},{7,source.recordedPcm()}}};
        std::vector<uint8_t> wire{17};size_t expected=0;
        check(measure(config,records,hostLimit,expected)&&expected==16+config.size()+40+4*n);
        check(!encode(config,records,expected-1,wire)&&wire==std::vector<uint8_t>{17});++rejections;
        check(encode(config,records,expected,wire)&&wire.size()==expected);
        check(get32(wire.data()+wire.size()-4)==referenceCrc(Bytes(wire).first(wire.size()-4)));
        check(inspect(wire,expected,view)&&!view.legacy&&std::equal(config.begin(),config.end(),view.configuration.begin()));
        Owned saved,empty;check(decode(view.payloads[7],saved)&&decode(view.payloads[31],empty)&&empty.samples.empty()&&view.payloads[1].empty());
        const auto original=source.recordedPcm();check(saved.samples.size()==original.samples.size()&&std::equal(saved.samples.begin(),saved.samples.end(),original.samples.begin()));
        check(target.restoreRecordedPcm(saved.view()));std::fill(l.begin(),l.end(),0);std::fill(r.begin(),r.end(),0);
        check(target.render(l,r,a,b));for(unsigned i=0;i<n;++i){check(a[i]==float(saved.samples[2*i])/32768.f&&b[i]==float(saved.samples[2*i+1])/32768.f);check(std::abs(a[i]-float(i%31+1)/64.f)<.0001f&&std::abs(b[i]+float(i%23+1)/64.f)<.0001f);}
        ++roundTrips;
        // A failed inspection must not replace the previous view.
        const auto previous=view;
        auto reject=[&](Bytes bad,std::size_t budget=hostLimit){check(!inspect(bad,budget,view));check(view.configuration.data()==previous.configuration.data()&&view.payloads[7].data()==previous.payloads[7].data()&&view.legacy==previous.legacy);++rejections;};
        for(size_t k=0;k<wire.size();++k)reject(Bytes(wire).first(k));
        reject(wire,wire.size()-1);
        auto bad=wire;bad.back()^=1;reject(bad);
        const auto first=12+config.size(),second=first+20;
        for(auto mutation:std::array<std::array<size_t,2>,8>{{{4,0xffffffffu},{8,33},{first,1},{second,31},{first+4,11},{second+8,192000},{second+12,201},{second+16,0xffffffffu}}}){bad=wire;put32(bad.data()+mutation[0],uint32_t(mutation[1]));seal(bad);reject(bad);}
        bad=wire;bad.insert(bad.end()-4,0);seal(bad);reject(bad);
        auto invalid=records;invalid[1].bank=31;check(!encode(config,invalid,hostLimit,wire));++rejections;
        check(!encode(config,std::span(records).first(1),hostLimit,wire));++rejections;
        check(!inspect(config,config.size()-1,view));++rejections;
    }
    // Maximum capacity, and aggregate host int limit without allocating 2.4 GB.
    std::vector<int16_t> full(2u*96000u*200u);for(size_t i=0;i<full.size();++i)full[i]=std::bit_cast<int16_t>(uint16_t(i*7919u));
    const std::array<std::array<unsigned,2>,1> one{{{32,0}}};const auto single=configuration(one);
    std::array<Record,1> record{{{0,{96000,200,full}}}};std::vector<uint8_t> wire;
    check(encode(single,record,hostLimit,wire)&&inspect(wire,hostLimit,view));
    Owned restored;check(decode(view.payloads[0],restored)&&restored.samples==full);
    std::array<std::array<unsigned,2>,32> manyRows{};std::array<Record,32> many{};
    for(unsigned i=0;i<32;++i){manyRows[i]={32,i};many[i]={i,{96000,200,full}};}
    const auto manyConfig=configuration(manyRows);size_t total=123;
    check(!measure(manyConfig,many,hostLimit,total)&&total==123);++rejections;
    check(!encode(manyConfig,many,hostLimit,wire)&&inspect(wire,hostLimit,view));++rejections;
    std::printf("%u record/restore/PCM round trips, %u rejection cases, full 200 s and aggregate int-limit PASS\n",roundTrips,rejections);
}
