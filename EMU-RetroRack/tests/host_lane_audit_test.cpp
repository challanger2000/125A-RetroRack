#include "HostRuntime.hpp"
#include "ProjectState.hpp"
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <chrono>
#include <string_view>
using namespace retrorack;
using R=HostRuntime::Result;
static void check(bool b,const char* why){if(!b){std::fprintf(stderr,"%s\n",why);std::exit(1);}}
struct Module final:RackModule {
    float a,b; bool failNext=false;
    explicit Module(const ModuleState& m):RackModule(m.id),a(m.parameters[0].value),b(m.parameters[1].value){}
    bool setParameter(std::uint32_t key,float v)noexcept override{if(key==1){if(v==8.f)return false;a=v;}else if(key==2)b=v;else return false;return true;}
    void render(QuantumStream::Block& pcm)noexcept override{if(failNext){markRenderFailure();return;}for(std::size_t i=0;i<pcm.size();i+=2){pcm[i]*=a;pcm[i+1]*=b;}}
};
struct Fixture final:Backend {
    std::vector<EffectDescription> list;Module* last{};bool missing=false;HostLaneBus* changeOnCreate=nullptr;
    Fixture(){EffectDescription e;e.type[0]=1;e.imageHash[0]=2;e.name="Pair";e.parameters.push_back({{1,ParameterKind::continuous,0,8,2,0,0},"A","",{}});e.parameters.push_back({{2,ParameterKind::continuous,0,8,2,0,0},"B","",{}});list.push_back(e);}
    const std::vector<EffectDescription>& effects()const noexcept override{return list;}
    std::shared_ptr<RackModule> create(const ModuleState& m,int)override{if(missing)return {};if(auto* bus=std::exchange(changeOnCreate,nullptr)){const std::array<HostLaneBus::Write,4> group{{{0,.625f},{1,.625f},{HostLaneBus::masterSlot,.625f},{HostLaneBus::bypassSlot,1.f}}};check(bus->setControlBatch(group),"forced host write during save validation");}auto p=std::make_shared<Module>(m);last=p.get();return p;}
    bool supportsRate(int r)const noexcept override{return r==48000||r==96000;}
};
static void render(HostRuntime& h,float* l,float* r){std::fill_n(l,64,1.f);std::fill_n(r,64,-2.f);h.process(l,r,64);}
static void settle(HostRuntime& h,float a,float b){float l[64],r[64];for(int i=0;i<5;++i)render(h,l,r);for(int i=0;i<64;++i)check(l[i]==a&&r[i]==-2*b,"settled independent stereo PCM");}
static AutomationLanes setup(HostRuntime& h){RackState s;check(h.append(0)==R::accepted&&h.snapshot(s),"fixture setup");const auto& m=s.modules[0];AutomationLanes lanes;check(lanes.bind({m.id,m.type,m.imageHash,1},s)==0&&lanes.bind({m.id,m.type,m.imageHash,2},s)==1&&h.syncAutomationBindings(lanes,s),"bind both");return lanes;}
static void recovery(){Fixture f;HostLaneBus bus;HostRuntime h(f,48000,&bus);auto lanes=setup(h);settle(h,2,2);
    f.last->failNext=true;check(bus.set(0,.5f),"pre-failure accepted write");float l[64],r[64];render(h,l,r);check(h.hasRenderFailure(),"render latch");
    check(bus.set(1,.75f),"accepted post-failure host write");render(h,l,r);render(h,l,r);check(bus.get(0)==.5f&&bus.get(1)==.75f,"failure must not discard desired values");
    RackState s;check(h.snapshot(s)&&s.modules[0].parameters[0].value==4&&s.modules[0].parameters[1].value==6,"failed snapshot preserves host values");
    std::vector<std::uint8_t> bytes;check(h.save(bytes),"save failed module");Fixture restored;HostRuntime fresh(restored,48000);check(fresh.restore(bytes)==R::accepted,"fresh failed-state restore");settle(fresh,4,6);
    f.missing=true;check(h.recoverFailures()==R::factoryFailed&&h.hasRenderFailure(),"failed recovery transactional");check(h.snapshot(s)&&s.modules[0].parameters[1].value==6,"failed recovery retains pending host value");f.missing=false;
    check(h.recoverFailures()==R::accepted,"successful recovery");
    // Host write after construction but before routing refresh must reach the
    // replacement instance, not be overwritten by its earlier seed.
    check(bus.set(0,.625f),"write racing recovery publication");check(h.bindingSnapshot(s)&&h.syncAutomationBindings(lanes,s,true),"rebind recovered module");settle(h,5,6);
    check(h.save(bytes)&&fresh.restore(bytes)==R::accepted,"recovered save");settle(fresh,5,6);std::puts("recovery/save: exact stereo PCM and racing latest write retained");}
