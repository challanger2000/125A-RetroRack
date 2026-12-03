#include "HostLaneBus.hpp"
#include <barrier>
#include <cstdio>
#include <cstdlib>
#include <thread>
using namespace retrorack;
static void check(bool b,const char* why){if(!b){std::fprintf(stderr,"%s\n",why);std::exit(1);}}
int main(){
    HostLaneBus bus;
    std::array<HostLaneBus::Write,HostLaneBus::capacity> batch{};
    for(std::size_t i=0;i<batch.size();++i)batch[i]={i,.75f};
    constexpr unsigned rounds=10000;
    std::barrier start(2),done(2);bool accepted=false;
    std::thread producer([&]{for(unsigned i=0;i<rounds;++i){start.arrive_and_wait();accepted=bus.setBatch(batch);done.arrive_and_wait();}});
    unsigned successes=0,busy=0,impossible=0;
    for(unsigned i=0;i<rounds;++i){
        for(std::size_t k=0;k<batch.size();++k)check(bus.set(k,.5f),"reset");
        start.arrive_and_wait();
        for(std::size_t k=0;k<batch.size();++k){while(!bus.set(k,.25f))std::this_thread::yield();}
        done.arrive_and_wait();
        HostLaneBus::Input state;check(bus.captureInput(state),"quiescent snapshot");
        bool invalid=false,seenLow=false;
        for(std::size_t k=0;k<batch.size();++k){const auto v=state.values[k];if(v==.25f)seenLow=true;else if(v!=.75f||seenLow||!accepted)invalid=true;}
        if(invalid)++impossible;
        if(accepted)++successes;else ++busy;
    }
    producer.join();
    std::printf("%u accepted groups, %u rejected groups, %u impossible final vectors\n",successes,busy,impossible);
    check(successes==rounds&&busy==0,"valid audio groups must not be rejected by the control producer");check(impossible==0,"partially committed or interleaved host batch");
    // Every rejection must precede ALL writes, even when only a later lane is stale.
    HostLaneBus::Bindings bindings{};bindings[0]={{1,1,1,5},{5,ParameterKind::continuous,0,8,2,0,0},.5f};
    check(bus.publish(bindings),"seed binding");const auto rev=bus.bindingRevision(0);
    const std::array<HostLaneBus::Write,2> stale{{{HostLaneBus::masterSlot,.125f},{0,.75f,rev+1}}};
    check(!bus.setBatch(stale)&&bus.get(HostLaneBus::masterSlot)==1.f&&bus.get(0)==.5f,"stale group left entire generation unchanged");
    // A competing rebind must either precede the entire old batch (reject)
    // or follow it (the unchanged lane retains its accepted value).
    HostLaneBus routeBus;HostLaneBus::Bindings routes{};
    routes[0]={{1,1,1,5},{5,ParameterKind::continuous,0,8,2,0,0},.5f};
    routes[1]={{1,2,2,5},{5,ParameterKind::continuous,0,8,2,0,0},.5f};
    check(routeBus.publish(routes),"initial two routes");
    std::array<HostLaneBus::Write,2> group{};bool committed=false;
    std::thread racing([&]{for(unsigned i=0;i<rounds;++i){start.arrive_and_wait();committed=routeBus.setBatch(group);done.arrive_and_wait();}});
    unsigned committedCount=0,rejectedCount=0,badCount=0;
    for(unsigned i=0;i<rounds;++i){
        check(routeBus.set(1,.5f),"unchanged lane reset");
        group={{{1,.75f,routeBus.bindingRevision(1)},{0,.75f,routeBus.bindingRevision(0)}}};
        start.arrive_and_wait();
        routes[0]->target.incarnation=static_cast<std::uint64_t>(i)+3;
        check(routeBus.publish(routes),"competing rebind");done.arrive_and_wait();
        if(routeBus.get(0)!=.5f||routeBus.get(1)!=(committed?.75f:.5f))++badCount;
        if(committed)++committedCount;else ++rejectedCount;
    }
    racing.join();std::printf("rebind race: %u accepted, %u rejected, %u partial/wrong-target groups\n",committedCount,rejectedCount,badCount);
    check(badCount==0,"rebind race must be atomic");
    const std::array<HostLaneBus::Write,2> ordered{{{1,.75f,routeBus.bindingRevision(1)},{0,.75f,routeBus.bindingRevision(0)}}};
    check(routeBus.setBatch(ordered)&&routeBus.get(1)==.75f&&routeBus.get(0)==.75f,"ordered batch accepted");
    routes[0]->target.incarnation+=1;check(routeBus.publish(routes),"ordered rebind");
    check(routeBus.get(1)==.75f&&routeBus.get(0)==.5f&&!routeBus.setBatch(ordered),"ordered stale batch rejected");
    // Recall must fence even an old queue for an unchanged UNBOUND slot.
    HostLaneBus projects;HostLaneBus::Input before{};check(projects.captureInput(before),"before project recall");
    const std::array<HostLaneBus::Write,1> oldProject{{{143,.75f,before.revisions[143]}}};
    check(projects.publish({},false,false,HostLaneBus::Globals{.25f,0.f}),"new project publication");
    check(projects.commitAudio(oldProject,nullptr,before.revisions[HostLaneBus::masterSlot])==HostLaneBus::Commit::stale&&projects.get(143)==0.f,"obsolete unbound queue cannot affect new project");
    std::puts("atomic host transaction PASS");
}
