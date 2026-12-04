#include "../src/ParameterBank.hpp"
#include <atomic>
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
    Bank bank;Bank::State saved{};
    std::bitset<450> lanes;for(unsigned i=0;i<449;++i)lanes.set(i);
    std::array<float,450> v{};v.fill(.25f);
    check(bank.group(1,v,lanes)==Result::committed&&bank.snapshot(saved));
    for(unsigned i=0;i<449;++i)check(saved.values[i]==.25f);
    check(saved.values[449]==0.f);
    auto old=saved;v[448]=2.f;
    check(bank.group(1,v,lanes)==Result::invalid&&bank.snapshot(saved)&&saved.values==old.values);
    v[448]=.25f;check(bank.group(1,v,lanes,0)==Result::conflict&&bank.snapshot(saved)&&saved.values==old.values);
    check(bank.set(1,450,0.f)==Result::invalid&&bank.set(2,0,.5f)==Result::stale);
    // Two writers and a reader. Independent scalar updates do not share
    // the host group mask. All successful snapshots must be whole groups.
    constexpr unsigned count=20000;
    std::atomic<bool> go=false;std::atomic<unsigned> hostAccepted{},guiAccepted{},finished{};std::atomic<float> lastHost{.25f},lastGui{0.f};
    std::thread host([&]{while(!go.load())std::this_thread::yield();
        std::array<float,450> values{};
        for(unsigned n=0;n<count;++n){values.fill(float(n%1024)/1024.f);auto result=bank.group(1,values,lanes,8);check(result==Result::committed||result==Result::conflict);if(result==Result::committed){++hostAccepted;lastHost=values[0];}}
        ++finished;
    });
    std::thread gui([&]{while(!go.load())std::this_thread::yield();
        for(unsigned n=0;n<count;++n){auto result=bank.set(1,449,float(n%1024)/1024.f,8);check(result==Result::committed||result==Result::conflict);if(result==Result::committed){++guiAccepted;lastGui=float(n%1024)/1024.f;}}
        ++finished;
    });
    go=true;unsigned accepted=0,rejected=0;
    for(unsigned n=0;n<count;++n){old=saved;if(bank.snapshot(saved,8)){
        check(saved.epoch==1);for(unsigned i=1;i<449;++i)check(saved.values[i]==saved.values[0]);++accepted;
    }else{check(saved.values==old.values&&saved.epoch==old.epoch);++rejected;}}
    host.join();gui.join();check(finished==2&&hostAccepted>0&&guiAccepted>0);
    check(bank.snapshot(saved));for(unsigned i=0;i<449;++i)check(saved.values[i]==lastHost.load());check(saved.values[449]==lastGui.load());
    std::printf("20000 host and GUI attempts each: host %u accepted, GUI %u accepted, snapshots %u/%u accepted/rejected\n",hostAccepted.load(),guiAccepted.load(),accepted,rejected);
    // Recall races an old generation group and independent setter. A
    // successful newer recall must remain intact after both writers stop.
    unsigned stale=0;
    for(unsigned epoch=1;epoch<=200;++epoch){
        std::atomic<bool> start=false;
        std::thread a([&]{while(!start.load())std::this_thread::yield();for(unsigned i=0;i<32;++i){auto result=bank.group(epoch,v,lanes);if(result==Result::stale)break;check(result==Result::committed||result==Result::conflict);}});
        std::thread b([&]{while(!start.load())std::this_thread::yield();for(unsigned i=0;i<32;++i){auto result=bank.set(epoch,449,.75f);if(result==Result::stale)break;check(result==Result::committed||result==Result::conflict);}});
        start=true;Bank::State next;next.epoch=epoch+1;next.values.fill(.125f);
        Result result=Result::conflict;for(unsigned retry=0;retry<10000&&result==Result::conflict;++retry)result=bank.recall(epoch,next,8);
        a.join();b.join();check(result==Result::committed&&bank.snapshot(saved)&&saved.epoch==next.epoch&&saved.values==next.values);
        check(bank.group(epoch,v,lanes)==Result::stale&&bank.set(epoch,449,.9f)==Result::stale);stale+=2;
    }
    std::printf("200 concurrent recalls; %u explicit revoked writes; complete rollback and generation isolation PASS; bank storage %zu bytes\n",stale,sizeof(Bank));
}
