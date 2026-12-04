#include "../src/ParameterWriteActivity.hpp"
#include "../src/HostParameterGroup.hpp"
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <source_location>
using mda_rack::automation::ParameterWriteActivity;
static void check(bool b,std::source_location l=std::source_location::current()){
    if(!b){std::fprintf(stderr,"%u: failed\n",l.line());std::abort();}
}
int main(){
    ParameterWriteActivity activity;
    mda_rack::automation::HostParameterGroup group;
    std::array<std::atomic<unsigned>,450> words{};
    std::array<unsigned,450> saved{};
    auto read=[&](std::size_t i){return words[i].load();};
    auto combined=[&](auto reader){
        std::array<unsigned,450> staged{};
        if(!activity.stable([&]{return group.snapshot(staged,reader);}))return false;
        saved=staged;return true;
    };
    auto capture=[&]{return combined(read);};
    auto set=[&](unsigned lane,unsigned value){auto guard=activity.begin();words[lane].store(value);};
    check(capture());unsigned rejected=0;
    for(unsigned n=1;n<=200;++n){
        auto previous=saved;
        {
            auto first=activity.begin();words[0].store(n);
            {auto second=activity.begin();words[1].store(n);check(!capture()&&saved==previous);++rejected;}
            check(!capture()&&saved==previous);++rejected;
        }
        check(capture()&&saved[0]==n&&saved[1]==n);
        previous=saved;
        // Both setters finish between two reads; the sampled pair would be
        // old first / new second, which never existed in the actual order.
        check(!combined([&](std::size_t i){
            if(i==1){set(0,n+1);set(1,n+1);}
            return read(i);
        })&&saved==previous);++rejected;
        check(capture()&&saved[0]==n+1&&saved[1]==n+1);
    }
    // A group remains protected between individually completed writes.
    for(unsigned n=201;n<=300;++n){
        const auto previous=saved;
        {auto guard=group.begin();check(bool(guard));set(0,n);check(!capture()&&saved==previous);++rejected;set(1,n);}
        check(capture()&&saved[0]==n&&saved[1]==n);
    }
    // Two simultaneous independent setters may both succeed. No exclusive
    // admission gate, including while a reader is trying to capture.
    std::atomic<bool> go=false;std::atomic<unsigned> finished{};
    std::array<std::thread,2> writers;
    for(unsigned lane=0;lane<2;++lane)writers[lane]=std::thread([&,lane]{
        while(!go.load())std::this_thread::yield();
        for(unsigned n=1;n<=20000;++n){auto guard=activity.begin();words[lane].store(n);}
        ++finished;
    });
    go=true;unsigned accepted=0,conflicts=0;
    for(unsigned i=0;i<2000;++i){auto previous=saved;
        if(capture()){check(saved[0]<=20000&&saved[1]<=20000);++accepted;}
        else{check(saved==previous);++conflicts;}
    }
    for(auto& writer:writers)writer.join();
    check(finished==2&&capture()&&saved[0]==20000&&saved[1]==20000);
    std::printf("%u forced snapshot conflicts, 40000 completed concurrent writer operations, 2000 attempts (%u accepted/%u rejected), final snapshot PASS\n",rejected,accepted,conflicts);
}
