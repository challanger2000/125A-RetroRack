#include "RackCore.hpp"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <thread>
using namespace retrorack;
static void check(bool ok, const char* msg) { if (!ok) { std::fprintf(stderr,"%s\n",msg); std::exit(1); } }
struct TestModule final : RackModule {
    float mul, add;
    int calls = 0;
    std::atomic<int>* destroyed;
    const std::thread::id owner = std::this_thread::get_id();
    TestModule(std::uint64_t id, float m, float a, std::atomic<int>* d=nullptr) : RackModule(id),mul(m),add(a),destroyed(d) {}
    ~TestModule() override { if (destroyed) { check(std::this_thread::get_id()==owner,"destruction off control thread"); ++*destroyed; } }
    void render(QuantumStream::Block& b) noexcept override { ++calls; for(auto& x:b) x=x*mul+add; }
};
static auto graph(std::initializer_list<RackEntry> entries, float mix=1) {
    return std::make_unique<RackGraph>(RackGraph{std::vector<RackEntry>(entries),mix});
}
static void submit(RackCore& r, std::unique_ptr<RackGraph> g) { check(r.submit(g)==RackCore::Submit::accepted && !g,"submit"); }
static QuantumStream::Block run(RackCore& r, float x=1) { QuantumStream::Block b; b.fill(x); r.renderQuantum(b); return b; }
static bool all(const QuantumStream::Block& b,float x) { for(auto s:b) if(s!=x)return false; return true; }
int main() {
    RackCore r;
    check(all(run(r),1),"empty identity");
    auto a=std::make_shared<TestModule>(1,2,0), b=std::make_shared<TestModule>(2,1,3);
    submit(r,graph({{a},{b}}));
    check(all(run(r),5),"serial order A B");
    r.collect();
    submit(r,graph({{b},{a}}));
    check(all(run(r),8) && a->calls==2 && b->calls==2,"reorder identity and DSP lifetime");
    r.collect();
    auto duplicate=graph({{a},{a}}); check(r.submit(duplicate)==RackCore::Submit::invalid && duplicate,"duplicate ID");
    auto invalid=graph({{a}},std::numeric_limits<float>::quiet_NaN()); check(r.submit(invalid)==RackCore::Submit::invalid && invalid,"NaN mix");
    auto oversized=std::make_unique<RackGraph>();
    for (unsigned i=0;i<65;++i) oversized->entries.push_back({std::make_shared<TestModule>(1000+i,1,0)});
    check(r.submit(oversized)==RackCore::Submit::invalid && oversized,"resource cap");
    auto missing=graph({{nullptr}}); check(r.submit(missing)==RackCore::Submit::invalid,"null module");
    check(all(run(r),8),"invalid graph rollback");
    submit(r,graph({{b},{a,true}}));
    auto busy=graph({{a}}); check(r.submit(busy)==RackCore::Submit::busy && busy,"busy graph must retain ownership");
    auto fade=run(r); check(fade[0]==4+4*63.0f/64 && fade[126]==4 && fade[0]==fade[1],"stereo bypass ramp");
    check(all(run(r),4) && a->calls==5,"warm bypass");
    // Accepted pending update cannot overwrite retirement. It must apply after collect.
    check(r.submit(busy)==RackCore::Submit::accepted && !busy,"second submit");
    check(all(run(r),4),"retirement fence");
    r.collect(); fade=run(r); check(fade[126]==2 && fade[0]==1+1.0f/64,"warm reenable ramp");
    r.collect();
    auto longGraph=std::make_unique<RackGraph>();
    std::vector<std::shared_ptr<TestModule>> modules;
    for (unsigned i=0;i<12;++i) { modules.push_back(std::make_shared<TestModule>(100+i,1,1)); longGraph->entries.push_back({modules.back()}); }
    submit(r,std::move(longGraph)); check(all(run(r),13),"12 distinct instances");
    for(auto& m:modules) check(m->calls==1,"each instance rendered once");
    r.collect();
    auto dry=std::make_unique<RackGraph>(); for(auto& m:modules) dry->entries.push_back({m}); dry->masterWet=0;
    submit(r,std::move(dry)); fade=run(r); check(fade[126]==1 && all(run(r),1),"master dry and ramp endpoint");
    for(auto& m:modules) check(m->calls==3,"master wet path remains warm");
    r.collect();
    // Separate thread: ownership changes and destruction stay on the control side.
    std::atomic<int> destroyed{0}; std::atomic<bool> stop{false}; RackCore concurrent;
    std::thread audio([&]{ while(!stop.load(std::memory_order_acquire)) { auto out=run(concurrent); check(all(out,1)||all(out,2),"torn graph PCM"); } });
    for(unsigned i=0;i<10000;++i) {
        auto next=graph({{std::make_shared<TestModule>(i+1,1,i%2,&destroyed)}});
        while(concurrent.submit(next)==RackCore::Submit::busy){ concurrent.collect(); std::this_thread::yield(); }
        concurrent.collect();
    }
    stop.store(true,std::memory_order_release); audio.join(); concurrent.collect();
    check(destroyed.load()>=9998 && destroyed.load()<=10000,"retirement progress");
    std::puts("rack serial PCM, identity, 12 modules, bypass/mix, rejection, 10000 publications PASS");
}
