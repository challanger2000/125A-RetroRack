#include "../src/AutomationStages.hpp"
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <source_location>
using namespace mda_rack::automation;
static void check(bool b,std::source_location l=std::source_location::current()){if(!b){std::fprintf(stderr,"line %u\n",l.line());std::abort();}}
constexpr int frames=5;
struct Queue {
    std::array<Point,frames> points{};int count=0;
    static bool get(void* ptr,int i,Point& p)noexcept{auto& q=*static_cast<Queue*>(ptr);if(i<0||i>=q.count)return false;p=q.points[i];return true;}
    QueueReader reader(){return {this,get};}
    void add(int i,double v){points[count++]={i,v};}
    float expected(int at,float initial,bool discrete)const{
        int left=-1;double a=initial;
        for(int k=0;k<count;++k){const auto p=points[k];if(at<p.offset){if(!discrete)a=(a*(p.offset-at)+p.value*(at-left))/(p.offset-left);break;}a=p.value;left=p.offset;}
        return discrete?(a>=.5?1.f:0.f):float(a);
    }
};
int main(){
    unsigned long long cases=0,stageSamples=0,skipped=0;
    for(unsigned code=0;code<1024;++code)for(unsigned gate=0;gate<32;++gate)for(int capacity:{1,3,5})for(float previous:{0.f,.5f,1.f})for(bool reverse:{false,true}){
        std::array<Queue,4> q{};unsigned digits=code;
        for(int i=0;i<frames;++i){unsigned d=digits%4;digits/=4;if(d)q[1].add(i,.5*(d-1));if((gate>>i)&1)q[0].add(i,double(i%2));}
        // A second stage with stepped non-binary host points and a third,
        // unused continuous lane exercise both endpoint and bypass delivery.
        for(int i=0;i<frames;++i){const unsigned d=(code>>(2*(frames-1-i)))&3;if(d)q[2].add(i,.25*d);if((code>>(i+1))&1)q[3].add(i,.25*(i%4));}
        std::array<float,4> initial{float(gate&1),previous,float(reverse),.25f};
        std::bitset<4> discrete;discrete.set(0);discrete.set(2);
        std::bitset<4> mask;std::array<float,4> ends{};
        Block<4> plan;check(plan.begin(frames));
        for(unsigned lane=0;lane<4;++lane){check(plan.add(lane,q[lane].reader(),q[lane].count,initial[lane],discrete[lane]));mask[lane]=q[lane].count!=0;ends[lane]=q[lane].expected(frames-1,initial[lane],discrete[lane]);}
        std::array<StageLanes,2> stages{{{{{1,1},{0,0}}},{{{2,1},{0,0}}}}};if(reverse)std::swap(stages[0],stages[1]);
        std::array<int,frames> prepared{},visit{};std::array<float,frames> actual{};unsigned publications=0,commits=0;
        auto verify=[&](const auto& values,const auto& changed){check(values==ends&&changed==mask);};
        check(executeStages(plan,frames,capacity,initial,discrete,0,stages,[]{return true;},
            [&](int at,int n,bool bypass){check(publications==1&&commits==0&&n>0&&n<=capacity);for(int i=at;i<at+n;++i){check(prepared[i]++==0&&bypass==(q[0].expected(i,initial[0],true)!=0));actual[i]=float(i+1);if(bypass)++skipped;}return true;},
            [&](std::size_t stage,int chunk,int at,int n,const auto& values){check(n>0&&at>=chunk&&at+n<=frames);unsigned lane=stages[stage][0].first;for(int i=at;i<at+n;++i){check(prepared[i]==1&&q[0].expected(i,initial[0],true)==0&&visit[i]++==int(stage));float v=q[lane].expected(i,initial[lane],discrete[lane]);check(values[lane]==v);if(lane==1)actual[i]*=1+values[lane];else actual[i]+=values[lane];++stageSamples;}return true;},
            [&](const auto& v,const auto& changed){verify(v,changed);++commits;return true;},
            [&](const auto& v,const auto& changed){verify(v,changed);++publications;return true;}));
        check(publications==1&&commits==1);
        for(int i=0;i<frames;++i){float expected=float(i+1);bool bypass=q[0].expected(i,initial[0],true)!=0;check(prepared[i]==1&&visit[i]==(bypass?0:2));if(!bypass){float a=q[1].expected(i,initial[1],false),b=q[2].expected(i,initial[2],true);if(reverse){expected+=b;expected*=1+a;}else{expected*=1+a;expected+=b;}}check(actual[i]==expected);}++cases;
    }
    std::printf("%llu exhaustive five-frame scenes, %llu stage-sample checks, %llu bypassed frames; exact values, stage order, publication and commit PASS\n",cases,stageSamples,skipped);
}
