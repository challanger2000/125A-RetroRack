#include "../src/ParameterBank.hpp"
#include <cstdio>
#include <cstdlib>
#include <source_location>
#include <thread>
using Bank=mda_rack::automation::ParameterBank<450>;
using Result=Bank::Result;
static void check(bool b,std::source_location l=std::source_location::current()){
    if(!b){std::fprintf(stderr,"%u: failed\n",l.line());std::abort();}
}
int main(){
    Bank bank;std::array<Bank::ReadView,8> views;
    std::array<float,450> v{};std::bitset<450> mask;mask.set();
    unsigned retained=0,conflicts=0;
    for(unsigned cycle=0;cycle<200;++cycle){
        for(unsigned slot=0;slot<8;++slot){
            v.fill(float(slot+1)/16.f);
            check(bank.group(1,v,mask)==Result::committed);
            views[slot]=bank.view();check(bool(views[slot]));
            for(unsigned prior=0;prior<=slot;++prior){
                const auto* state=views[prior].get();check(state&&state->epoch==1);
                for(float value:state->values)check(value==float(prior+1)/16.f);
                ++retained;
            }
        }
        Bank::State saved;check(bank.snapshot(saved)&&saved.values==v);
        // Every slot is retained. All writers must reject without mutation.
        check(bank.group(1,v,mask)==Result::conflict);++conflicts;
        check(bank.set(1,449,.9f)==Result::conflict);++conflicts;
        Bank::State next;next.epoch=2;next.values.fill(.75f);
        check(bank.recall(1,next)==Result::conflict);++conflicts;
        Bank::State after;check(bank.snapshot(after)&&after.epoch==1&&after.values==saved.values);
        float value=-1.f;check(bank.readLane(449,value)&&value==.5f);
        check(!bank.readLane(450,value)&&value==.5f);
        check(!bank.readLane(449,value,0)&&value==.5f);
        // Moving a view transfers exactly one pin. Releasing just that pin
        // must immediately admit the next publication, despite seven held views.
        auto moved=std::move(views[0]);check(!views[0]&&moved.get()->values[0]==.0625f);
        moved.reset();check(!moved&&bank.set(1,449,.9f)==Result::committed);
        check(bank.readLane(449,value)&&value==.9f);
        for(unsigned prior=1;prior<8;++prior)for(float x:views[prior].get()->values)check(x==float(prior+1)/16.f);
        for(auto& view:views)view.reset();
    }
    // A held view remains exact while other threads repeatedly reuse slots.
    auto held=bank.view();const auto original=*held.get();
    std::atomic<bool> go=false,done=false;
    std::thread writer([&]{while(!go.load())std::this_thread::yield();
        for(unsigned i=0;i<20000;++i)check(bank.set(1,449,float(i%1024)/1024.f)==Result::committed);
        done=true;
    });
    go=true;
    for(unsigned i=0;i<20000;++i)check(held.get()->epoch==original.epoch&&held.get()->values==original.values);
    writer.join();check(done);held.reset();
    Bank::State final;check(bank.snapshot(final)&&final.values[449]==float(19999%1024)/1024.f);
    std::printf("%u held-revision checks, %u deterministic capacity conflicts, 20000 concurrent publications, exact retained data and recovery PASS\n",retained,conflicts);
}
