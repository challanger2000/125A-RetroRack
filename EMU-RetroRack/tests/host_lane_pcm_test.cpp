#include "RackStream.hpp"
#include <cstdio>
#include <cstdlib>
using namespace retrorack;
static unsigned checks=0;
static void check(bool b,const char* why){++checks;if(!b){std::fprintf(stderr,"%s\n",why);std::exit(1);}}
struct Gain final:RackModule {
    float gain;unsigned writes=0;
    Gain(std::uint64_t id,std::uint64_t incarnation,float g):RackModule(id),gain(g){const std::array<ParameterState,1> p{{{5,g}}};check(initializeValues(incarnation,p),"init");}
    bool setParameter(std::uint32_t key,float v)noexcept override{if(key!=5||v>7)return false;gain=v;++writes;return true;}
    void render(QuantumStream::Block& b)noexcept override{for(auto& x:b)x*=gain;}
};
static void submit(RackCore& core,std::initializer_list<RackEntry> entries){auto g=std::make_unique<RackGraph>();g->entries=entries;check(core.submitLatest(g)==RackCore::Submit::accepted,"submit");core.collect();}
static bool all(std::span<const float> pcm,float gain){for(std::size_t i=0;i<pcm.size();++i)if(pcm[i]!=(i%2?-2.f:1.f)*gain)return false;return true;}
static auto block(RackStream& stream){QuantumStream::Block b{};for(std::size_t i=0;i<b.size();++i)b[i]=i%2?-2.f:1.f;check(stream.process(b),"process");return b;}
int main(){RackCore core;HostLaneBus bus;RackStream stream(core,&bus);HostLaneBus::Bindings bindings{};
    const ParameterDomain d{5,ParameterKind::continuous,0,8,2,0,0};
    auto binding=[&](const Gain& g,float seed){return HostLaneBus::Binding{{core.automationEpoch(),g.id(),g.incarnation(),5},d,seed};};
    auto a=std::make_shared<Gain>(1,1,2.f),b=std::make_shared<Gain>(2,2,3.f);
    submit(core,{{a},{b}});bindings[0]=binding(*a,.25f);check(bus.publish(bindings),"assign");check(all(block(stream),0),"latency");check(all(block(stream),6)&&a->writes==0,"seed preserves PCM");
    check(bus.set(0,.5f),"host input");check(all(block(stream),6),"old delayed PCM");check(all(block(stream),12)&&a->writes==1&&b->writes==0,"actual host-to-stereo PCM");
    std::array<float,384> partition{};for(std::size_t i=0;i<partition.size();++i)partition[i]=i%2?-2.f:1.f;
    check(stream.process(std::span(partition).first(126)),"63-frame partition");check(bus.set(0,.75f),"midquantum host input");check(stream.process(std::span(partition).subspan(126)),"129-frame partition");
    check(all(std::span(partition).first(256),12)&&all(std::span(partition).subspan(256),18),"no retroactive control");
    submit(core,{{b},{a}});check(bus.set(0,.5f),"reorder input");block(stream);block(stream);block(stream);check(all(block(stream),12)&&a->writes==3&&b->writes==0,"stable same-module target after reorder");
    auto replacement=std::make_shared<Gain>(1,3,2.f);submit(core,{{b},{replacement}});bindings[0]=binding(*replacement,.25f);check(bus.publish(bindings)&&bus.set(0,.625f),"replacement input before activation");
    block(stream);check(replacement->writes==0,"not yet active");block(stream);block(stream);check(all(block(stream),15)&&replacement->writes==1&&a->writes==3,"pending input retried on activation");
    const auto& mirror=core.readValues();bool found=false;for(std::size_t i=0;i<mirror.count;++i)if(mirror.modules[i].incarnation==3)found=mirror.modules[i].values[0].value==5;check(found,"actual value acknowledged");
    check(bus.set(0,1),"rejected native request");block(stream);check(all(block(stream),15)&&replacement->consumeParameterFailure()&&replacement->writes==1,"setter rejection preserves actual PCM");
    HostLaneBus::Batch pending{};bus.capturePending(pending);check(pending.count==0&&bus.get(0)==.625f,"definitive rejection restores actual normalized value");
    check(bus.consumeCorrection(0)&&!bus.consumeCorrection(0)&&!bus.consumeCorrection(1),"only rejected lane notifies once");
    bindings[0].reset();check(bus.publish(bindings)&&bus.set(0,.125f),"retired host value");submit(core,{{b}});block(stream);block(stream);block(stream);check(all(block(stream),3)&&b->writes==0,"retired lane cannot target surviving module");
    std::printf("%u checks passed: host lane PCM, quantum timing and activation\n",checks);
}
