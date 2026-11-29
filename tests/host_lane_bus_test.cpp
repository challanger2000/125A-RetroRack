#include "HostLaneBus.hpp"
#include <cstdio>
#include <cstdlib>
#include <thread>
using namespace retrorack;
static unsigned checks=0;
static void check(bool b,const char* why){++checks;if(!b){std::fprintf(stderr,"%s\n",why);std::exit(1);}}
static HostLaneBus::Binding binding(std::uint64_t id,std::uint64_t incarnation,float seed){return {{1,id,incarnation,5},{5,ParameterKind::continuous,0,8,2,0,0},seed};}
int main(){HostLaneBus bus;HostLaneBus::Bindings table{};HostLaneBus::Batch events{};
    check(bus.set(0,.9f),"unused host parameter accepts value");bus.capture(events);check(events.count==0,"unused lane inert");
    table[0]=binding(1,1,.25f);check(bus.publish(table)&&bus.get(0)==.25f,"bind seed");bus.capture(events);check(events.count==0,"no seed DSP event");
    check(bus.set(0,.5f),"host value");bus.capture(events);check(events.count==1&&events.events[0].target.id==1&&events.events[0].value==4,"native route");auto old=events.events[0];
    bus.capture(events);check(events.count==1,"inactive target remains pending");bus.acknowledge(old);bus.capture(events);check(events.count==0,"ack stops replay");
    check(bus.set(0,.75f),"new value");bus.capturePending(events);check(events.count==1&&events.events[0].value==6,"stopped pending snapshot");
    table[0]->seed=.125f;check(bus.publish(table)&&bus.get(0)==.75f,"same live identity preserves pending value");
    bus.capture(events);auto inFlight=events.events[0];table[0]=binding(1,2,.375f);check(bus.publish(table)&&bus.get(0)==.375f,"replacement gets new seed");
    check(!bus.current(inFlight),"stale revision invalid");bus.acknowledge(inFlight);bus.capture(events);check(events.count==0,"old ack cannot dirty replacement");
    check(bus.set(0,.625f),"replacement host value");bus.capture(events);check(events.count==1&&events.events[0].target.incarnation==2&&events.events[0].value==5,"new instance only");
    table[0].reset();check(bus.publish(table),"retire");bus.capture(events);check(events.count==0,"retired pending dropped");
    check(!bus.set(144,0)&&!bus.set(0,1.1f)&&!bus.set(0,std::numeric_limits<float>::quiet_NaN()),"invalid host input");
    for(std::size_t i=0;i<table.size();++i)table[i]=binding(i+1,i+1,0);
    check(bus.publish(table),"full table");for(std::size_t i=0;i<table.size();++i)check(bus.set(i,float(i%9)/8),"full input");
    bus.capture(events);std::size_t n=0;for(std::size_t i=0;i<table.size();++i)if(i%9){const auto& e=events.events[n++];check(e.lane==i&&e.target.id==i+1&&e.value==float(i%9),"independent full route");bus.acknowledge(e);}check(events.count==n,"full count");bus.capture(events);check(events.count==0,"all consumed");
    auto bad=table;bad[1]->domain.key=99;check(!bus.publish(bad),"invalid publication rejected");check(bus.set(1,1),"original mapping retained");bus.capture(events);check(events.count==1&&events.events[0].target.key==5&&events.events[0].value==8,"failed publication rollback");bus.acknowledge(events.events[0]);
    // One control producer, one audio consumer; host writes from producer in this fixture.
    HostLaneBus stress;HostLaneBus::Bindings next{};std::atomic<bool> done=false,failed=false;std::atomic<unsigned> observed=0;
    std::thread audio([&]{HostLaneBus::Batch batch{};do{stress.capture(batch);for(std::size_t i=0;i<batch.count;++i){const auto& e=batch.events[i];++observed;if(e.target.id!=e.target.incarnation||e.value!=4||e.target.key!=5)failed=true;if(stress.current(e))stress.acknowledge(e);}}while(!done.load());});
    for(std::uint64_t i=1;i<=20000;++i){next[0]=binding(i,i,0);if(!stress.publish(next)||!stress.set(0,.5f))failed=true;if(i%16==0)std::this_thread::yield();}
    done=true;audio.join();check(!failed&&observed>0,"concurrent revision publication consistency with actual captured events");
    const auto revision=stress.bindingRevision(0);next[0]=binding(20001,20001,.25f);check(stress.publish(next),"next revision");
    const std::array<HostLaneBus::Write,1> stale{{{0,.75f,revision}}};check(!stress.setBatch(stale)&&stress.get(0)==.25f,"stale timed host write must not touch replacement");
    std::printf("%u checks passed\n",checks);
}
