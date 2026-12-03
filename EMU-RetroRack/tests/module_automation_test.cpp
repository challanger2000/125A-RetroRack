#include "HostRuntime.hpp"
#include "ProjectState.hpp"
#include <cstdio>
#include <cstdlib>
#include <limits>
using namespace retrorack;
static unsigned checks=0;
static void check(bool b,const char* why){++checks;if(!b){std::fprintf(stderr,"%s\n",why);std::exit(1);}}
struct Effect final:RackModule {
    float gain; const float add;
    explicit Effect(const ModuleState& m):RackModule(m.id),gain(m.parameters[0].value),add(m.type[0]==1?1.f:3.f){}
    bool setParameter(std::uint32_t k,float v)noexcept override{if(k!=5||v<0||v>8||!std::isfinite(v))return false;gain=v;return true;}
    void render(QuantumStream::Block& b)noexcept override{for(auto& x:b)x=x*gain+add;}
};
struct Fixture final:Backend {
    std::vector<EffectDescription> list;
    Fixture(){for(unsigned i=1;i<=2;++i){EffectDescription e;e.type[0]=static_cast<std::uint8_t>(i);e.imageHash[0]=1;e.parameters.push_back({{5,ParameterKind::continuous,0,8,2,0,0},"Gain","",{}});e.parameters.push_back({{8,ParameterKind::trigger,0,1,0,0,0},"Trigger","",{}});e.presets.push_back({"Triple",{{5,3}}});list.push_back(e);}}
    const std::vector<EffectDescription>& effects()const noexcept override{return list;}
    std::shared_ptr<RackModule> create(const ModuleState& m,int)override{return std::make_shared<Effect>(m);}
    bool supportsRate(int r)const noexcept override{return r==48000;}
};
struct Wide final:RackModule {
    std::array<float,12> values{};
    explicit Wide(const ModuleState& m):RackModule(m.id){for(std::size_t k=0;k<values.size();++k)values[k]=m.parameters[k].value;}
    bool setParameter(std::uint32_t key,float v)noexcept override{if(key<100||key>=112||!std::isfinite(v)||v<0||v>8)return false;values[key-100]=v;return true;}
    void render(QuantumStream::Block& b)noexcept override{float sum=0;for(auto v:values)sum+=v;for(auto& x:b)x+=sum;}
};
struct WideFixture final:Backend {
    std::vector<EffectDescription> list;
    WideFixture(){EffectDescription e;e.type[0]=1;e.imageHash[0]=1;for(unsigned k=0;k<12;++k)e.parameters.push_back({{100+k,ParameterKind::continuous,0,8,0,0,0},"Control","",{}});list.push_back(e);}
    const std::vector<EffectDescription>& effects()const noexcept override{return list;}
    std::shared_ptr<RackModule> create(const ModuleState& m,int)override{return std::make_shared<Wide>(m);}
    bool supportsRate(int r)const noexcept override{return r==48000;}
};
static bool all(std::span<const float> a,float x){for(float v:a)if(v!=x)return false;return true;}
static auto block(HostRuntime& h){std::array<float,64> l{},r{};l.fill(1);r.fill(-2);h.process(l.data(),r.data(),l.size());return std::pair{l,r};}
static void send(HostRuntime& h,AutomationPoint p){check(h.queueAutomation(std::span(&p,1)),"queue valid event");}
static void settled(HostRuntime& h,float left,float right){block(h);block(h);block(h);auto p=block(h);if(!all(p.first,left)||!all(p.second,right))std::fprintf(stderr,"check %u expected %g %g got %g %g\n",checks+1,double(left),double(right),double(p.first[0]),double(p.second[0]));check(all(p.first,left)&&all(p.second,right),"settled stereo PCM");}
int main(){
    Fixture f;using R=HostRuntime::Result;HostRuntime h(f,48000);
    check(h.append(0)==R::accepted&&h.append(1)==R::accepted,"append two distinct effects");
    auto a=h.resolveAutomation(1,5),b=h.resolveAutomation(2,5);
    check(a&&b&&a->target.incarnation!=b->target.incarnation,"distinct identity");
    check(!h.resolveAutomation(1,8)&&!h.resolveAutomation(1,99)&&!h.resolveAutomation(3,5),"unknown and trigger keys rejected");
    check(!a->point(-.1)&&!a->point(1.1)&&!a->point(std::numeric_limits<double>::quiet_NaN()),"normalization rejects invalid");
    send(h,*a->point(.5)); // A gain=4, B gain=2: (1*4+1)*2+3=13; right=(-2*4+1)*2+3=-11
    auto p=block(h);check(all(p.first,0)&&all(p.second,0),"64 sample latency");
    auto report=h.takeAutomationReport();check(report.accepted==1&&report.rejected==0,"first quantum accepted");
    p=block(h);check(all(p.first,13)&&all(p.second,-11),"first automation exact stereo PCM");
    check(h.takeAutomationReport().accepted==0,"no duplicate application");
    RackState state;check(h.snapshot(state)&&state.modules[0].parameters[0].value==4&&state.modules[1].parameters[0].value==2,"automated state acknowledged");
    // Mid-quantum arrival cannot retroactively change the partial input block.
    std::array<float,192> l{},r{};l.fill(1);r.fill(-2);h.process(l.data(),r.data(),63);send(h,*a->point(.75));h.process(l.data()+63,r.data()+63,129);
    check(all(std::span(l).first(128),13)&&all(std::span(r).first(128),-11),"old quantum unchanged");
    check(all(std::span(l).subspan(128),17)&&all(std::span(r).subspan(128),-19),"next quantum event exact");
    check(h.takeAutomationReport().accepted==1,"midquantum exactly once");
    check(h.reorder(1,1)==R::accepted,"reorder");send(h,*a->point(.5));settled(h,21,-3); // (1*2+3)*4+1; right=(-2*2+3)*4+1
    check(h.takeAutomationReport().accepted==1,"same incarnation through reorder");
    // Persist the actually applied value, not just an API return.
    std::vector<std::uint8_t> bytes;check(h.save(bytes),"save automated rack");HostRuntime fresh(f,48000);check(fresh.restore(bytes)==R::accepted,"fresh recall");
    auto stale=*a->point(.25);check(!fresh.queueAutomation(std::span(&stale,1)),"foreign runtime event rejected");
    settled(fresh,21,-3);
    auto rebound=fresh.resolveAutomation(1,5);check(rebound&&rebound->target.epoch!=a->target.epoch,"new epoch on fresh runtime");
    check(h.preset(1,0)==R::accepted,"replace with preset");settled(h,16,-2);
    send(h,*a->point(.875));settled(h,16,-2);report=h.takeAutomationReport();check(report.accepted==0&&report.rejected==1,"stale incarnation rejected after preset");
    auto newA=h.resolveAutomation(1,5);check(newA&&newA->target.incarnation!=a->target.incarnation,"fresh binding after preset");
    send(h,*newA->point(.25));settled(h,11,-1);check(h.takeAutomationReport().accepted==1,"new binding works");
    check(h.remove(1)==R::accepted&&h.append(0)==R::accepted,"remove and append");settled(h,11,-1);
    check(!h.resolveAutomation(1,5),"removed identity absent");send(h,*newA->point(1));settled(h,11,-1);check(h.takeAutomationReport().rejected==1,"removed event not retargeted");
    auto c=h.resolveAutomation(3,5);check(c.has_value(),"new identity resolved");
    auto event=*c->point(.5),bad=event;bad.target.key=999;send(h,bad);settled(h,11,-1);check(h.takeAutomationReport().rejected==1,"unknown key does not mutate DSP");
    bad=event;bad.value=std::numeric_limits<float>::infinity();std::array invalid{event,bad};check(!h.queueAutomation(invalid),"malformed batch rejected atomically");settled(h,11,-1);
    std::array<AutomationPoint,RackCore::maxAutomationPoints> max{};max.fill(event);check(h.queueAutomation(max),"capacity accepted");check(!h.queueAutomation(std::span(&event,1)),"overflow atomic rejection");settled(h,21,-3);check(h.takeAutomationReport().accepted==max.size(),"all bounded events executed");
    // Simultaneous UI and host request: the explicit host event wins at the quantum.
    check(h.parameter(3,5,7)==R::accepted,"UI request");send(h,*c->point(.25));settled(h,11,-1);
    check(h.snapshot(state)&&state.modules[1].parameters[0].value==2,"host value saved after UI conflict");
    // Same-session project/chain restore recreates identical public IDs, but
    // must not let events captured against the old graph touch the new objects.
    check(h.save(bytes)&&h.restore(bytes)==R::accepted,"same runtime restore");settled(h,11,-1);
    send(h,*c->point(1));settled(h,11,-1);
    check(h.takeAutomationReport().rejected==1,"old event rejected after same-ID restore");
    auto restored=h.resolveAutomation(3,5);check(restored&&restored->target.incarnation!=c->target.incarnation,"restored incarnation changes");
    send(h,*restored->point(.5));settled(h,21,-3);check(h.takeAutomationReport().accepted==1,"restored binding works");
    // All 144 distinct routes at once, with twelve copies of the SAME type.
    // Independent integer oracle for PCM and each acknowledged parameter value.
    WideFixture wf;HostRuntime wide(wf,48000);std::array<AutomationPoint,144> points{};
    float expected=0;
    for(std::uint64_t id=1;id<=12;++id){
        check(wide.append(0)==R::accepted,"wide append");
        for(unsigned k=0;k<12;++k){auto binding=wide.resolveAutomation(id,100+k);check(binding.has_value(),"wide binding");
            const auto v=(id+k)%9;auto point=binding->point(static_cast<double>(v)/8);check(point.has_value(),"wide point");
            points[(id-1)*12+k]=*point;expected+=static_cast<float>(v);}
    }
    check(wide.queueAutomation(points),"144 distinct routes queued");settled(wide,1+expected,-2+expected);
    check(wide.takeAutomationReport().accepted==points.size(),"144 distinct routes accepted");
    check(wide.snapshot(state)&&state.modules.size()==12,"wide snapshot");
    for(const auto& m:state.modules)for(const auto& v:m.parameters)
        check(v.value==static_cast<float>((m.id+v.key-100)%9),"wide independent value oracle");
    auto duplicate=wide.resolveAutomation(1,100);check(duplicate.has_value(),"same-type target");
    check(wide.reorder(1,11)==R::accepted,"same-type reorder");send(wide,*duplicate->point(1));settled(wide,8+expected,-2+expected+7);
    check(wide.snapshot(state)&&state.modules.back().id==1&&state.modules.back().parameters[0].value==8&&state.modules.front().parameters[0].value==2,"same-type route after reorder");
    // Durable host lane -> exact resource binding -> real audio core, before
    // and after fresh project recall. No dependence on visual rack order.
    HostRuntime laneHost(f,48000);check(laneHost.append(0)==R::accepted&&laneHost.append(1)==R::accepted,"lane host append");
    check(laneHost.snapshot(state),"lane host snapshot");const auto& module=state.modules[0];
    LaneIdentity identity{module.id,module.type,module.imageHash,5};AutomationLanes lanes;
    check(lanes.bind(identity,state)==0,"durable host lane 0");
    auto route=laneHost.resolveAutomation(lanes.lanes()[0].identity);check(route.has_value(),"exact persisted target");
    send(laneHost,*route->point(.5));settled(laneHost,13,-11);
    check(laneHost.reorder(1,1)==R::accepted,"lane reorder");settled(laneHost,21,-3);
    check(laneHost.save(bytes),"save lane host");std::vector<std::uint8_t> project;
    check(ProjectCodec::encode(920,600,false,bytes,lanes,project),"save project with lane");
    ProjectState recalled;check(ProjectCodec::decode(project,recalled),"recall lane project");
    HostRuntime newHost(f,48000);check(newHost.restore(recalled.rackBytes)==R::accepted,"restore lane host");settled(newHost,21,-3);
    auto recalledRoute=newHost.resolveAutomation(recalled.lanes.lanes()[0].identity);check(recalledRoute.has_value(),"resolve recalled lane");
    send(newHost,*recalledRoute->point(.25));settled(newHost,11,-1);
    auto wrongIdentity=identity;wrongIdentity.imageHash[0]^=1;check(!newHost.resolveAutomation(wrongIdentity),"host refuses wrong binary identity");
    check(newHost.remove(identity.moduleId)==R::accepted&&newHost.snapshot(state),"remove lane target");
    recalled.lanes.retireMissing(state);check(recalled.lanes.lanes()[0].status==AutomationLanes::Status::retired&&!newHost.resolveAutomation(identity),"deleted lane cannot resolve");
    std::printf("%u checks passed: module automation PCM, recall, identity and capacity\n",checks);
    return 0;
}