static void concurrentSave(bool grouped){Fixture f;HostLaneBus bus;HostRuntime h(f,48000,&bus);auto lanes=setup(h);(void)lanes;settle(h,2,2);check(bus.set(0,0)&&bus.set(1,0),"zero initial pair");settle(h,0,0);
    constexpr float step=1.f/1048576.f;constexpr unsigned count=120000;std::atomic<bool> done=false,failed=false,stop=false;std::atomic<unsigned> samples=0;
    std::thread audio([&]{float l[64],r[64];while(!stop.load()){render(h,l,r);++samples;}});
    std::thread writer([&]{for(unsigned i=1;i<=count;++i){const float v=static_cast<float>(i)*step;
        if(grouped){const std::array<HostLaneBus::Write,2> writes{{{0,v},{1,v}}};if(!bus.setControlBatch(writes))failed=true;}
        else if(!bus.set(0,v)||!bus.set(1,v))failed=true;
        if((i%64)==0)std::this_thread::sleep_for(std::chrono::microseconds(1));}done=true;});
    unsigned saved=0,busy=0,invalid=0;std::vector<std::uint8_t> bytes;
    while(!done.load()){
        auto prior=bytes;
        if(!h.save(bytes)){check(bytes==prior,"failed save leaves destination untouched");++busy;continue;}
        RackState s;check(RackStateCodec::decode(bytes,[&](const ModuleState& m){return f.validates(m);},s),"saved bytes decode");
        const auto a=s.modules[0].parameters[0].value,b=s.modules[0].parameters[1].value;
        // A then B is the only order. A valid snapshot is equal, or A is
        // exactly one step ahead. Grouped host changes must be strictly equal.
        if(a!=b&&(grouped||a-b!=8*step))++invalid;
        ++saved;
    }
    writer.join();stop=true;audio.join();std::printf("%s: %u coherent saves, %u busy, %u impossible pairs, %u audio callbacks\n",grouped?"grouped":"sequential",saved,busy,invalid,samples.load());
    check(!failed&&saved>=100&&samples>=100&&invalid==0,"coherent save during host writes");}
