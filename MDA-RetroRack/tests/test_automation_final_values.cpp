#include "../src/AutomationStages.hpp"
#include "../src/AutomationRender.hpp"
#include <cstdio>
#include <cstdlib>
#include <source_location>
using namespace mda_rack::automation;
static void check(bool b,std::source_location l=std::source_location::current()){
    if(!b){std::fprintf(stderr,"%u: failed\n",l.line());std::abort();}
}
struct Queue {
    Point p;
    static bool get(void* object,int i,Point& point) noexcept {
        if(i!=0)return false;
        point=static_cast<Queue*>(object)->p;return true;
    }
    QueueReader reader(){return {this,get};}
};
int main(){
    Block<450> plan;std::array<float,450> initial{},saved{};initial.fill(.5f);initial[1]=0;
    std::bitset<450> discrete;discrete.set(1);
    const std::array<StageLanes,1> stages{{{{{4,1},{0,0}}}}};
    unsigned cases=0;
    for(int frames:{0,1,63,128,8193})for(bool bypass:{false,true})for(bool stagePath:{false,true}){
        auto values=initial;values[1]=bypass?1.f:0.f;saved=values;
        Queue constant{{frames?frames-1:0,.5}},gate{{0,double(values[1])}};
        check(plan.begin(frames)&&plan.add(4,constant.reader(),1,.5)&&plan.add(449,constant.reader(),1,.5)&&plan.add(17,constant.reader(),0,.5)&&plan.add(1,gate.reader(),1,values[1],true));
        // Changes accepted after the entry snapshot: explicit host lanes
        // win when the group commits; empty and absent lanes retain edits.
        saved[4]=.9f;saved[449]=.25f;saved[1]=bypass?0.f:1.f;saved[17]=.125f;saved[18]=.875f;
        unsigned commits=0;
        auto commit=[&](const auto& v,const auto& mask){
            check(mask.count()==3&&mask[4]&&mask[449]&&mask[1]);
            for(unsigned i=0;i<450;++i)if(mask[i])saved[i]=v[i];
            ++commits;return true;
        };
        if(stagePath)check(executeStages(plan,frames,8192,values,discrete,1,stages,[]{return true;},[](int,int,bool){return true;},[](std::size_t,int,int,int,const auto&){return true;},commit));
        else check(execute(plan,frames,values,discrete,[]{return true;},[](int,int,const auto&){return true;},commit));
        check(commits==1&&saved[4]==.5f&&saved[449]==.5f&&saved[1]==values[1]&&saved[17]==.125f&&saved[18]==.875f);++cases;
    }
    std::puts("20 explicit constant endpoint cases: active, unused, bypass, flush, empty/absent lane isolation PASS");
}
