#include "../src/AutomationRender.hpp"
#include <cstdio>
#include <cstdlib>
#include <source_location>
#include <vector>
using namespace mda_rack::automation;
static void check(bool b,std::source_location loc=std::source_location::current()){
    if(!b){std::fprintf(stderr,"%u: check failed\n",loc.line());std::abort();}
}
struct Queue {
    std::vector<Point> points;
    unsigned* epoch{};bool revoke{};
    static bool get(void* p,int i,Point& out) noexcept {
        auto& q=*static_cast<Queue*>(p);
        if(i<0||std::size_t(i)>=q.points.size())return false;
        if(q.revoke&&i==1&&q.epoch)++*q.epoch;
        out=q.points[std::size_t(i)];return true;
    }
    QueueReader reader(){return {this,get};}
};
int main(){
    Block<450> plan;std::array<float,450> initial{},saved{};initial[0]=initial[1]=.5f;
    saved=initial;std::bitset<450> discrete;discrete.set(2);
    unsigned epoch=1,frames=0,commits=0;
    auto current=[&]{return epoch==1;};
    auto commit=[&](const auto& values,const auto& mask){check(current());for(unsigned i=0;i<450;++i)if(mask[i])saved[i]=values[i];++commits;return true;};
    for(int n:{63,128,257,512}){
        Queue q{{{n-1,.75}}},r{{{n-1,.25}}},b{{{n/2,1.}}};
        check(plan.begin(n)&&plan.add(0,q.reader(),1,.5)&&plan.add(1,r.reader(),1,.5)&&plan.add(2,b.reader(),1,0.,true));
        saved=initial;int next=0;
        check(execute(plan,n,initial,discrete,current,[&](int at,int count,const auto& values){
            check(at==next&&count>0&&saved==initial);
            for(int i=at;i<at+count;++i){
                check(std::abs(values[0]-(.5+.25*double(i+1)/n))<1e-7&&std::abs(values[1]-(.5-.25*double(i+1)/n))<1e-7);
                check(values[2]==float(i>=n/2));
                const float gain=values[2]?1.f:std::pow(10.f,2*(values[0]+values[1]-1.f));
                check(std::abs(.25f*gain-.25f)<1e-6&&std::abs(-.5f*gain+.5f)<1e-6);++frames;
            }
            next+=count;return true;
        },commit));
        check(next==n&&saved[0]==.75f&&saved[1]==.25f&&saved[2]==1.f);
    }
    unsigned revoked=0;
    for(unsigned mode=0;mode<3;++mode){
        epoch=1;saved=initial;auto before=commits;
        Queue q{{{58,.5},{59,.75}},&epoch};check(plan.begin(128)&&plan.add(0,q.reader(),2,.5));
        if(mode==0)++epoch; // recall during host planning
        if(mode==1)q.revoke=true; // recall during a subsequent borrowed point callback
        unsigned rendered=0;
        check(!execute(plan,128,initial,discrete,current,[&](int,int count,const auto&){rendered+=count;if(mode==2)++epoch;return true;},commit));
        check(commits==before&&saved==initial&&rendered==(mode==2?59u:0u));++revoked;
    }
    epoch=1;saved=initial;Queue flush{{{0,.875}}};check(plan.begin(0)&&plan.add(0,flush.reader(),1,.5));
    check(execute(plan,0,initial,discrete,current,[](int,int,const auto&){std::abort();return false;},commit));check(saved[0]==.875f);
    std::printf("%u stereo timeline frames, %u generation revocations, %u complete commits and no-audio flush PASS\n",frames,revoked,commits);
}
