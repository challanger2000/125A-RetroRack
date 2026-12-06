#include "../src/HostParameterGroup.hpp"
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <source_location>
using mda_rack::automation::HostParameterGroup;
static void check(bool b,std::source_location loc=std::source_location::current()){
    if(!b){std::fprintf(stderr,"%u: check failed\n",loc.line());std::abort();}
}
int main(){
    HostParameterGroup group;
    std::array<std::atomic<unsigned>,450> words{};
    std::array<unsigned,450> saved{};
    auto read=[&](std::size_t i){return words[i].load(std::memory_order_acquire);};
    auto capture=[&]{return group.snapshot(saved,read);};
    auto all=[&](unsigned v){for(auto x:saved)check(x==v);};
    auto write=[&](unsigned v){for(auto& x:words)x.store(v,std::memory_order_release);};
    check(capture());all(0);
    // F05: global writer-busy is not same-thread reentry. Test the actual
    // ownership guard with two live groups, a denied nested acquisition,
    // a separate control thread, explicit finish, and scope exit.
    HostParameterGroup other;
    for(unsigned i=0;i<64;++i){
        check(!group.ownedByCurrentThread()&&!other.ownedByCurrentThread());
        {
            auto guard=group.begin();check(guard&&group.ownedByCurrentThread());
            auto denied=group.begin();check(!denied&&group.ownedByCurrentThread());
            {
                auto nested=other.begin();check(nested&&other.ownedByCurrentThread()&&group.ownedByCurrentThread());
                std::thread ui([&]{
                    check(!group.idle()&&!other.idle());
                    check(!group.ownedByCurrentThread()&&!other.ownedByCurrentThread());
                    auto concurrent=group.begin();check(!concurrent&&!group.ownedByCurrentThread());
                });
                ui.join();
            }
            check(group.ownedByCurrentThread()&&!other.ownedByCurrentThread()&&other.idle());
            guard.finish();check(group.idle()&&!group.ownedByCurrentThread());
        }
        check(group.idle()&&other.idle()&&!group.ownedByCurrentThread()&&!other.ownedByCurrentThread());
    }
    std::puts("CODEX_GROUP_OWNERSHIP 64 independent-thread and nested-group controls PASS");
    for(unsigned n=1;n<=200;++n){
        auto previous=saved;
        {
            auto guard=group.begin();check(bool(guard)&&!group.idle());
            auto nested=group.begin();check(!nested);
            words[0].store(n,std::memory_order_release);
            check(!capture()&&saved==previous);
            write(n);
            check(!capture()&&saved==previous);
        }
        check(group.idle()&&capture());all(n);
        // Force a complete group to land between two reads of one snapshot.
        previous=saved;
        check(!group.snapshot(saved,[&](std::size_t i){
            if(i==1){auto guard=group.begin();check(bool(guard));write(n);}
            return read(i);
        })&&saved==previous);
    }
    std::atomic<bool> go=false,done=false;
    std::thread audio([&]{while(!go.load())std::this_thread::yield();
        for(unsigned n=201;n<=2200;++n){auto guard=group.begin();check(bool(guard));write(n);}
        done=true;
    });
    go=true;unsigned accepted=0,rejected=0;
    for(unsigned i=0;i<2000;++i){auto previous=saved;
        if(capture()){all(saved[0]);++accepted;}else{check(saved==previous);++rejected;}
    }
    audio.join();check(done&&capture());all(2200);
    std::printf("200 forced partial groups, 200 interleaved full groups, 2000 concurrent attempts (%u accepted/%u rejected), final coherent snapshot PASS\n",accepted,rejected);
}
