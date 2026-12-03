#include "RackSession.hpp"
#include <cstdio>
#include <cstdlib>
using namespace retrorack;
static void check(bool b, const char* why) { if (!b) { std::fprintf(stderr,"%s\n",why); std::exit(1); } }
struct Effect final : RackModule {
    float mul, add;
    explicit Effect(const ModuleState& m) : RackModule(m.id), mul(m.parameters[0].value), add(m.parameters[1].value) {}
    void render(QuantumStream::Block& b) noexcept override { for (auto& x:b) x=x*mul+add; }
};
static bool catalog(const ModuleState& m) {
    return m.type[0]==1 && m.imageHash[0]==2 && m.parameters.size()==2 && m.parameters[0].key==3 && m.parameters[1].key==8;
}
static auto factory(const ModuleState& m) { return std::make_shared<Effect>(m); }
static auto bytes(const RackState& s) { std::vector<std::uint8_t> b; check(RackStateCodec::encode(s,catalog,b),"fixture encoding"); return b; }
static auto run(RackCore& r) { QuantumStream::Block b; b.fill(1); r.renderQuantum(b); return b; }
static bool all(const QuantumStream::Block& b,float x) { for(auto s:b) if(s!=x)return false; return true; }
int main() {
    using R=RackSession::Result;
    ModuleState a; a.id=7; a.type[0]=1; a.imageHash[0]=2; a.parameters={{3,2},{8,0}};
    auto b=a; b.id=9; b.parameters={{3,1},{8,3}};
    RackState ab{10,0.5f,{a,b}}, ba{10,0.5f,{b,a}};
    auto abBytes=bytes(ab), baBytes=bytes(ba);
    RackCore core; RackSession session(core);
    check(session.restore(abBytes,catalog,factory)==R::accepted && session.state()==ab && !session.active(),"accept not yet active");
    std::vector<std::uint8_t> saved;
    check(session.save(catalog,saved)&&saved==abBytes,"save accepted pending state");
    check(session.restore(baBytes,catalog,factory)==R::busy && session.state()==ab && session.generation()==1,"busy rollback");
    check(all(run(core),3) && session.active(),"first block restored master and serial PCM");
    core.collect();
    auto failsSecond=[&](const ModuleState& m)->std::shared_ptr<Effect>{if(m.id==7)return {};return factory(m);};
    check(session.restore(baBytes,catalog,failsSecond)==R::factoryFailed && session.state()==ab && all(run(core),3),"second module failure rollback PCM");
    auto wrongId=[](ModuleState m){++m.id;return factory(m);};
    check(session.restore(baBytes,catalog,wrongId)==R::factoryFailed && session.state()==ab,"wrong identity");
    auto throwing=[](const ModuleState&)->std::shared_ptr<Effect>{throw 1;};
    check(session.restore(baBytes,catalog,throwing)==R::factoryFailed && session.state()==ab,"factory exception");
    auto bad=baBytes;bad[0]^=1;
    check(session.restore(bad,catalog,factory)==R::invalid && session.state()==ab,"corrupt recall rollback");
    check(session.restore(baBytes,catalog,factory)==R::accepted && !session.active(),"reordered restore accepted");
    check(run(core)[126]==1 && !session.active(),"fade out before activation");
    check(run(core)[126]==4.5f && session.active(),"new chain PCM");
    check(all(run(core),4.5f),"steady new chain");
    check(session.save(catalog,saved)&&saved==baBytes,"saved order and values");
    RackCore fresh; RackSession recalled(fresh);
    check(recalled.restore(saved,catalog,factory)==R::accepted,"fresh restore");
    check(all(run(fresh),4.5f),"first-block fresh recall PCM");
    std::puts("session accepted/active, exact first PCM, reordered recall, partial factory failure and rollback PASS");
}
