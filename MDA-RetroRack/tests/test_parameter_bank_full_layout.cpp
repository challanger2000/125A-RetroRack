#include "../src/ParameterBank.hpp"
#include <array>
#include <atomic>
#include <bitset>
#include <cstdio>
#include <cstdlib>
#include <source_location>
#include <thread>
#include <limits>
// Actual production layout: master, bypass, 32 banks of 13 controls +
// bypass, then Output Trim. The older portable tests used 450 lanes.
constexpr unsigned N=2+32*14+1, trim=N-1;
using Bank=mda_rack::automation::ParameterBank<N>;
using Result=Bank::Result;
static void check(bool b,std::source_location l=std::source_location::current()) {
    if(!b){std::fprintf(stderr,"line %u\n",l.line());std::abort();}
}
int main(){
    Bank::State expected;expected.values[0]=expected.values[trim]=1.f;
    Bank bank(expected);Bank::State actual;
    unsigned groups=0,lanesChecked=0;
    for(unsigned epoch=1;epoch<=4;++epoch){
        for(unsigned lane=0;lane<N;++lane){
            for(float value:{0.f,.5f,1.f,1.f}){
                bool modified=false;bool changed=expected.values[lane]!=value;
                check(bank.set(epoch,lane,value,8,&modified)==Result::committed&&modified==changed);
                expected.values[lane]=value;check(bank.snapshot(actual)&&actual.epoch==epoch&&actual.values==expected.values);++lanesChecked;
            }
        }
        for(unsigned mode=0;mode<6;++mode){
            std::array<float,N> values{};std::bitset<N> mask,changes,modified;
            for(unsigned k=0;k<N;++k){mask[k]=mode==0|| (mode==1&&k%2==0)||(mode==2&&k%2!=0)||(mode==3&&k==trim)||(mode==4&&k!=trim);values[k]=float((k+mode)%5)/4.f;if(mask[k])changes[k]=expected.values[k]!=values[k];}
            modified.set();check(bank.group(epoch,values,mask,8,&modified)==Result::committed&&modified==changes);
            for(unsigned k=0;k<N;++k)if(mask[k])expected.values[k]=values[k];
            check(bank.snapshot(actual)&&actual.epoch==epoch&&actual.values==expected.values);++groups;
            modified.set();check(bank.group(epoch,values,mask,8,&modified)==Result::committed&&modified.none());++groups;
        }
        std::array<float,N> bad{};bad[trim]=std::numeric_limits<float>::quiet_NaN();std::bitset<N> mask,marker;mask.set(trim);marker.set(0);
        check(bank.group(epoch,bad,mask,8,&marker)==Result::invalid&&marker.count()==1&&marker[0]);
        bool untouched=true;check(bank.set(epoch,trim,.5f,0,&untouched)==Result::conflict&&untouched);
        check(bank.snapshot(actual)&&actual.values==expected.values);
        auto next=expected;++next.epoch;next.values.fill(.25f);check(bank.recall(epoch,next)==Result::committed);expected=next;
        check(bank.set(epoch,trim,0.f)==Result::stale&&bank.snapshot(actual)&&actual.epoch==expected.epoch&&actual.values==expected.values);
    }
    // Host edits all non-trim lanes atomically; controller owns only trim.
    // Every writer knows its own preceding accepted value independently,
    // so the changed flag must reflect the winning publication, not a failed retry.
    Bank concurrent;constexpr unsigned count=20000;
    std::atomic<bool> go=false;std::atomic<unsigned> hostAccepted{},trimAccepted{},reads{};
    std::atomic<float> hostLast{},trimLast{};
    std::thread host([&]{std::array<float,N> values{};std::bitset<N> mask;mask.set();mask.reset(trim);float last=0;
        while(!go.load())std::this_thread::yield();
        for(unsigned n=0;n<count;++n){float v=float((n/3)%16)/16;values.fill(v);std::bitset<N> changed;changed.set(trim);auto result=concurrent.group(1,values,mask,8,&changed);
            if(result==Result::committed){check(changed==(v==last?std::bitset<N>{}:mask));last=v;++hostAccepted;}
            else check(result==Result::conflict&&changed.count()==1&&changed[trim]);
        }hostLast=last;});
    std::thread gui([&]{float last=0;while(!go.load())std::this_thread::yield();for(unsigned n=0;n<count;++n){float v=float((n/3)%16)/16;bool changed=true;auto result=concurrent.set(1,trim,v,8,&changed);if(result==Result::committed){check(changed==(v!=last));last=v;++trimAccepted;}else check(result==Result::conflict&&changed);}trimLast=last;});
    go=true;
    for(unsigned n=0;n<count;++n)if(concurrent.snapshot(actual)){check(actual.epoch==1);for(unsigned k=1;k<trim;++k)check(actual.values[k]==actual.values[0]);check(actual.values[trim]>=0&&actual.values[trim]<=1);++reads;}
    host.join();gui.join();check(hostAccepted>0&&trimAccepted>0&&reads>0);check(concurrent.snapshot(actual));for(unsigned k=0;k<trim;++k)check(actual.values[k]==hostLast);check(actual.values[trim]==trimLast);
    std::printf("%u scalar edits, %u full-layout groups, 4 epoch transitions; concurrent host/trim accepted %u/%u and %u coherent reads PASS\n",lanesChecked,groups,hostAccepted.load(),trimAccepted.load(),reads.load());
}
