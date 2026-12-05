#include "../src/ProjectPcmRecords.hpp"
#include <cstdio>
#include <cstdlib>
using namespace mda_rack::project_pcm;
static void check(bool b){if(!b)std::abort();}
static uint32_t referenceCrc(Bytes b){uint32_t c=~0u;for(auto x:b){c^=x;for(int bit=0;bit<8;++bit)c=(c>>1)^((c&1)?0xedb88320u:0u);}return ~c;}
static void seal(std::vector<uint8_t>& b){put32(b.data()+b.size()-4,referenceCrc(Bytes(b).first(b.size()-4)));}
int main(){
    unsigned positives=0,negatives=0;
    for(unsigned type:{5u,14u})for(bool voc:{false,true})for(bool trim:{false,true})for(bool loop:{false,true}){
        const unsigned count=1+unsigned(voc)+unsigned(loop);
        const uint32_t base=trim?(voc?0x3652444du:0x3552444du):(voc?0x3452444du:0x3152444du);
        std::vector<uint8_t> b(24+58*count+4+(trim?4:0));
        put32(b.data(),base);put32(b.data()+4,920);put32(b.data()+8,0x3f800000);
        put32(b.data()+16,(1u<<count)-1);put32(b.data()+20,count);
        b[24]=uint8_t(type);
        const std::array<float,5> defaults=type==5?std::array<float,5>{.60f,.60f,.50f,.15f,.40f}:
            std::array<float,5>{.3f,.43f,.47f,.3f,1.f};
        for(unsigned i=0;i<5;++i)put32(b.data()+26+4*i,std::bit_cast<uint32_t>(defaults[i]));
        if(voc){
            b[82]=26;b[83]=1;const std::array<float,6> p{.25f,.5f,.2f,.5f,.35f,-1.f};
            for(unsigned i=0;i<p.size();++i)put32(b.data()+84+4*i,std::bit_cast<uint32_t>(p[i]));
        }
        if(loop){const auto row=24+58*(count-1);b[row]=32;b[row+1]=uint8_t(count-1);}
        if(trim)put32(b.data()+b.size()-8,std::bit_cast<uint32_t>(.75f));
        seal(b);View v;
        check(inspect(b,hostLimit,v)&&!hasHistory(get32(v.configuration.data())));++positives;
        auto good=b;put32(good.data(),base|0x40000000u);put32(good.data()+46,0x3f800000u);seal(good);
        check(inspect(good,hostLimit,v)&&hasHistory(get32(v.configuration.data()))&&hasSeed(get32(v.configuration.data()))==voc&&hasTrim(get32(v.configuration.data()))==trim);++positives;
        const auto retained=v.configuration.data();
        auto reject=[&](std::vector<uint8_t> bad){seal(bad);check(!inspect(bad,hostLimit,v)&&v.configuration.data()==retained);++negatives;};
        auto bad=good;put32(bad.data(),base);reject(bad);
        bad=good;put32(bad.data()+46,0);reject(bad);
        bad=good;put32(bad.data()+46,0x3f000000u);reject(bad);
        bad=good;put32(bad.data()+46,0x7fc00000u);reject(bad);
        bad=good;put32(bad.data()+26,0x3f800000u);reject(bad);
        bad=good;bad[24]=0;reject(bad);
        if(loop){
            std::array<Record,1> records{{{count-1,{48000,10,{}}}}};std::vector<uint8_t> encoded;
            check(encode(good,records,hostLimit,encoded)&&inspect(encoded,hostLimit,v)&&!v.legacy&&std::equal(good.begin(),good.end(),v.configuration.begin()));++positives;
        }
    }
    check(positives==40&&negatives==96);
    std::printf("SETTER_HISTORY_WIRE positive=%u negative=%u\n",positives,negatives);
}
