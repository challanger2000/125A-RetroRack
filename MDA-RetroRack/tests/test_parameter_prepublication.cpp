#include "../src/AutomationStages.hpp"
#include "../src/ParameterBank.hpp"
#include <cstdio>
#include <cstdlib>
#include <source_location>
#include <vector>
using namespace mda_rack::automation;
using Bank=ParameterBank<450>;
using Result=Bank::Result;
static void check(bool b,std::source_location l=std::source_location::current()){
    if(!b){std::fprintf(stderr,"%u: failed\n",l.line());std::abort();}
}
struct Queue {
    std::vector<Point> points;unsigned reads{};
    static bool get(void* p,int i,Point& point) noexcept {
        auto& q=*static_cast<Queue*>(p);++q.reads;
        if(i<0||std::size_t(i)>=q.points.size())return false;
        point=q.points[std::size_t(i)];return true;
    }
    QueueReader reader(){return {this,get};}
};
int main(){
    std::bitset<450> discrete;discrete.set(1);
    std::array<StageLanes,1> stages{{{{{4,1},{5,1}}}}};
    unsigned scenes=0,framesChecked=0;
    for(int frames:{0,1,63,128,8193})for(bool bypass:{false,true})for(bool conflict:{false,true}){
        Bank::State entry;entry.values.fill(.5f);entry.values[1]=bypass?1.f:0.f;
        Bank bank(entry);Block<450> plan;
        Queue ramp{{{frames?frames-1:0,.75}}},flat{{{0,.5}}},empty{};
        check(plan.begin(frames)&&plan.add(4,ramp.reader(),1,.5)&&plan.add(5,flat.reader(),1,.5)&&plan.add(6,empty.reader(),0,.5));
        // Independent edits accepted during queue planning. Group commits
        // to the current bank, not a stale full copy of the entry values.
        check(bank.set(1,5,.9f)==Result::committed&&bank.set(1,6,.25f)==Result::committed);
        std::array<Bank::ReadView,8> held{};
        if(conflict){for(unsigned i=0;i<8;++i){check(bank.set(1,449,float(i)/16)==Result::committed);held[i]=bank.view();check(bool(held[i]));}}
        Bank::State before;check(bank.snapshot(before));
        unsigned prepared=0,rendered=0,completed=0,published=0;
        std::bitset<450> modified;modified.set(17);
        auto prepare=[&](int,int,bool){++prepared;return true;};
        auto render=[&](std::size_t,int,int at,int count,const auto& values){
            Bank::State current;check(bank.snapshot(current)&&current.values[4]==.75f&&current.values[5]==.5f);
            for(int i=at;i<at+count;++i){check(values[4]==float(.5+.25*double(i+1)/frames));check(values[5]==.5f);++framesChecked;}
            rendered+=unsigned(count);return true;
        };
        auto finish=[&](const auto& values,const auto& mask){check(values[4]==.75f&&values[5]==.5f&&mask.count()==2);++completed;return true;};
        auto publish=[&](const auto& values,const auto& mask){
            check(prepared==0&&rendered==0&&values[4]==.75f&&values[5]==.5f&&mask.count()==2);
            const auto result=bank.group(1,values,mask,8,&modified);
            if(result!=Result::committed){check(conflict&&result==Result::conflict);return false;}
            check(!conflict&&modified.count()==2&&modified[4]&&modified[5]);++published;return true;
        };
        const bool ok=executeStages(plan,frames,8192,entry.values,discrete,1,stages,[]{return true;},prepare,render,finish,publish);
        Bank::State after;check(bank.snapshot(after));
        if(conflict)check(!ok&&prepared==0&&rendered==0&&completed==0&&published==0&&after.values==before.values&&modified.count()==1&&modified[17]);
        else check(ok&&published==1&&completed==1&&rendered==unsigned(bypass?0:frames)&&after.values[4]==.75f&&after.values[5]==.5f&&after.values[6]==.25f);
        ++scenes;
    }
    // Scalar result flags describe the CAS's actual preceding revision.
    Bank bank;bool changed=true;check(bank.set(1,4,0.f,8,&changed)==Result::committed&&!changed);
    check(bank.set(1,4,.75f,8,&changed)==Result::committed&&changed);
    check(bank.set(1,4,.75f,0,&changed)==Result::conflict&&changed);
    // Recall before publication must not advance any DSP or save old values.
    Bank::State entry;check(bank.snapshot(entry));Block<450> plan;Queue q{{{0,.5}}};
    check(plan.begin(128)&&plan.add(4,q.reader(),1,.75));Bank::State replacement;replacement.epoch=2;replacement.values.fill(.125f);
    check(bank.recall(1,replacement)==Result::committed);
    auto never=[](auto...){std::abort();return false;};
    check(!executeStages(plan,128,8192,entry.values,discrete,1,stages,[]{return true;},never,never,never,
        [&](const auto& values,const auto& mask){return bank.group(1,values,mask)==Result::committed;}));
    check(bank.snapshot(entry)&&entry.epoch==2&&entry.values==replacement.values);
    std::printf("%u group publication scenes, %u rendered frames, all-slot conflicts before DSP, constant endpoints and recall PASS\n",scenes,framesChecked);
}
