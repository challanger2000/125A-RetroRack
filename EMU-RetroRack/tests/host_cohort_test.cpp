#include "HostRuntime.hpp"
#include "TransitionFixture.hpp"
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <string_view>
using namespace retrorack;
static void check(bool b,const char* why){if(!b){std::fprintf(stderr,"%s\n",why);std::exit(1);}}
struct Rig {
    HostLaneBus bus;
    test::TransitionFixture fixture;
    HostRuntime runtime{fixture,48000,&bus};
    void recall(std::uint64_t id,float gain,float master,bool bind=true){
        RackState s;s.nextId=id+1;s.masterWet=master;
        auto m=fixture.effects()[0].defaults();m.id=id;m.parameters[0].value=gain;s.modules.push_back(m);
        std::vector<std::uint8_t> bytes;check(RackStateCodec::encode(s,[&](const ModuleState& mod){return fixture.validates(mod);},bytes),"recall encode");
        check(runtime.restore(bytes)==HostRuntime::Result::accepted,"recall accepted");AutomationLanes lanes;
        if(bind)check(lanes.bind({id,m.type,m.imageHash,1},s)==0,"recall lane");
        check(runtime.syncAutomationBindings(lanes,s,false,false,HostLaneBus::Globals{master,0}),"recall publish");
        runtime.collect();
    }
    using Block=std::array<float,128>;
    Block render(int frames=64,const HostLaneBus::Batch* captured=nullptr){
        float l[64],r[64];std::fill_n(l,frames,1.f);std::fill_n(r,frames,-2.f);runtime.processHost(l,r,static_cast<std::size_t>(frames),{},false,captured);
        Block b{};for(int i=0;i<frames;++i){const auto k=static_cast<std::size_t>(2*i);b[k]=l[i];b[k+1]=r[i];}return b;
    }
    void exact(float v){const auto b=render();for(std::size_t i=0;i<64;++i)check(b[2*i]==v&&b[2*i+1]==-2*v,"exact stereo block");}
    void settle(float v){for(int i=0;i<4;++i)(void)render();exact(v);}
    void state(std::uint64_t id,float gain,float master){RackState s;check(runtime.snapshot(s)&&s.modules.size()==1&&s.modules[0].id==id&&s.modules[0].parameters[0].value==gain&&s.masterWet==master,"coherent snapshot");std::vector<std::uint8_t> b;HostLaneBus::Globals globals;check(runtime.save(b,{},&globals)&&RackStateCodec::decode(b,[&](const ModuleState& m){return fixture.validates(m);},s)&&s.modules[0].id==id&&s.modules[0].parameters[0].value==gain&&s.masterWet==master&&globals.master==master,"coherent save");}
};
static void tripleRecall(){
    Rig rig;rig.recall(1,2,.25f);rig.settle(1.25f);
    rig.recall(2,3,.25f);(void)rig.render();
    rig.recall(3,5,.75f);const std::array<HostLaneBus::Write,1> pulse{{{0,.875f}}};HostLaneBus::Batch capture;
    check(rig.bus.commitAudio(pulse,&capture)==HostLaneBus::Commit::accepted,"C pulse accepted");
    const auto b=rig.render(64,&capture);check(b[126]==1.5f&&b[127]==-3.f,"B uses B master");rig.state(3,7,.75f);
    check(rig.bus.set(0,.625f),"pulse ends");const auto p=rig.render();
    for(std::size_t i=0;i<64;++i){const float t=static_cast<float>(i)/63.f;const auto expected=mixFinite(1.5f,5.5f,t);check(p[2*i]==expected&&p[2*i+1]==-2*expected,"C impulse audible with explicit transition envelope");}
    rig.exact(4);rig.state(3,5,.75f);std::puts("ordered A/B/C recall: exact B 1.5, C pulse endpoint 5.5, C final 4");
}
static void pinnedRecall(){
    Rig rig;rig.recall(1,2,1);rig.settle(2);rig.recall(2,3,1);HostLaneBus::Batch capture;
    const std::array<HostLaneBus::Write,1> pulse{{{0,.875f}}};check(rig.bus.commitAudio(pulse,&capture)==HostLaneBus::Commit::accepted,"pinned pulse accepted");
    for(std::uint64_t id=3;id<80;++id)rig.recall(id,5,.75f);
    auto old=rig.render(64,&capture);for(std::size_t i=0;i<64;++i)check(old[2*i]==2&&old[2*i+1]==-4,"already rendered output preserved");
    auto p=rig.render();for(std::size_t i=0;i<64;++i){const float expected=mixFinite(2,7,static_cast<float>(i)/63.f);check(p[2*i]==expected&&p[2*i+1]==-2*expected,"pinned original cohort survives later recalls");}
    auto next=rig.render();check(next[126]==4&&next[127]==-8,"latest published graph active with own master");rig.exact(4);rig.state(79,5,.75f);std::puts("77 superseding recalls after capture: captured pulse survives, latest graph follows");
}
static void partial(bool bound){
    Rig rig;rig.recall(1,2,1,bound);rig.settle(2);(void)rig.render(32);
    if(bound)check(rig.bus.set(0,.75f),"bound edit");else check(rig.runtime.parameter(1,1,6)==HostRuntime::Result::accepted,"unbound edit");
    (void)rig.render(32);rig.exact(2);rig.exact(6);rig.state(1,6,1);std::printf("%s midquantum edit: 2 then 6\n",bound?"bound":"unbound");
}
static void snapshots(){
    Rig rig;rig.recall(1,2,.25f);rig.settle(1.25f);
    std::atomic<bool> done=false;std::atomic<unsigned> bad=0;
    std::thread writer([&]{for(int i=0;i<40000;++i){const float v=i%2?.75f:.25f;const std::array<HostLaneBus::Write,2> group{{{0,v},{HostLaneBus::masterSlot,v}}};if(!rig.bus.setBatch(group))++bad;if(i%16==0)std::this_thread::yield();}done=true;});
    unsigned reads=0,busy=0,mixed=0;while(!done){RackState s;if(!rig.runtime.snapshot(s)){++busy;continue;}++reads;if(s.modules[0].parameters[0].value!=8*s.masterWet)++mixed;}
    writer.join();std::printf("coherent UI snapshots: %u reads, %u busy, %u mixed, %u writer failures\n",reads,busy,mixed,bad.load());check(reads>=100&&mixed==0&&bad==0,"coherent snapshots under automation");
}
static void concurrentRecalls(){
    Rig rig;rig.recall(1,2,.25f);rig.settle(1.25f);
    std::atomic<bool> stop=false;std::atomic<unsigned> calls=0,bad=0;
    std::thread audio([&]{while(!stop){auto b=rig.render();if(b[126]!=1.25f&&b[126]!=4.f)++bad;for(std::size_t i=0;i<64;++i)if(!std::isfinite(b[2*i])||b[2*i+1]!=-2*b[2*i]){++bad;break;}++calls;}});
    while(calls.load()<10)std::this_thread::yield();
    for(std::uint64_t id=2;id<4002;++id){const bool a=id%2==1;rig.recall(id,a?2.f:5.f,a?.25f:.75f);}
    stop=true;audio.join();std::printf("4000 competing recalls, %u audio quanta, %u wrong PCM blocks\n",calls.load(),bad.load());check(calls>=10&&bad==0,"cohort lifetime and PCM under concurrent graph publication");
    rig.settle(1.25f);rig.state(4001,2,.25f);
}
struct TriggerModule final:RackModule {
    float gain=2;
    TriggerModule():RackModule(1){}
    bool trigger(std::uint32_t key)noexcept override{if(key!=2)return false;gain=6;return true;}
    void render(QuantumStream::Block& b)noexcept override{for(auto& x:b)x*=gain;}
};
static void triggerBoundary(){
    RackCore core;RackStream stream(core);auto module=std::make_shared<TriggerModule>();
    check(module->initializeValues(1,{}),"trigger module identity");auto graph=std::make_unique<RackGraph>();graph->entries.push_back({module,false});check(core.submit(graph)==RackCore::Submit::accepted,"trigger fixture graph");
    auto render=[&](std::size_t n){QuantumStream::Block b{};for(std::size_t i=0;i<n;++i){b[2*i]=1;b[2*i+1]=-2;}check(stream.process(std::span(b).first(2*n)),"trigger stream");return b;};
    (void)render(64);(void)render(64);(void)render(32);check(module->requestTrigger(2,core.triggerTimeline()),"trigger mid quantum");(void)render(32);
    auto first=render(64),next=render(64);for(std::size_t i=0;i<64;++i)check(first[2*i]==2&&first[2*i+1]==-4&&next[2*i]==6&&next[2*i+1]==-12,"trigger not retroactive");std::puts("trigger midquantum: 2 then 6");
}
static void pinnedUnbound(){
    Rig rig;rig.recall(1,2,1,false);rig.settle(2);
    HostLaneBus::Batch captured;check(rig.bus.capture(captured),"capture old unbound cohort");
    check(rig.runtime.parameter(1,1,6)==HostRuntime::Result::accepted,"later unbound request");
    auto old=rig.render(64,&captured);for(std::size_t i=0;i<64;++i)check(old[2*i]==2&&old[2*i+1]==-4,"prior delayed output intact");
    rig.exact(2);rig.exact(6);rig.state(1,6,1);std::puts("unbound request after capture: captured 2 then new 6");
}
static void bypassCohort(){
    Rig rig;rig.recall(1,2,1);rig.settle(2);
    check(rig.bus.setControlValue(HostLaneBus::bypassSlot,1),"bypass input cohort");
    rig.exact(2);auto fade=rig.render();
    for(std::size_t i=0;i<64;++i){const auto gain=1.f+static_cast<float>(63-i)/64.f;check(fade[2*i]==gain&&fade[2*i+1]==-2*gain,"bypass fade delayed exactly one quantum");}
    rig.exact(1);
    // Recall a different graph while fully bypassed. Dry must be transparent,
    // not a held sample or a fade from another project's processed signal.
    RackState s;s.nextId=3;s.masterWet=.75f;auto m=rig.fixture.effects()[0].defaults();m.id=2;m.parameters[0].value=5;s.modules.push_back(m);
    std::vector<std::uint8_t> bytes;check(RackStateCodec::encode(s,[&](const ModuleState& mod){return rig.fixture.validates(mod);},bytes),"bypassed recall encode");
    check(rig.runtime.restore(bytes)==HostRuntime::Result::accepted,"bypassed recall");AutomationLanes lanes;
    check(rig.runtime.syncAutomationBindings(lanes,s,false,false,HostLaneBus::Globals{.75f,1}),"bypassed publication");
    float l[64],r[64];auto signal=[](std::size_t i){return static_cast<float>(static_cast<int>(i)-32)/64.f;};
    for(int q=0;q<3;++q){for(std::size_t i=0;i<64;++i){l[i]=signal(i);r[i]=-2*l[i];}rig.runtime.processHost(l,r,64);if(q)for(std::size_t i=0;i<64;++i)check(l[i]==signal(i)&&r[i]==-2*l[i],"fully bypassed graph change is exact delayed dry");}
    std::puts("host bypass: exact delayed ramp and transparent dry during graph replacement");
}
static void signalTransition(){
    // Nonstationary broadband-like deterministic waveform with independent
    // stereo channels, not a constant gain sentinel. An identity graph
    // replacement must never freeze/smear its dry input waveform.
    Rig rig;rig.recall(1,1,1);rig.settle(1);
    using Block=std::array<float,128>;Block previous{};unsigned errors=0;
    auto sample=[](int n,int channel){const double t=static_cast<double>(n)/48000.;return static_cast<float>(.22*std::sin(2*3.141592653589793*173*t)+.13*std::sin(2*3.141592653589793*(channel?2711:3821)*t)+((n%97)==0?.3:0));};
    for(int q=0;q<32;++q){
        if(q&&q%3==0)rig.recall(static_cast<std::uint64_t>(q+1),1,1);
        float left[64],right[64];Block input;
        for(int i=0;i<64;++i){const auto k=static_cast<std::size_t>(i)*2;input[k]=left[i]=sample(q*64+i,0);input[k+1]=right[i]=sample(q*64+i,1);}
        rig.runtime.processHost(left,right,64);
        if(q)for(std::size_t i=0;i<64;++i)if(left[i]!=previous[2*i]||right[i]!=previous[2*i+1])++errors;
        previous=input;
    }
    std::printf("identity recalls with nonstationary stereo: %u incorrect samples (3968 checked)\n",errors);check(errors==0,"identity graph change must preserve dry waveform exactly");
    // Check an abrupt transition from high to low gain at arbitrary phase:
    // evaluate all samples against the independently specified residual mix.
    Rig wet;wet.recall(1,2,1);wet.settle(2);Block before{},after{};
    auto render=[&](int n,Block& input){float l[64],r[64];for(int i=0;i<64;++i){const auto k=static_cast<std::size_t>(i)*2;input[k]=l[i]=sample(n+i,0);input[k+1]=r[i]=sample(n+i,1);}wet.runtime.processHost(l,r,64);Block result;for(std::size_t i=0;i<64;++i){result[2*i]=l[i];result[2*i+1]=r[i];}return result;};
    (void)render(0,before);wet.recall(2,.5f,1);(void)render(64,after);Block unused{};auto transition=render(128,unused);
    double maxError=0.;for(std::size_t frame=0;frame<64;++frame)for(std::size_t ch=0;ch<2;++ch){const auto i=frame*2+ch;const double t=static_cast<double>(frame)/63.;const double expected=after[i]+(1-t)*before[126+ch]+t*(-.5*after[i]);maxError=std::max(maxError,std::abs(static_cast<double>(transition[i])-expected));}
    std::printf("residual transition on varying stereo: max oracle error %.9g\n",maxError);check(maxError<1e-6,"nonstationary residual transition oracle");
}
static void publicationRollback(){
    Rig rig;rig.recall(1,2,1);rig.settle(2);
    RackState prior;check(rig.runtime.snapshot(prior),"prior published state");AutomationLanes oldLanes;
    check(oldLanes.bind({1,prior.modules[0].type,prior.modules[0].imageHash,1},prior)==0,"prior lane");
    RackState candidate=prior;candidate.nextId=3;candidate.modules[0].id=2;candidate.modules[0].parameters[0].value=5;
    std::vector<std::uint8_t> bytes;check(RackStateCodec::encode(candidate,[&](const ModuleState& m){return rig.fixture.validates(m);},bytes),"candidate encode");
    check(rig.runtime.restore(bytes)==HostRuntime::Result::accepted,"prepare recall");
    check(!rig.runtime.syncAutomationBindings(oldLanes,candidate),"reject invalid route for prepared graph");
    rig.state(1,2,1);rig.exact(2);rig.exact(2);
    check(rig.bus.set(0,.75f),"old route still active");rig.exact(2);rig.exact(6);rig.state(1,6,1);
    std::puts("failed route publication restores exact prior graph/model and live route");
}
int main(int argc,char** argv){auto mode=argc>1?std::string_view(argv[1]):std::string_view("all");if(mode=="all"||mode=="recall")tripleRecall();if(mode=="all"||mode=="pin")pinnedRecall();if(mode=="all"||mode=="partial"){partial(true);partial(false);}if(mode=="all"||mode=="snapshot")snapshots();if(mode=="all"||mode=="stress")concurrentRecalls();if(mode=="all"||mode=="trigger")triggerBoundary();if(mode=="all"||mode=="bypass")bypassCohort();if(mode=="all"||mode=="unbound")pinnedUnbound();if(mode=="all"||mode=="signal")signalTransition();if(mode=="all"||mode=="rollback")publicationRollback();}
