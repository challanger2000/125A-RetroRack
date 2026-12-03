#include "ProjectState.hpp"
#include <cstdio>
#include <cstdlib>
using namespace retrorack;
static unsigned checks=0;
static void check(bool b,const char* why){++checks;if(!b){std::fprintf(stderr,"%s\n",why);std::exit(1);}}
int main(){RackState rack;rack.nextId=3;rack.masterWet=.625f;ModuleState a;a.id=1;a.type[0]=1;a.imageHash[0]=7;a.parameters={{10,2},{11,3}};auto b=a;b.id=2;rack.modules={a,b};
    std::vector<std::uint8_t> chain;check(RackStateCodec::encode(rack,[](const ModuleState&){return true;},chain),"encode chain");
    AutomationLanes lanes;std::vector<std::uint8_t> old;
    check(ProjectCodec::encode(920,600,true,chain,lanes,old),"old project encode");
    // Independent V2 byte oracle, not the new encoder's own decoder.
    std::vector<std::uint8_t> expected{0x32,0x50,0x52,0x52,0x98,0x03,0,0,0x58,0x02,0,0,1,0,0,0};
    for(unsigned i=0;i<4;++i)expected.push_back(static_cast<std::uint8_t>(chain.size()>>(8*i)));
    expected.insert(expected.end(),chain.begin(),chain.end());check(old==expected,"exact v2 compatibility");
    ProjectState state;check(ProjectCodec::decode(old,state)&&state.rack==rack&&state.bypass&&state.lanes==lanes&&state.width==920&&state.height==600,"v2 recall");
    auto legacy=old;legacy[0]=0x31;legacy.erase(legacy.begin()+12,legacy.begin()+16);
    check(ProjectCodec::decode(legacy,state)&&state.rack==rack&&!state.bypass&&state.lanes==lanes,"v1 migration");
    LaneIdentity id{a.id,a.type,a.imageHash,10};check(lanes.bind(id,rack)==0,"assign lane");
    LaneIdentity other{b.id,b.type,b.imageHash,11};check(lanes.bind(other,rack)==1,"second lane");lanes.retire(0);
    std::vector<std::uint8_t> current;check(ProjectCodec::encode(1200,783,false,chain,lanes,current),"v3 encode");
    check(current[0]==0x33&&current.size()==20+chain.size()+AutomationLanes::encodedSize+4,"v3 format extent");
    check(ProjectCodec::decode(current,state)&&state.rackBytes==chain&&state.rack==rack&&state.lanes==lanes&&state.width==1200&&state.height==783&&!state.bypass,"v3 recall");
    auto previous=state;for(std::size_t n=0;n<current.size();++n)check(!ProjectCodec::decode(std::span(current).first(n),state)&&state==previous,"truncation transaction");
    for(std::size_t n=0;n<current.size();n+=17){auto damaged=current;damaged[n]^=1;check(!ProjectCodec::decode(damaged,state)&&state==previous,"corruption transaction");}
    auto damaged=current;damaged[4]^=1;check(!ProjectCodec::decode(damaged,state)&&state==previous,"valid width corruption caught");
    damaged=current;damaged.push_back(0);check(!ProjectCodec::decode(damaged,state)&&state==previous,"trailing bytes");
    auto changedRack=rack;changedRack.modules.pop_back();std::vector<std::uint8_t> different;
    check(RackStateCodec::encode(changedRack,[](const ModuleState&){return true;},different),"new chain");
    auto output=current;check(!ProjectCodec::encode(920,600,false,different,lanes,output)&&output==current,"invalid binding encode rollback");
    lanes.retireAll();check(ProjectCodec::encode(920,600,false,different,lanes,output)&&ProjectCodec::decode(output,state)&&state.lanes==lanes&&state.rack==changedRack,"chain replacement retains tombstones");
    check(state.lanes.bind(id,changedRack)==2,"old lane IDs not reused after recall");
    std::printf("%u checks passed: project migration, exact chain, lane recall and corruption rollback\n",checks);
}
