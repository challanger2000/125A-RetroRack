#include "HostRuntime.hpp"
#include "TransitionFixture.hpp"
#include <cstdio>
#include <cstdlib>
#include <string_view>
using namespace retrorack;
static void check(bool b,const char* why){if(!b){std::fprintf(stderr,"%s\n",why);std::exit(1);}}
struct ResetGain final:RackModule {
    float gain;
    explicit ResetGain(std::uint64_t id,float g):RackModule(id),gain(g){}
    void render(QuantumStream::Block& b)noexcept override{for(auto& x:b)x*=gain;}
};
static void publish(RackCore& rack,HostLaneBus& bus,std::uint64_t id,float gain,float master){
    auto module=std::make_shared<ResetGain>(id,gain);check(module->initializeValues(id,{}),"initialize");
    auto graph=std::make_unique<RackGraph>();graph->entries.push_back({module,false});
    check(rack.submitLatest(graph)==RackCore::Submit::accepted,"prepare");
    check(bus.publish({},false,false,HostLaneBus::Globals{master,0},rack.preparedStamp()),"publish");rack.markPublished();
}
static void streamReset(bool warm){
    // Test every possible input cursor, including zero and complete quanta.
    // Cold partial input isolates graph selection from residual/ramp history.
    for(std::size_t partial=0;partial<=64;++partial){
        HostLaneBus bus;RackCore rack(&bus);RackStream stream(rack,&bus);publish(rack,bus,1,2,.25f);
        auto render=[&](std::size_t n,float input){QuantumStream::Block pcm{};for(std::size_t i=0;i<n;++i){pcm[2*i]=input;pcm[2*i+1]=-2*input;}HostLaneBus::Batch batch{};check(bus.capture(batch),"capture");check(stream.process(std::span(pcm).first(2*n),{},batch.globals.master,&batch,false),"render");return pcm;};
        if(warm)(void)render(64,.375f);
        (void)render(partial,.375f);
        stream.reset();publish(rack,bus,2,5,.75f);
        const auto first=render(64,.25f),next=render(64,0);
        for(std::size_t i=0;i<64;++i){check(first[2*i]==0&&first[2*i+1]==0,"reset leaked old adapter PCM");if(next[2*i]!=1.f||next[2*i+1]!=-2.f){std::fprintf(stderr,"warm=%d partial=%zu frame=%zu got %.8g/%.8g expected 1/-2\n",warm?1:0,partial,i,next[2*i],next[2*i+1]);std::exit(1);}}
        check(rack.activated()==rack.lastSubmitted(),"reset lost activation publication");
    }
    std::printf("65 %s reset phases: first delayed buffer silent, second exact new graph and master\n",warm?"warm":"cold");
}
#ifndef RR_OLD_STREAM_ONLY
// A stateful fixture distinguishes an old renderer's tail from wrapper history.
// Same-project reset clears the stateful effect without reconstruction.
struct TailGain final:RackModule {
    float gain;std::array<float,2> memory{};
    unsigned resets=0;
    bool resetDSP()noexcept override{++resets;memory={};return true;}
    explicit TailGain(const ModuleState& model):RackModule(model.id),gain(model.parameters[0].value){}
    bool setParameter(std::uint32_t key,float v)noexcept override{if(key!=1)return false;gain=v;return true;}
    void render(QuantumStream::Block& pcm)noexcept override{for(std::size_t i=0;i<pcm.size();++i){auto& m=memory[i%2];const float in=pcm[i];pcm[i]=gain*in+m;m=.984375f*m+.015625f*in;}}
};
struct TailBackend final:Backend {
    std::vector<EffectDescription> list;
    unsigned created=0;
    std::weak_ptr<TailGain> last;
    TailBackend(){EffectDescription e;e.type[0]=1;e.imageHash[0]=2;e.name="Tail gain";e.parameters.push_back({{1,ParameterKind::continuous,0,8,2,0,0},"Gain","",{}});list.push_back(e);}
    const std::vector<EffectDescription>& effects()const noexcept override{return list;}
    std::shared_ptr<RackModule> create(const ModuleState& model,int)override{++created;auto m=std::make_shared<TailGain>(model);last=m;return m;}
    bool supportsRate(int rate)const noexcept override{return rate==48000;}
};
struct Rig {
    HostLaneBus bus;
    TailBackend backend;
    HostRuntime runtime{backend,48000,&bus};
    void recall(std::uint64_t id,float gain,float master,bool bypass){
        RackState model;model.nextId=id+1;model.masterWet=master;
        auto module=backend.effects()[0].defaults();module.id=id;module.parameters[0].value=gain;model.modules.push_back(module);
        std::vector<std::uint8_t> bytes;check(RackStateCodec::encode(model,[&](const ModuleState& m){return backend.validates(m);},bytes),"project encode");
        check(runtime.restore(bytes)==HostRuntime::Result::accepted,"restore");AutomationLanes lanes;
        check(lanes.bind({id,module.type,module.imageHash,1},model)==0,"bind");check(runtime.syncAutomationBindings(lanes,model,false,false,HostLaneBus::Globals{master,bypass?1.f:0.f}),"routes");
    }
    using Samples=std::array<float,256>;
    Samples render(std::size_t n,float input){Samples out{};std::array<float,128> l{},r{};l.fill(input);r.fill(-2*input);runtime.processHost(l.data(),r.data(),n);for(std::size_t i=0;i<n;++i){out[2*i]=l[i];out[2*i+1]=r[i];}return out;}
    void state(std::uint64_t id,float gain,float master,bool bypass){RackState s;check(runtime.snapshot(s)&&s.modules[0].id==id&&s.modules[0].parameters[0].value==gain&&s.masterWet==master,"snapshot after reset");std::vector<std::uint8_t> bytes;HostLaneBus::Globals globals;check(runtime.save(bytes,{},&globals)&&RackStateCodec::decode(bytes,[&](const ModuleState& m){return backend.validates(m);},s)&&s.modules[0].id==id&&s.modules[0].parameters[0].value==gain&&globals.master==master&&globals.bypass==(bypass?1.f:0.f),"save after reset");}
    void reset(){const auto count=backend.created;runtime.resetAudioTimeline();check(runtime.remainingFrames()==64&&backend.created==count,"reset does not create DSP");}
};
static void stopRecall(){
    for(std::size_t phase=0;phase<=64;++phase)for(bool before:{false,true})for(bool bypass:{false,true}){
        Rig old,fresh;old.recall(1,2,.25f,false);(void)old.render(128,.375f);(void)old.render(phase,.375f);
        if(before)old.reset();
        old.recall(2,5,.75f,bypass);
        if(!before)old.reset();
        fresh.recall(2,5,.75f,bypass);
        // B is independently fresh, and its initial silence must be exact.
        for(int i=0;i<2;++i){const auto silent=old.render(128,0);check(silent==Rig::Samples{}&&silent==fresh.render(128,0),"stop/recall leaked adapter/residual/old DSP tail");}
        // The first new input then emerges at precisely 64 samples, matching
        // a completely new instance including the stateful effect's output.
        for(float input:{.125f,-.0625f,0.f})check(old.render(128,input)==fresh.render(128,input),"new stateful audio/PDC differs from fresh B");
        old.state(2,5,.75f,bypass);
    }
    std::puts("260 stateful stop/recall cases: exact fresh-B silence, PCM, state and PDC");
}
static void sameProject(){
    for(std::size_t phase=0;phase<=64;++phase)for(bool bypass:{false,true}){
        Rig old,fresh;old.recall(1,2,.75f,bypass);fresh.recall(1,2,.75f,bypass);
        (void)old.render(128,.375f);(void)old.render(phase,.375f);
        old.reset();old.reset();
        auto retained=old.backend.last.lock();check(retained&&retained->resets==1,"dirty renderer reset exactly once");
        for(int i=0;i<2;++i){const auto silent=old.render(128,0);check(silent==Rig::Samples{}&&silent==fresh.render(128,0),"same-project reset leaked DSP tail");}
        for(float input:{.125f,-.0625f,0.f})check(old.render(128,input)==fresh.render(128,input),"same-project reset PCM/PDC differs from fresh");
        old.state(1,2,.75f,bypass);
    }
    std::puts("130 stateful same-project stop/start cases: exact silence, PCM, state and PDC");
}
static void acceptedControls(){
    // Reset must not erase already accepted persistent automation, even when
    // it has not yet been consumed by a complete input quantum.
    HostLaneBus bus;test::TransitionFixture fixture;HostRuntime runtime(fixture,48000,&bus);
    check(runtime.append(0)==HostRuntime::Result::accepted,"append");RackState s;check(runtime.bindingSnapshot(s),"model");AutomationLanes lanes;
    check(lanes.bind({s.modules[0].id,s.modules[0].type,s.modules[0].imageHash,1},s)==0&&runtime.syncAutomationBindings(lanes,s),"bind");
    auto process=[&](std::size_t n,float gain){float left[64],right[64];std::fill_n(left,n,1.f);std::fill_n(right,n,-2.f);runtime.processHost(left,right,n);for(std::size_t i=0;i<n;++i)check(left[i]==gain&&right[i]==-2*gain,"accepted control after reset PCM");};
    process(64,0);process(13,2);check(bus.set(0,.75f)&&bus.setControlValue(HostLaneBus::masterSlot,.75f),"accept gain/master before reset");
    runtime.resetAudioTimeline();runtime.resetAudioTimeline();process(64,0);process(64,4.75f);
    check(runtime.snapshot(s)&&s.masterWet==.75f&&s.modules[0].parameters[0].value==6,"accepted control state preserved");
    std::puts("double reset retains accepted persistent lane and master values");
}
#endif
int main(int argc,char** argv){const auto mode=argc>1?std::string_view(argv[1]):std::string_view("all");if(mode=="all"||mode=="cold")streamReset(false);if(mode=="all"||mode=="warm")streamReset(true);
#ifndef RR_OLD_STREAM_ONLY
    if(mode=="all"||mode=="stop")stopRecall();
    if(mode=="all"||mode=="same")sameProject();
    if(mode=="all"||mode=="controls")acceptedControls();
#endif
}
