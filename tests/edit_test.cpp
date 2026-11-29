#include "RackSession.hpp"
#include <cstdio>
#include <cstdlib>
using namespace retrorack;
static void check(bool b,const char* why){if(!b){std::fprintf(stderr,"%s\n",why);std::exit(1);}}
struct Effect final: RackModule {
    float mul,add; unsigned renders=0;
    explicit Effect(const ModuleState& m):RackModule(m.id),mul(m.parameters[0].value),add(m.parameters[1].value){}
    void render(QuantumStream::Block& b) noexcept override {++renders;for(auto& x:b)x=x*mul+add;}
};
static bool catalog(const ModuleState& m){return m.type[0]==1&&m.imageHash[0]==2&&m.parameters.size()==2&&m.parameters[0].key==3&&m.parameters[1].key==8;}
static auto run(RackCore& r){QuantumStream::Block b;b.fill(1);r.renderQuantum(b);return b;}
static bool all(const QuantumStream::Block& b,float x){for(float s:b)if(s!=x)return false;return true;}
int main(){using R=RackSession::Result;RackCore core;RackSession session(core);std::vector<std::weak_ptr<Effect>> made;
    auto factory=[&](const ModuleState& m){auto p=std::make_shared<Effect>(m);made.push_back(p);return p;};
    ModuleState a;a.type[0]=1;a.imageHash[0]=2;a.parameters={{3,2},{8,0}};auto b=a;b.parameters={{3,1},{8,3}};
    check(session.append(a,catalog,factory)==R::accepted&&session.state().modules[0].id==1&&session.state().nextId==2,"append A");
    check(all(run(core),2),"A PCM");core.collect();
    check(session.append(b,catalog,factory)==R::accepted&&session.state().modules[1].id==2,"append B");
    check(session.remove(1)==R::busy&&session.state().modules.size()==2,"busy remove rollback");
    check(run(core)[126]==1&&run(core)[126]==5&&all(run(core),5),"append B PCM");core.collect();
    auto aPtr=made[0].lock(),bPtr=made[1].lock();auto ac=aPtr->renders,bc=bPtr->renders;
    check(session.reorder(2,0)==R::accepted&&session.state().modules[0].id==2,"reorder identity");
    check(run(core)[126]==1&&run(core)[126]==8&&all(run(core),8),"reorder PCM");
    check(made.size()==2&&aPtr->renders==ac+3&&bPtr->renders==bc+3,"original instances preserved");core.collect();
    auto generation=session.generation();check(session.setCollapsed(2,true)==R::accepted&&session.state().modules[0].collapsed&&session.generation()==generation&&all(run(core),8),"collapse must not touch audio graph");
    check(session.setBypass(1,true)==R::accepted&&session.state().modules[1].bypass&&run(core)[126]==4&&all(run(core),4),"bypass PCM");core.collect();
    check(session.setMasterWet(.5f)==R::accepted&&run(core)[126]==2.5f&&all(run(core),2.5f),"master mix PCM");core.collect();
    check(session.remove(1)==R::accepted&&session.state().nextId==3&&session.state().modules.size()==1,"remove");
    run(core);check(run(core)[126]==2.5f,"remove PCM");core.collect();aPtr.reset();check(made[0].expired(),"retired effect released");
    check(session.append(a,catalog,factory)==R::accepted&&session.state().modules[1].id==3&&session.state().nextId==4,"ID not recycled");run(core);run(core);core.collect();
    auto state=session.state();check(session.reorder(100,0)==R::invalid&&session.reorder(2,2)==R::invalid&&session.remove(100)==R::invalid&&session.setMasterWet(-1)==R::invalid&&session.state()==state,"invalid edits rollback");
    std::vector<std::uint8_t> saved;check(session.save(catalog,saved),"save edited rack");RackCore fresh;RackSession restored(fresh);
    check(restored.restore(saved,catalog,factory)==R::accepted&&restored.state()==session.state()&&all(run(fresh),4.5f),"fresh edited chain recall");
    std::puts("append, reorder, remove, bypass, collapse, master and recall PCM PASS");
}
