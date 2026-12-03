#include "RackSession.hpp"
#include <cstdio>
#include <cstdlib>
#include <thread>
using namespace retrorack;
static void check(bool b,const char* why){if(!b){std::fprintf(stderr,"%s\n",why);std::exit(1);}}
struct Effect final: RackModule {
    float gain,offset;
    explicit Effect(const ModuleState& m):RackModule(m.id),gain(m.parameters[0].value),offset(m.parameters[1].value){}
    bool setParameter(std::uint32_t key,float v) noexcept override {
        if(!std::isfinite(v)||v<0||v>8)return false;
        if(key==3)gain=v;else if(key==8)offset=v;else return false;return true;
    }
    void render(QuantumStream::Block& b) noexcept override {for(auto& x:b)x=x*gain+offset;}
};
static bool catalog(const ModuleState& m){return m.type[0]==1&&m.imageHash[0]==2&&m.parameters.size()==2&&m.parameters[0].key==3&&m.parameters[1].key==8;}
static auto factory(const ModuleState& m){return std::make_shared<Effect>(m);}
static auto run(RackCore& r,std::span<const ControlPoint> controls={}){QuantumStream::Block b;b.fill(1);auto report=r.renderQuantum(b,controls);check(report.accepted==controls.size()&&report.rejected==0,"controls not accepted");return b;}
static bool all(const QuantumStream::Block& b,float x){for(float s:b)if(s!=x)return false;return true;}
static auto bytes(const RackState& state){std::vector<std::uint8_t>b;check(RackStateCodec::encode(state,catalog,b),"fixture encode");return b;}
int main(){using R=RackSession::Result;RackCore core;RackSession session(core);
    ModuleState a;a.type[0]=1;a.imageHash[0]=2;a.parameters={{3,2},{8,0}};auto b=a;b.parameters={{3,1},{8,3}};
    check(session.append(a,catalog,factory)==R::accepted&&all(run(core),2),"A");core.collect();
    check(session.append(b,catalog,factory)==R::accepted,"B");run(core);check(run(core)[126]==5,"B activation");core.collect();
    std::array<ControlPoint,2> points{{{2,1,3,4},{2,2,8,2}}};
    check(all(run(core,points),6),"live update PCM");
    RackState live;check(session.snapshot(live)&&live.modules[0].parameters[0].value==4&&live.modules[1].parameters[1].value==2,"live snapshot");
    check(session.reorder(2,0)==R::accepted,"reorder");
    RackState pending;check(session.snapshot(pending)&&pending.modules[0].id==2&&pending.modules[0].parameters[1].value==2&&pending.modules[1].parameters[0].value==4,"pending reorder values");
    run(core);check(run(core)[126]==12,"reordered live PCM");core.collect();
    std::vector<std::uint8_t> saved;check(session.save(catalog,saved),"live save");
    RackCore fresh;RackSession reopened(fresh);check(reopened.restore(saved,catalog,factory)==R::accepted&&all(run(fresh),12),"fresh live recall PCM");
    // Same public IDs on restore must not pick up a retired incarnation's live values.
    auto old=session.state();check(session.restore(bytes(old),catalog,factory)==R::accepted,"restore same IDs");
    check(session.snapshot(pending)&&pending==old,"old incarnation leaked into pending restore");run(core);check(run(core)[126]==8,"replacement PCM");core.collect();
    // Alternate two complete tuples across two modules. A reader must never see
    // a hybrid, even while the audio thread publishes as fast as possible.
    auto tupleA=old,tupleB=old;
    tupleA.modules[0].parameters[1].value=1;tupleA.modules[1].parameters[0].value=2;
    tupleB.modules[0].parameters[1].value=3;tupleB.modules[1].parameters[0].value=4;
    std::array<ControlPoint,2> pa{{{4,2,8,1},{4,1,3,2}}},pb{{{4,2,8,3},{4,1,3,4}}};
    check(all(run(core,pa),4),"tuple A baseline");
    std::atomic<bool> start{false},done{false};
    std::thread audio([&]{while(!start.load(std::memory_order_acquire))std::this_thread::yield();for(unsigned i=0;i<100000;++i)check(all(run(core,i%2?pb:pa),i%2?16.f:4.f),"concurrent PCM");done.store(true,std::memory_order_release);});
    start.store(true,std::memory_order_release);unsigned reads=0;
    do {RackState actual;check(session.save(catalog,saved)&&RackStateCodec::decode(saved,catalog,actual),"concurrent save rejected");check(actual==tupleA||actual==tupleB,"torn state tuple");++reads;}while(!done.load(std::memory_order_acquire));
    audio.join();check(session.snapshot(live)&&live==tupleB,"last completed batch not saved");
    check(reads>0,"no concurrent reads");std::printf("100000 batches, %u coherent saves; live recall and incarnation isolation PASS\n",reads);
}
