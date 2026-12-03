#include "RackState.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <limits>
using namespace retrorack;
static void check(bool b,const char* why){if(!b){std::fprintf(stderr,"%s\n",why);std::exit(1);}}
static bool catalog(const ModuleState& m){return m.type[0]==1 && m.imageHash[0]==2 && m.parameters.size()==2 && m.parameters[0].key==3 && m.parameters[0].value>=-12 && m.parameters[0].value<=12 && m.parameters[1].key==8 && (m.parameters[1].value==0||m.parameters[1].value==1);}
static void seal(std::vector<std::uint8_t>& b){std::uint32_t c=0xffffffffu;for(std::size_t i=0;i<b.size()-4;++i){c^=b[i];for(int j=0;j<8;++j)c=(c>>1)^((0u-(c&1u))&0xedb88320u);}c=~c;for(unsigned i=0;i<4;++i)b[b.size()-4+i]=static_cast<std::uint8_t>(c>>(8*i));}
int main(){
    ModuleState a; a.id=7;a.type[0]=1;a.imageHash[0]=2;a.parameters={{3,-2.5f},{8,1}};a.collapsed=true;
    auto b=a;b.id=9;b.bypass=true;b.parameters[0].value=3.25f;
    RackState s{10,0.75f,{a,b}}, dest;std::vector<std::uint8_t> bytes, again;
    check(RackStateCodec::encode(s,catalog,bytes),"encode");check(RackStateCodec::decode(bytes,catalog,dest)&&dest==s,"decode roundtrip");
    check(RackStateCodec::encode(dest,catalog,again)&&again==bytes,"deterministic bytes");
    std::swap(s.modules[0],s.modules[1]);check(RackStateCodec::encode(s,catalog,again)&&RackStateCodec::decode(again,catalog,dest)&&dest==s,"reorder identity and values");
    const auto before=dest;
    for(std::size_t n=0;n<bytes.size();++n)check(!RackStateCodec::decode(std::span(bytes).first(n),catalog,dest)&&dest==before,"truncation rollback");
    for(std::size_t n=0;n<bytes.size();++n){auto bad=bytes;bad[n]^=1;check(!RackStateCodec::decode(bad,catalog,dest)&&dest==before,"CRC rollback");}
    // Valid checksum but invalid semantic fields: version, count, ID, hash, enum, duplicate key.
    for(auto offset:{4u,20u,24u,48u,80u,95u,100u,96u}){auto bad=bytes;bad[offset]=255;seal(bad);check(!RackStateCodec::decode(bad,catalog,dest)&&dest==before,"semantic rollback");}
    auto bad=s;bad.modules[1].id=bad.modules[0].id;check(!RackStateCodec::encode(bad,catalog,again),"duplicate ID");
    bad=s;bad.modules[0].parameters[0].value=std::numeric_limits<float>::quiet_NaN();check(!RackStateCodec::encode(bad,catalog,again),"NaN");
    bad=s;bad.modules[0].parameters.pop_back();check(!RackStateCodec::encode(bad,catalog,again),"missing key");
    check(!RackStateCodec::decode(bytes,[](const ModuleState&){return false;},dest)&&dest==before,"unavailable module");
    check(!RackStateCodec::decode(bytes,[](const ModuleState&)->bool{throw 1;},dest)&&dest==before,"catalog exception");
    RackState empty;check(RackStateCodec::encode(empty,catalog,again)&&RackStateCodec::decode(again,catalog,dest)&&dest==empty,"empty rack");
    std::puts("state identity, exact values, CRC, semantic validation and rollback PASS");
}
