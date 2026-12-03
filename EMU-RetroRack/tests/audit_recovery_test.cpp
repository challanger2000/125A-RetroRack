#include "HostRuntime.hpp"
#include <cstdio>
#include <cstdlib>
#include <limits>
using namespace retrorack;
static void check(bool b,const char* why){if(!b){std::fprintf(stderr,"%s\n",why);std::exit(1);}}
struct M final:RackModule {
    float gain;bool rejecting;bool fail;
    M(const ModuleState& m,bool x,bool f):RackModule(m.id),gain(m.parameters[0].value),rejecting(x),fail(f){}
    bool setParameter(std::uint32_t key,float v)noexcept override{if(key||(rejecting&&v==3))return false;gain=v;return true;}
    void render(QuantumStream::Block& b)noexcept override{if(fail){markRenderFailure();b.fill(std::numeric_limits<float>::quiet_NaN());return;}for(auto& x:b)x*=gain;}
};
struct B final:Backend {
    std::vector<EffectDescription> list;bool reject=false,fail=false;
    B(){EffectDescription e;e.type[0]=1;e.imageHash[0]=2;e.name="Fixture";e.parameters.push_back({{0,ParameterKind::continuous,-4,4,2,0,0},"Gain","",{}});list.push_back(e);}
    const std::vector<EffectDescription>& effects()const noexcept override{return list;}
    bool supportsRate(int r)const noexcept override{return r==48000;}
    std::shared_ptr<RackModule> create(const ModuleState& m,int)override{if(reject&&m.parameters[0].value==3)throw std::runtime_error("factory rejection");return std::make_shared<M>(m,reject,fail);}
};
static float run(HostRuntime& h,float v=1,std::optional<float> mix={}){
    std::array<float,64> l{},r{};l.fill(v);r.fill(v);h.process(l.data(),r.data(),l.size(),{},false,mix);for(auto x:l)check(std::isfinite(x),"nonfinite output");return l.back();
}
int main(){using R=HostRuntime::Result;
    B b;HostRuntime h(b,48000);check(h.append(0)==R::accepted,"A");run(h);run(h);h.collect();
    check(h.append(0)==R::accepted,"B");run(h);check(h.append(0)==R::accepted,"C");run(h);
    for(int i=0;i<8;++i){run(h);}check(run(h)==8,"accepted graph must activate without timer");
    B f;f.reject=true;HostRuntime bad(f,48000);check(bad.append(0)==R::accepted&&bad.parameter(1,0,3)==R::accepted,"pending rejection setup");
    std::vector<std::uint8_t> bytes;check(bad.save(bytes)&&bad.consumeSaveRollback(),"pending save rollback diagnostic");
    HostRuntime fresh(f,48000);check(fresh.restore(bytes)==R::accepted,"pending recall");run(fresh);check(run(fresh)==2,"last recoverable PCM");
    run(bad);check(bad.consumeParameterFailure(),"rejected setter diagnostic");run(bad);check(run(bad)==2,"live rollback PCM");
    B good;HostRuntime stopped(good,48000);check(stopped.append(0)==R::accepted&&stopped.parameter(1,0,3)==R::accepted&&stopped.save(bytes)&&!stopped.consumeSaveRollback(),"valid stopped edit");
    HostRuntime loaded(good,48000);check(loaded.restore(bytes)==R::accepted,"stopped recall");run(loaded);check(run(loaded)==3,"valid pending PCM");
    B faulty;faulty.fail=true;HostRuntime broken(faulty,48000);check(broken.append(0)==R::accepted,"fault fixture");run(broken);check(broken.hasRenderFailure()&&run(broken)==1,"finite dry on fault");
    faulty.fail=false;check(broken.recoverFailures()==R::accepted,"recover");for(int i=0;i<8;++i){run(broken);}check(!broken.hasRenderFailure()&&run(broken)==2,"recovered wet PCM");
    run(broken,std::numeric_limits<float>::quiet_NaN());check(run(broken)==0&&run(broken)==2&&!broken.hasRenderFailure(),"NaN sanitation/recovery");
    HostRuntime extreme(good,48000);check(extreme.append(0)==R::accepted&&extreme.parameter(1,0,-1)==R::accepted,"invert setup");
    auto max=std::numeric_limits<float>::max();run(extreme,max,.5f);check(run(extreme,max,.5f)==0.f,"finite convex blend");
    HostRuntime cap(good,48000);for(unsigned i=0;i<RackCore::maxModules;++i){check(cap.append(0)==R::accepted,"capacity");}check(cap.append(0)==R::invalid,"over cap");
    RackCore queue;for(unsigned i=0;i<RackCore::retirementCapacity;++i){auto g=std::make_unique<RackGraph>();check(queue.submit(g)==RackCore::Submit::accepted,"credit reservation");QuantumStream::Block block{};queue.renderQuantum(block);}
    auto extra=std::make_unique<RackGraph>();check(queue.submit(extra)==RackCore::Submit::busy&&extra,"bounded credits");queue.collect();check(queue.submit(extra)==RackCore::Submit::accepted,"credit reclamation");
    std::puts("AUDIT_CORE_RECOVERY_PASS: pending-save rollback, accepted-graph progress, fault latch/recovery, nonfinite sanitization, finite blend, capacity and retirement credits");
}
