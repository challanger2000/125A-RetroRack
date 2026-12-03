#include "HostRuntime.hpp"
#include <cstdio>
#include <cstdlib>
using namespace retrorack;
static unsigned checks=0;
static void check(bool b,const char* why){++checks;if(!b){std::fprintf(stderr,"%s\n",why);std::exit(1);}}
struct Gain final:RackModule {
    float gain;
    Gain(const ModuleState& m):RackModule(m.id),gain(m.parameters[0].value){}
    bool setParameter(std::uint32_t key,float v)noexcept override{if(key!=5||v>7)return false;gain=v;return true;}
    void render(QuantumStream::Block& b)noexcept override{for(auto& x:b)x*=gain;}
};
struct Fixture final:Backend {
    std::vector<EffectDescription> list;
    Fixture(){EffectDescription e;e.type[0]=1;e.imageHash[0]=2;e.parameters.push_back({{5,ParameterKind::continuous,0,8,2,0,0},"Gain","",{}});e.presets.push_back({"Three",{{5,3}}});list.push_back(e);}
    const std::vector<EffectDescription>& effects()const noexcept override{return list;}
    std::shared_ptr<RackModule> create(const ModuleState& m,int)override{if(m.parameters[0].value>7)return {};return std::make_shared<Gain>(m);}
    bool supportsRate(int r)const noexcept override{return r==48000;}
};
static void verifyPCM(HostRuntime& h,float v){std::array<float,64> l{},r{};for(int block=0;block<4;++block){l.fill(1);r.fill(-2);h.process(l.data(),r.data(),64);}for(std::size_t i=0;i<l.size();++i)check(l[i]==v&&r[i]==-2*v,"exact restored PCM");}
int main(){Fixture f;HostLaneBus bus;HostRuntime h(f,48000,&bus);using R=HostRuntime::Result;
    check(h.append(0)==R::accepted,"append");RackState state;check(h.snapshot(state),"snapshot");const auto& m=state.modules[0];LaneIdentity id{m.id,m.type,m.imageHash,5};AutomationLanes lanes;
    check(lanes.bind(id,state)==0&&h.syncAutomationBindings(lanes,state)&&bus.get(0)==.25f,"bind from exact state");
    check(bus.set(0,.625f)&&h.snapshot(state)&&state.modules[0].parameters[0].value==5,"stopped host pending snapshot");
    std::vector<std::uint8_t> bytes;check(h.save(bytes),"stopped pending save");HostLaneBus freshBus;HostRuntime fresh(f,48000,&freshBus);check(fresh.restore(bytes)==R::accepted&&fresh.snapshot(state)&&fresh.syncAutomationBindings(lanes,state),"fresh restore");verifyPCM(fresh,5);check(freshBus.get(0)==.625f,"fresh host value");
    check(bus.set(0,1)&&h.save(bytes)&&h.consumeSaveRollback(),"stopped invalid native request rolls back");check(fresh.restore(bytes)==R::accepted&&fresh.snapshot(state)&&fresh.syncAutomationBindings(lanes,state),"restore rejected-save rollback");verifyPCM(fresh,2);
    check(bus.set(0,.5f),"valid live input");verifyPCM(h,4);check(h.save(bytes)&&fresh.restore(bytes)==R::accepted&&fresh.snapshot(state)&&fresh.syncAutomationBindings(lanes,state),"live acknowledged save");verifyPCM(fresh,4);
    check(bus.set(0,.75f)&&h.preset(id.moduleId,0)==R::accepted&&h.snapshot(state)&&state.modules[0].parameters[0].value==3,"old pending value not copied into replacement");check(h.syncAutomationBindings(lanes,state)&&bus.get(0)==.375f,"replacement seed");verifyPCM(h,3);
    check(bus.set(0,.5f),"new preset host input");verifyPCM(h,4);
    check(h.remove(id.moduleId)==R::accepted&&h.snapshot(state),"delete");lanes.retireMissing(state);check(h.syncAutomationBindings(lanes,state)&&bus.set(0,.875f),"retired input");check(h.append(0)==R::accepted&&h.snapshot(state)&&h.syncAutomationBindings(lanes,state),"new module");verifyPCM(h,2);
    std::printf("%u checks passed: stopped-host save and live recall\n",checks);
}