static void bindPending(){Fixture f;HostLaneBus bus;HostRuntime h(f,48000,&bus);
    check(h.append(0)==R::accepted,"append pending fixture");RackState initial;check(h.bindingSnapshot(initial)&&h.syncAutomationBindings({},initial),"publish initial unbound graph");settle(h,2,2);
    RackState s;check(h.snapshot(s),"snapshot before assignment");const auto m=s.modules[0];LaneIdentity identity{m.id,m.type,m.imageHash,1};AutomationLanes lanes;
    check(h.parameter(m.id,1,8.f)==R::accepted,"optimistic invalid setter request");
    check(!h.bindingSnapshotFor(identity,s),"cannot bind unconfirmed optimistic value");
    check(!lanes.find(identity),"no lane consumed by unconfirmed request");settle(h,2,2);
    check(h.consumeParameterFailure(),"setter rejection observed");
    check(h.bindingSnapshotFor(identity,s)&&s.modules[0].parameters[0].value==2.f,"confirmed seed after rejection");
    check(lanes.bind(identity,s)==0&&h.syncAutomationBindings(lanes,s)&&bus.get(0)==.25f,"host seed matches audible DSP");
    check(bus.set(0,.5f),"host input after assignment");settle(h,4,2);
    check(h.snapshot(s)&&s.modules[0].parameters[0].value==4.f,"bound state matches PCM");
    LaneIdentity second{m.id,m.type,m.imageHash,2};check(h.parameter(m.id,2,6.f)==R::accepted&&!h.bindingSnapshotFor(second,s),"valid pending request also waits for confirmation");
    settle(h,4,6);check(h.bindingSnapshotFor(second,s)&&lanes.bind(second,s)==1&&h.syncAutomationBindings(lanes,s)&&bus.get(1)==.75f,"accepted request confirmed before binding");
    std::puts("binding pending/rejected and accepted setter: exact PCM, correct host seed, no consumed lane PASS");
}
static void globalsAndMigration(){Fixture f;HostLaneBus bus;HostRuntime h(f,48000,&bus);auto lanes=setup(h);settle(h,2,2);
    const auto set=[&](float v){const std::array<HostLaneBus::Write,4> group{{{0,v},{1,v},{HostLaneBus::masterSlot,v},{HostLaneBus::bypassSlot,v<.5f?0.f:1.f}}};return bus.setBatch(group);};
    check(set(.375f),"initial group");
    // Deterministic interleaving: the real save creates disposable instances
    // AFTER capturing desired values. The test backend changes all four host
    // values at that exact point. A late global read cannot pass this oracle.
    std::vector<std::uint8_t> forced;HostLaneBus::Globals forcedGlobals;
    f.changeOnCreate=&bus;check(h.save(forced,{},&forcedGlobals)&&!f.changeOnCreate,"forced concurrent write observed");
    RackState forcedState;check(RackStateCodec::decode(forced,[&](const ModuleState& m){return f.validates(m);},forcedState),"forced state decode");
    check(forcedState.masterWet==.375f&&forcedState.modules[0].parameters[0].value==3.f&&forcedGlobals.master==.375f&&forcedGlobals.bypass==0.f&&bus.get(HostLaneBus::masterSlot)==.625f,"late global read must not mix generations");
    check(set(.25f),"reset initial group");
    std::atomic<bool> done=false,failed=false;
    std::thread writer([&]{for(unsigned i=0;i<80000;++i){if(!set(i%2==0?.375f:.625f))failed=true;if(i%64==0)std::this_thread::sleep_for(std::chrono::microseconds(1));}done=true;});
    unsigned saved=0,busy=0,invalid=0;std::vector<std::uint8_t> bytes,project;
    while(!done.load()){HostLaneBus::Globals g;auto previous=bytes;if(!h.save(bytes,{},&g)){check(bytes==previous,"busy save transactional");++busy;continue;}
        check(ProjectCodec::encode(920,600,g.bypass>=.5f,bytes,lanes,project),"global state encoded");ProjectState state;check(ProjectCodec::decode(project,state),"global state decoded");
        const auto v=state.rack.masterWet;
        if(state.rack.modules[0].parameters[0].value!=8*v||state.rack.modules[0].parameters[1].value!=8*v||state.bypass!=(v>=.5f))++invalid;
        ++saved;
    }
    writer.join();std::printf("all host state: %u coherent saves, %u busy, %u impossible combinations\n",saved,busy,invalid);check(!failed&&saved>=100&&invalid==0,"globals and lanes coherent");
    HostLaneBus::Input old;check(bus.captureInput(old),"old host block capture");
    check(h.save(bytes),"save old runtime");HostRuntime replacement(f,96000,&bus);check(replacement.restore(bytes)==R::accepted,"create replacement runtime");
    check(set(.75f),"accepted write during migration");RackState state;check(replacement.bindingSnapshot(state)&&replacement.syncAutomationBindings(lanes,state,true,true),"preserve latest across rate migration");
    settle(replacement,6,6);check(replacement.snapshot(state)&&state.modules[0].parameters[0].value==6.f,"latest migrated PCM and state");
    const std::array<HostLaneBus::Write,2> stale{{{0,.125f,old.revisions[0]},{HostLaneBus::masterSlot,.125f,old.revisions[HostLaneBus::masterSlot]}}};
    check(!bus.setBatch(stale)&&bus.get(0)==.75f&&bus.get(HostLaneBus::masterSlot)==.75f,"old revision batch rejected before writes");
    check(replacement.restore(bytes)==R::accepted&&replacement.bindingSnapshot(state)&&replacement.syncAutomationBindings(lanes,state,false,false,HostLaneBus::Globals{.25f,0.f}),"new project publication");
    check(!bus.setBatch(stale)&&bus.get(HostLaneBus::masterSlot)==.25f,"old global queue cannot overwrite recall");
    std::puts("sample-rate migration and stale generation fences PASS");
}
int main(int argc,char** argv){if(argc==1||std::string_view(argv[1])=="globals")globalsAndMigration();if(argc==1||std::string_view(argv[1])=="binding")bindPending();if(argc==1||std::string_view(argv[1])=="recovery")recovery();if(argc==1||std::string_view(argv[1])=="save"){concurrentSave(false);concurrentSave(true);}}
