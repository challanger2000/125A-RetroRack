#include "HostRuntime.hpp"
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <thread>
using namespace retrorack;
static void check(bool ok,const char* msg){if(!ok){std::fprintf(stderr,"%s\n",msg);std::exit(1);}}
struct QuantumFixtureModule final:RackModule {
    HostLaneBus& bus;
    float gain;
    bool switchOnRender;
    QuantumFixtureModule(const ModuleState& m,HostLaneBus& b,bool change):RackModule(m.id),bus(b),gain(m.parameters[0].value),switchOnRender(change){}
    bool setParameter(std::uint32_t key,float v)noexcept override{if(key!=1)return false;gain=v;return true;}
    void render(QuantumStream::Block& samples)noexcept override {
        for(auto& x:samples)x*=gain;
        if(std::exchange(switchOnRender,false)){
            // Deterministic independent control write INSIDE first render.
            const std::array<HostLaneBus::Write,2> group{{{0,.75f},{HostLaneBus::masterSlot,.75f}}};
            check(bus.setControlBatch(group),"publish group at end of first DSP render");
        }
    }
};
struct QuantumFixture final:Backend {
    HostLaneBus& bus;
    bool switchOnRender;
    std::vector<EffectDescription> list;
    explicit QuantumFixture(HostLaneBus& b,bool change=false):bus(b),switchOnRender(change){EffectDescription e;e.type[0]=1;e.imageHash[0]=2;e.name="Gain";e.parameters.push_back({{1,ParameterKind::continuous,0,8,2,0,0},"Gain","",{}});list.push_back(e);}
    const std::vector<EffectDescription>& effects()const noexcept override{return list;}
    std::shared_ptr<RackModule> create(const ModuleState& m,int)override{return std::make_shared<QuantumFixtureModule>(m,bus,switchOnRender);}
    bool supportsRate(int r)const noexcept override{return r==48000;}
};
static void bind(HostRuntime& h){RackState s;check(h.append(0)==HostRuntime::Result::accepted&&h.snapshot(s),"append fixture");AutomationLanes lanes;const auto& m=s.modules[0];check(lanes.bind({m.id,m.type,m.imageHash,1},s)==0&&h.syncAutomationBindings(lanes,s),"bind gain");}
using Pcm=std::array<float,384>;
static Pcm partition(bool split){HostLaneBus bus;QuantumFixture fixture(bus,true);HostRuntime h(fixture,48000,&bus);bind(h);check(bus.setControlValue(HostLaneBus::masterSlot,.25f),"master seed");std::array<float,192> l{},r{};l.fill(1);r.fill(-2);
    auto process=[&](int at,int n){h.processHost(l.data()+at,r.data()+at,static_cast<std::size_t>(n));};
    if(split){process(0,64);process(64,128);}else process(0,192);
    RackState state;check(h.snapshot(state)&&state.modules[0].parameters[0].value==6.f&&bus.get(HostLaneBus::masterSlot)==.75f,"same final host state");
    Pcm pcm{};for(std::size_t i=0;i<l.size();++i){pcm[2*i]=l[i];pcm[2*i+1]=r[i];}return pcm;
}
static void capturedGroup(){HostLaneBus bus;QuantumFixture fixture(bus);HostRuntime h(fixture,48000,&bus);bind(h);HostLaneBus::Batch captured;
    const std::array<HostLaneBus::Write,2> audio{{{0,.75f},{HostLaneBus::masterSlot,.75f}}},control{{{0,.5f},{HostLaneBus::masterSlot,.5f}}};
    check(bus.commitAudio(audio,&captured)==HostLaneBus::Commit::accepted&&captured.globals.master==.75f,"coherent audio commit and capture");
    check(bus.setControlBatch(control),"later control transaction before render");
    float l[192],r[192];std::fill_n(l,192,1.f);std::fill_n(r,192,-2.f);h.processHost(l,r,192,{},false,&captured);
    check(l[127]==4.75f&&r[127]==-9.5f&&l[191]==2.5f&&r[191]==-5.f,"captured quantum cannot be overwritten by later control write");
}
static void contendedPcm(){HostLaneBus bus;QuantumFixture fixture(bus);HostRuntime h(fixture,48000,&bus);bind(h);std::atomic<bool> stop=false;std::atomic<unsigned> writes=0;
    std::thread controller([&]{while(!stop.load()){check(bus.setControlValue(143,.5f),"valid controller write");++writes;}});
    while(writes.load()==0)std::this_thread::yield();
    constexpr unsigned calls=10000;
    unsigned faults=0;float expected=0;
    for(unsigned i=0;i<calls;++i){const float n=i%2?.75f:.5f;HostLaneBus::Input initial{};HostLaneBus::Batch captured{};
        if(!bus.captureInput(initial)){++faults;continue;}
        const std::array<HostLaneBus::Write,2> group{{{0,n,initial.revisions[0]},{HostLaneBus::masterSlot,1.f,initial.revisions[HostLaneBus::masterSlot]}}};
        if(bus.commitAudio(group,&captured)!=HostLaneBus::Commit::accepted){++faults;continue;}
        float l[64],r[64];std::fill_n(l,64,1.f);std::fill_n(r,64,-2.f);h.processHost(l,r,64,{},false,&captured);
        for(std::size_t k=0;k<64;++k)if(l[k]!=expected||r[k]!=-2*expected){++faults;break;}
        expected=n*8;if(i%64==0)std::this_thread::yield();
    }
    stop=true;controller.join();std::printf("%u valid audio groups, %u concurrent control writes, %u PCM/commit failures\n",calls,writes.load(),faults);check(faults==0&&writes.load()>=100,"contended valid automation must be accepted and audible on time");
}
int main(){const auto whole=partition(false),split=partition(true);check(whole==split&&whole[382]==4.75f&&whole[383]==-9.5f,"host partition must not change accepted PCM");std::printf("whole[191] = %.8g, split[191] = %.8g, exact stereo\n",whole[382],split[382]);capturedGroup();contendedPcm();}
