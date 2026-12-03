#include "HostRuntime.hpp"
#include "TimedHostBlock.hpp"
#include "TransitionFixture.hpp"
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string_view>
using namespace retrorack;
static void check(bool b,const char* why){if(!b){std::fprintf(stderr,"%s\n",why);std::exit(1);}}
using retrorack::test::TransitionFixture;
struct Rig {
    HostLaneBus bus;
    TransitionFixture fixture;
    HostRuntime runtime{fixture,48000,&bus};
    AutomationLanes lanes;
    using R=HostRuntime::Result;
    explicit Rig(int count=2){for(int i=0;i<count;++i)check(runtime.append(0)==R::accepted,"append");RackState state;check(runtime.snapshot(state),"snapshot");for(const auto& m:state.modules)check(lanes.bind({m.id,m.type,m.imageHash,1},state).has_value(),"bind");sync();}
    void sync(){RackState state;check(runtime.bindingSnapshot(state)&&runtime.syncAutomationBindings(lanes,state),"publish route and graph");}
    void preset(){check(runtime.preset(2,0)==R::accepted,"preset B");sync();}
    void pcm(float* left,float* right,int count,const HostLaneBus::Batch* captured=nullptr){std::fill_n(left,count,1.f);std::fill_n(right,count,-2.f);runtime.processHost(left,right,static_cast<std::size_t>(count),{},false,captured);}
    void block(float expected,const HostLaneBus::Batch* captured=nullptr){float left[64],right[64];pcm(left,right,64,captured);for(int i=0;i<64;++i)check(left[i]==expected&&right[i]==-2.f*expected,"exact entire delayed stereo quantum");}
    void settle(float expected){float left[64],right[64];for(int i=0;i<6;++i)pcm(left,right,64);block(expected);}
    void saved(float a,float b=-1.f,float master=1.f){std::vector<std::uint8_t> bytes;HostLaneBus::Globals globals;RackState s;check(runtime.save(bytes,{},&globals)&&RackStateCodec::decode(bytes,[&](const ModuleState& m){return fixture.validates(m);},s),"serialized state");check(s.modules[0].parameters[0].value==a&&s.masterWet==master&&globals.master==master,"saved A and master");if(b>=0)check(s.modules[1].parameters[0].value==b,"saved B");}
};
static void groupRace(int mode){Rig rig;rig.settle(4);const std::array<HostLaneBus::Write,2> group{{{0,.75f},{1,.75f}}};HostLaneBus::Batch capture;check(rig.bus.commitAudio(group,&capture)==HostLaneBus::Commit::accepted,"accepted A/B group");
    if(mode==0)rig.fixture.onSetter=[&]{rig.preset();return true;};
    if(mode==1)rig.preset(); // publication between commit/capture and render
    if(mode==2){float l[32],r[32];rig.pcm(l,r,32,&capture);rig.preset();rig.pcm(l,r,32);}
    else rig.block(4,&capture);
    rig.block(36);rig.settle(18);rig.saved(6,3);std::printf("preset interleaving %d: 36/-72 then 18/-36\n",mode);
}
static void obsoleteLane(){Rig rig;check(rig.bus.setControlValue(HostLaneBus::masterSlot,.25f),"master seed");rig.settle(1.75f);HostLaneBus::Input initial;check(rig.bus.captureInput(initial),"block initial");
    // Same 192-frame timeline as independent audit, with adjacent points for jumps.
    TimedHostBlock timed;check(timed.begin(192),"timed begin");struct Point{int offset;double value;};const std::array<Point,4> points{{{0,.25},{63,.25},{64,.75},{191,.75}}};
    auto read=[](void* context,int index,int& at,double& v)noexcept{const auto& p=(*static_cast<const std::array<Point,4>*>(context))[static_cast<std::size_t>(index)];at=p.offset;v=p.value;return true;};
    auto queue=TimedHostBlock::Queue{const_cast<std::array<Point,4>*>(&points),4,read};for(std::size_t slot:{std::size_t(0),std::size_t(1),HostLaneBus::masterSlot})check(timed.add(slot,queue,.25),"valid queue");
    rig.fixture.onRender=[&]{rig.preset();};HostLaneBus::Batch capture;bool captured=false,partial=false;std::array<bool,HostLaneBus::hostCapacity> accepted{};
    auto apply=[&](std::span<const TimedHostBlock::Change> changes)noexcept{std::array<HostLaneBus::Write,3> writes{};std::size_t n=0;for(auto c:changes)writes[n++]={c.parameter,c.normalized,initial.revisions[c.parameter]};auto result=rig.bus.commitAudio(std::span(writes).first(n),&capture,initial.revisions[HostLaneBus::masterSlot],&accepted);captured=true;if(result==HostLaneBus::Commit::partial){partial=true;check(accepted[0]&&!accepted[1]&&accepted[HostLaneBus::masterSlot],"only obsolete B canceled");}return result==HostLaneBus::Commit::accepted||result==HostLaneBus::Commit::partial;};
    float left[192],right[192];check(timed.run(192,[&]()noexcept{return rig.runtime.remainingFrames();},[&](int at,int n)noexcept{rig.pcm(left+at,right+at,n,captured?&capture:nullptr);captured=false;},apply)&&timed.finish(apply)&&partial,"late obsolete target does not lose unrelated points");
    rig.saved(6,3,.75f);rig.settle(13.75f);std::puts("partial obsolete lane: A=6/B=3/master=.75, stereo 13.75/-27.5");
}
static void aba(bool repeat){Rig rig(1);rig.settle(2);check(rig.bus.set(0,.75f),"initial request");rig.fixture.onSetter=[&]{check(rig.bus.setControlValue(0,.5f)&&rig.bus.setControlValue(0,repeat?.75f:.875f),"newer accepted requests");return false;};rig.block(2);check(rig.bus.get(0)==(repeat?.75f:.875f),"old rejection cannot erase new request");rig.saved(repeat?6.f:7.f);rig.block(2);rig.block(repeat?6.f:7.f);rig.saved(repeat?6.f:7.f);std::printf("setter rejection %s: later value reaches PCM and save\n",repeat?"same-value ABA":"different");}
static void publicationFence(){Rig rig;rig.settle(4);check(rig.runtime.preset(2,0)==Rig::R::accepted,"prepare unpublished graph");rig.block(4);rig.block(4);rig.block(4);rig.sync();rig.settle(6);rig.saved(2,3);std::puts("unpublished graph cannot enter DSP");}
int main(int argc,char** argv){const auto test=argc>1?std::string_view(argv[1]):std::string_view("all");if(test=="all"||test=="group")for(int mode=0;mode<3;++mode)groupRace(mode);if(test=="all"||test=="partial")obsoleteLane();if(test=="all"||test=="aba"){aba(false);aba(true);}if(test=="all"||test=="fence")publicationFence();}
