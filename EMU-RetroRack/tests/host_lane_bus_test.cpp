#include "HostLaneBus.hpp"
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <chrono>
#include <barrier>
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
    // Two concurrent schedules: finite saturated bursts and a paced consumer
    // (64 samples at 96 kHz). Both execute 20,000 route/value publications.
    // Rendezvous between bursts guarantee that a producer cannot be starved
    // indefinitely by a synthetic consumer that never leaves its busy loop.
    for(bool paced:{false,true}){
        HostLaneBus stress;HostLaneBus::Bindings next{};
        std::barrier phase(2);std::atomic<bool> failed=false;
        unsigned observed=0,captures=0,exact=0,staleChecked=0;
        constexpr unsigned groups=100,perGroup=200;
        const auto start=std::chrono::steady_clock::now();
        std::thread audio([&]{HostLaneBus::Batch batch{};
            for(unsigned group=0;group<groups;++group){
                phase.arrive_and_wait();
                const auto initial=std::uint64_t(group)*perGroup+1;
                const bool validInitial=stress.capture(batch)&&batch.count==1&&batch.events[0].target.id==initial&&batch.events[0].target.incarnation==initial&&batch.events[0].value==4&&batch.events[0].target.key==5;
                const auto held=batch.events[0];if(!validInitial)failed=true;
                phase.arrive_and_wait();phase.arrive_and_wait();
                if(validInitial&&!stress.current(held)){++staleChecked;stress.acknowledge(held);}else failed=true;
                for(unsigned attempt=0;attempt<(paced?4:perGroup);++attempt){
                    if(!stress.capture(batch))failed=true;
                    ++captures;
                    for(std::size_t i=0;i<batch.count;++i){const auto& e=batch.events[i];++observed;if(e.target.id!=e.target.incarnation||e.value!=4||e.target.key!=5)failed=true;if(stress.current(e))stress.acknowledge(e);}
                    if(paced)std::this_thread::sleep_for(std::chrono::microseconds(667));
                }
                phase.arrive_and_wait();phase.arrive_and_wait();
                const auto id=std::uint64_t(group+1)*perGroup;
                if(stress.capture(batch)&&batch.count==1&&batch.events[0].target.id==id&&batch.events[0].target.incarnation==id&&batch.events[0].value==6&&batch.events[0].target.key==5){++exact;stress.acknowledge(batch.events[0]);}else failed=true;
                phase.arrive_and_wait();
            }
        });
        for(unsigned group=0;group<groups;++group){
            for(unsigned step=1;step<=2;++step){const std::uint64_t id=std::uint64_t(group)*perGroup+step;next[0]=binding(id,id,0);if(!stress.publish(next)||!stress.set(0,.5f))failed=true;if(step==1){phase.arrive_and_wait();phase.arrive_and_wait();}}
            phase.arrive_and_wait();
            for(unsigned step=3;step<=perGroup;++step){const std::uint64_t id=std::uint64_t(group)*perGroup+step;next[0]=binding(id,id,0);if(!stress.publish(next)||!stress.set(0,.5f))failed=true;if(step%16==0)std::this_thread::yield();}
            phase.arrive_and_wait();
            if(!stress.set(0,.75f))failed=true;
            phase.arrive_and_wait();phase.arrive_and_wait();
        }
        audio.join();
        check(!failed&&exact==groups&&staleChecked==groups,"concurrent revision publication consistency and exact post-burst events");
        const auto revision=stress.bindingRevision(0);next[0]=binding(20001,20001,.25f);check(stress.publish(next),"next revision");
        const std::array<HostLaneBus::Write,1> stale{{{0,.75f,revision}}};check(!stress.setBatch(stale)&&stress.get(0)==.25f,"stale timed host write must not touch replacement");
        const auto ms=std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-start).count();
        std::printf("%s: %u concurrent captures, %u observed events, %u exact endpoints, %lld ms\n",paced?"paced":"burst",captures,observed,exact,static_cast<long long>(ms));
    }
    std::printf("%u checks passed\n",checks);
}
