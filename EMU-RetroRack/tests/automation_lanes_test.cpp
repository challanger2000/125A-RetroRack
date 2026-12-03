#include "AutomationLanes.hpp"
#include <cstdio>
#include <cstdlib>
using namespace retrorack;
static unsigned checks=0;
static void check(bool b,const char* why){++checks;if(!b){std::fprintf(stderr,"%s\n",why);std::exit(1);}}
static LaneIdentity identity(const ModuleState& m,std::uint32_t k){return {m.id,m.type,m.imageHash,k};}
static RackState fixture(){RackState s;s.nextId=13;for(std::uint64_t i=1;i<=12;++i){ModuleState m;m.id=i;m.type[0]=1;m.imageHash[0]=7;for(std::uint32_t k=0;k<12;++k)m.parameters.push_back({100+k,0});s.modules.push_back(m);}return s;}
static void reseal(AutomationLanes::Bytes& b){std::uint32_t c=0xffffffffu;for(std::size_t i=0;i<b.size()-4;++i){c^=b[i];for(int k=0;k<8;++k)c=(c>>1)^((0u-(c&1u))&0xedb88320u);}c=~c;for(unsigned i=0;i<4;++i)b[b.size()-4+i]=static_cast<std::uint8_t>(c>>(8*i));}
int main(){using S=AutomationLanes::Status;auto state=fixture();AutomationLanes map;
    auto a=identity(state.modules[0],100),b=identity(state.modules[1],100);
    check(map.bind(a,state)==0&&map.bind(b,state)==1,"distinct same-type targets");
    check(map.bind(a,state)==0,"idempotent bind");
    auto wrong=a;wrong.imageHash[0]=8;check(!map.bind(wrong,state),"image mismatch");wrong=a;wrong.key=99;check(!map.bind(wrong,state),"unknown key");wrong=a;wrong.type[0]=2;check(!map.bind(wrong,state),"type mismatch");
    std::reverse(state.modules.begin(),state.modules.end());map.retireMissing(state);check(map.find(a)==0&&map.find(b)==1,"reorder stable");
    state.modules.back().parameters[0].value=3;map.retireMissing(state);check(map.find(a)==0,"preset value does not change binding");
    state.modules.pop_back();map.retireMissing(state);check(!map.find(a)&&map.lanes()[0].status==S::retired,"deleted lane retired");
    auto replacement=state.modules.back();replacement.id=13;state.nextId=14;state.modules.push_back(replacement);auto c=identity(replacement,100);check(map.bind(c,state)==2,"never reuse retired slot");
    AutomationLanes::Bytes bytes;check(map.encode(state,bytes)&&bytes.size()==AutomationLanes::encodedSize,"encode");AutomationLanes restored;
    check(AutomationLanes::decode(bytes,state,restored)&&restored==map,"fresh project roundtrip");check(restored.bind(c,state)==2,"recalled ID unchanged");
    auto snapshot=restored;for(std::size_t n=0;n<bytes.size();++n)check(!AutomationLanes::decode(std::span(bytes).first(n),state,restored)&&restored==snapshot,"truncation rollback");
    for(std::size_t n=0;n<bytes.size();n+=31){auto damaged=bytes;damaged[n]^=1;check(!AutomationLanes::decode(damaged,state,restored)&&restored==snapshot,"CRC rollback");}
    auto malformed=bytes;malformed[8]=3;reseal(malformed);check(!AutomationLanes::decode(malformed,state,restored)&&restored==snapshot,"resealed invalid status");
    malformed=bytes;malformed[9]=1;reseal(malformed);check(!AutomationLanes::decode(malformed,state,restored)&&restored==snapshot,"retired identity not canonical");
    malformed=bytes;std::copy_n(malformed.begin()+8+61,61,malformed.begin()+8+2*61);reseal(malformed);check(!AutomationLanes::decode(malformed,state,restored)&&restored==snapshot,"duplicate active target rejected");
    malformed=bytes;malformed[8+61+1+8+16]^=1;reseal(malformed);check(!AutomationLanes::decode(malformed,state,restored)&&restored==snapshot,"wrong binary identity rejected");
    auto different=state;different.modules.back().imageHash[0]=9;check(!AutomationLanes::decode(bytes,different,restored)&&restored==snapshot,"resource mismatch rollback");
    restored.retireAll();check(!restored.find(b)&&!restored.find(c)&&restored.lanes()[1].status==S::retired,"chain import retires even identical IDs");check(restored.bind(b,state)==3,"import cannot retarget old envelope");
    state=fixture();AutomationLanes full;for(const auto& m:state.modules)for(const auto& p:m.parameters){auto i=full.bind(identity(m,p.key),state);check(i&&*i==(m.id-1)*12+p.key-100,"all 144 slots");}
    check(full.encode(state,bytes)&&AutomationLanes::decode(bytes,state,restored)&&restored==full,"full map recall");
    full.retire(0);check(!full.bind(identity(state.modules[0],100),state),"capacity exhaustion is explicit");
    std::printf("%u checks passed: durable automation lanes and invalid state rollback\n",checks);
}
