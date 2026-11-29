#include "HostRuntime.hpp"
#include <cstdio>
#include <cstdlib>
using namespace retrorack;
using R=HostRuntime::Result;
static void check(bool b,const char* why){if(!b){std::fprintf(stderr,"%s\n",why);std::exit(1);}}
struct Counts {unsigned setter=0,trigger=0,tempo=0;};
struct Module final:RackModule {
    float gain;bool rejectSetter;Counts& counts;
    Module(const ModuleState& m,bool reject,Counts& c):RackModule(m.id),gain(m.parameters[0].value),rejectSetter(reject),counts(c){}
    bool setParameter(std::uint32_t key,float v)noexcept override{++counts.setter;if(key||(rejectSetter&&v==3))return false;gain=v;return true;}
    bool trigger(std::uint32_t key)noexcept override{++counts.trigger;return key==1;}
    void setTempo(float)noexcept override{++counts.tempo;}
    void latch()noexcept{markRenderFailure();}
    void render(QuantumStream::Block& b)noexcept override{for(auto& x:b)x*=gain;}
};
struct Fixture final:Backend {
    std::vector<EffectDescription> list;bool rejectDirect=false,rejectSetter=false,missing=false;Counts counts{};Module* last=nullptr;
    Fixture(){EffectDescription e;e.type[0]=1;e.imageHash[0]=2;e.name="Gain";e.parameters.push_back({{0,ParameterKind::continuous,0,8,2,0,0},"Gain","",{}});e.parameters.push_back({{1,ParameterKind::trigger,0,0,0,0,0},"Sync","",{}});list.push_back(e);}
    const std::vector<EffectDescription>& effects()const noexcept override{return list;}
    bool supportsRate(int r)const noexcept override{return r==48000;}
    std::shared_ptr<RackModule> create(const ModuleState& m,int)override{if(missing||(rejectDirect&&m.parameters[0].value==3))throw std::runtime_error("factory rejected");auto p=std::make_shared<Module>(m,rejectSetter,counts);last=p.get();return p;}
};
static float run(HostRuntime& h,double bpm=120){float l[64],r[64];std::fill_n(l,64,1.f);std::fill_n(r,64,-1.f);h.process(l,r,64,bpm);check(l[63]==-r[63],"stereo PCM");return l[63];}
static void settle(HostRuntime& h,float expected){for(int i=0;i<6;++i)run(h);check(run(h)==expected,"settled wet PCM");}
static float value(HostRuntime& h){RackState s;check(h.snapshot(s)&&s.modules.size()==1,"snapshot");return s.modules[0].parameters[0].value;}
static void n01(){
    Fixture b;HostRuntime h(b,48000);check(h.append(0)==R::accepted,"append");settle(h,2);
    b.rejectDirect=true;check(h.parameter(1,0,3)==R::accepted,"live request");settle(h,3);
    std::vector<std::uint8_t> bytes;check(h.save(bytes),"save confirmed");
    HostRuntime fresh(b,48000);check(fresh.restore(bytes)==R::accepted,"N01 live-accepted value must reconstruct");settle(fresh,3);check(value(fresh)==3,"recovered exact value");
    std::vector<std::uint8_t> again;check(fresh.save(again)&&again==bytes,"roundtrip exact bytes");
    b.rejectSetter=true;HostRuntime blocked(b,48000);check(blocked.restore(bytes)==R::factoryFailed,"N01 no false fallback success");
    check(h.save(again)&&again==bytes,"confirmed state preserved even if both routes fail");
    b.rejectSetter=false;b.missing=true;check(blocked.restore(bytes)==R::factoryFailed,"missing resource must not pretend success");check(h.save(again)&&again==bytes,"confirmed state preserved on missing resource");
    b.missing=false;check(blocked.restore(bytes)==R::accepted,"retry retained state");settle(blocked,3);
    HostRuntime stopped(b,48000);check(stopped.append(0)==R::accepted&&stopped.parameter(1,0,3)==R::accepted,"stopped request");check(stopped.save(again)&&!stopped.consumeSaveRollback(),"pending uses same reconstruction policy");HostRuntime pending(b,48000);check(pending.restore(again)==R::accepted,"pending restore");settle(pending,3);
}
static void n02(){
    Fixture b;HostRuntime h(b,48000);check(h.append(0)==R::accepted,"append");settle(h,2);
    auto* original=b.last;original->latch();check(h.hasRenderFailure(),"failure latch");
    check(h.parameter(1,0,4)!=R::accepted&&h.trigger(1,1)!=R::accepted&&value(h)==2,"N02 reject new requests to failed module");
    const auto prior=b.counts;run(h,90);run(h,80);check(b.counts.setter==prior.setter&&b.counts.trigger==prior.trigger&&b.counts.tempo==prior.tempo,"N03 no callbacks after latch");
    b.missing=true;check(h.recoverFailures()==R::factoryFailed&&h.hasRenderFailure()&&value(h)==2,"failed recovery transactional");b.missing=false;
    check(h.recoverFailures()==R::accepted,"recover");settle(h,2);check(h.parameter(1,0,4)==R::accepted,"post-recovery request");settle(h,4);
}
static void racing(){
    Fixture b;HostRuntime h(b,48000);check(h.append(0)==R::accepted,"append");settle(h,2);
    auto* original=b.last;check(h.parameter(1,0,3)==R::accepted&&h.trigger(1,1)==R::accepted,"pre-latch request");original->latch();
    const auto prior=b.counts;run(h,90);run(h,80);
    check(b.counts.setter==prior.setter&&b.counts.trigger==prior.trigger&&b.counts.tempo==prior.tempo,"no provider calls for racing requests");
    check(value(h)==3,"pre-latch pending value retained");b.missing=true;check(h.recoverFailures()==R::factoryFailed&&h.hasRenderFailure()&&value(h)==3,"retain pending on failed recovery");
    std::vector<std::uint8_t> deferred;check(h.save(deferred)&&h.consumeSaveDeferred()&&!h.consumeSaveRollback(),"missing baseline must preserve pending state");
    b.missing=false;b.rejectDirect=true;HostRuntime retry(b,48000);check(retry.restore(deferred)==R::accepted,"deferred pending restore");settle(retry,3);
    check(h.recoverFailures()==R::accepted,"recover desired with checked fallback");check(h.consumeTriggerFailure(),"discarded trigger explicitly reported");settle(h,3);check(value(h)==3,"N02 racing accepted value not lost");
    std::vector<std::uint8_t> bytes;check(h.save(bytes),"save recovered");HostRuntime fresh(b,48000);check(fresh.restore(bytes)==R::accepted,"recover roundtrip");settle(fresh,3);
}
int main(){n01();n02();racing();std::puts("N01/N02/N03: exact acknowledged and racing pending PCM, failed restore preserved, fault fence and trigger diagnostic PASS");}
