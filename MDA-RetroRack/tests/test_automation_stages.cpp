#include "../src/AutomationStages.hpp"
#include "../research/portable-pilot/Batch7DSP.hpp"
#include <cstdio>
#include <cstdlib>
#include <numbers>
#include <source_location>
#include <vector>
using namespace mda_rack::automation;
static void check(bool b,std::source_location loc=std::source_location::current()){
    if(!b){std::fprintf(stderr,"%u: check failed\n",loc.line());std::abort();}
}
struct Queue {
    std::vector<Point> points;unsigned reads{};
    static bool get(void* p,int i,Point& out) noexcept {
        auto& q=*static_cast<Queue*>(p);++q.reads;
        if(i<0||std::size_t(i)>=q.points.size())return false;
        out=q.points[std::size_t(i)];return true;
    }
    QueueReader reader(){return {this,get};}
};
static void leslie(batch7_dsp::Leslie& d,std::vector<float>& l,std::vector<float>& r,int at,int n){
    std::vector<float> a(n),b(n);const float* in[]{l.data()+at,r.data()+at};float* out[]{a.data(),b.data()};
    d.processReplacing(in,out,n);std::copy(a.begin(),a.end(),l.begin()+at);std::copy(b.begin(),b.end(),r.begin()+at);
}
int main(){
    Block<450> plan;std::array<float,450> initial{};initial[0]=1;initial[4]=.5f;std::bitset<450> discrete;discrete.set(1);
    unsigned frames=0,scenes=0;
    for(float rate:{44100.f,48000.f,96000.f})for(int n:{63,128,512,8193})for(bool reverse:{false,true})for(bool bypass:{false,true}){
        const int capacity=8192;const int on=n/3,off=2*n/3;
        Queue ramp{{{n-1,.75}}},master{{{n-1,.5}}},gate{{{on,1.},{off,0.}}},unused{{{n-1,1.}}};
        std::array<StageLanes,3> stages{{{{{20,9},{33,1}}},{{{4,1},{5,1}}},{{{0,1},{0,0}}}}};
        if(reverse)std::swap(stages[0],stages[1]);
        std::vector<float> l(n),r(n),dryL(n),dryR(n);
        for(int i=0;i<n;++i){const double t=double(i)/rate;l[i]=float(.2*std::sin(2*std::numbers::pi_v<double>*437*t));r[i]=float(.15*std::sin(2*std::numbers::pi_v<double>*683*t));}
        const auto inputL=l,inputR=r;auto a=l,b=r;
        batch7_dsp::Leslie actual(rate),reference(rate);
        check(plan.begin(n)&&plan.add(4,ramp.reader(),1,.5)&&plan.add(0,master.reader(),1,1)&&plan.add(449,unused.reader(),1,0));
        if(bypass)check(plan.add(1,gate.reader(),2,0,true));
        int actualCalls=0,referenceCalls=0,commits=0;
        check(executeStages(plan,n,capacity,initial,discrete,1,stages,[]{return true;},
            [&](int at,int count,bool isBypass){
                check(isBypass==(bypass&&at>=on&&at<off));
                std::copy_n(l.begin()+at,count,dryL.begin()+at);std::copy_n(r.begin()+at,count,dryR.begin()+at);return true;
            },[&](std::size_t stage,int chunk,int at,int count,const auto& values){
                check(at>=chunk&&at+count<=chunk+capacity);
                if(stage==std::size_t(reverse?1:0)){leslie(actual,l,r,at,count);++actualCalls;}
                else if(stage==std::size_t(reverse?0:1)){
                    const float g=std::pow(10.f,2*(values[4]-.5f));for(int i=at;i<at+count;++i){l[i]*=g;r[i]*=g;}
                }else{for(int i=at;i<at+count;++i){l[i]=std::lerp(dryL[i],l[i],values[0]);r[i]=std::lerp(dryR[i],r[i],values[0]);}}
                return true;
            },[&](const auto& values,const auto& changed){check(values[0]==.5f&&values[4]==.75f&&values[449]==1.f&&values[1]==0&&changed[0]&&changed[4]&&changed[449]);++commits;return true;}));
        // Independent direct oracle: split only at global bypass or fixed
        // scratch boundary, then process entire original Leslie span once.
        for(int at=0;at<n;){
            const bool isBypass=bypass&&at>=on&&at<off;
            int end=std::min(n,at+capacity);
            if(bypass&&at<on)end=std::min(end,on);
            else if(isBypass)end=std::min(end,off);
            if(!isBypass){
                auto gain=[&]{for(int i=at;i<end;++i){const float v=float(.5+.25*double(i+1)/n);const float g=std::pow(10.f,2*(v-.5f));a[i]*=g;b[i]*=g;}};
                if(reverse)gain();
                leslie(reference,a,b,at,end-at);++referenceCalls;
                if(!reverse)gain();
                for(int i=at;i<end;++i){float mix=float(1.-.5*double(i+1)/n);a[i]=std::lerp(inputL[i],a[i],mix);b[i]=std::lerp(inputR[i],b[i],mix);}
            }
            at=end;
        }
        check(commits==1&&actualCalls==referenceCalls);
        for(int i=0;i<n;++i){check(l[i]==a[i]&&r[i]==b[i]);++frames;}
        ++scenes;
    }
    // Flush, skipped/unused lane delivery and duplicate stage rejection.
    Queue q{{{0,.75}}};std::array<StageLanes,1> stages{{{{{4,1},{0,0}}}}};unsigned commits=0;
    auto never=[](auto...){std::abort();return false;};
    auto commit=[&](const auto& v,const auto& changed){check(v[4]==.75f&&changed[4]);++commits;return true;};
    check(plan.begin(0)&&plan.add(4,q.reader(),1,.5));
    check(executeStages(plan,0,8192,initial,discrete,1,stages,[]{return true;},never,never,commit));
    check(plan.begin(1)&&plan.add(4,q.reader(),1,.5));stages[0][1]={4,1};
    check(!executeStages(plan,1,8192,initial,discrete,1,stages,[]{return true;},never,never,commit)&&commits==1);
    std::printf("%u serial rack scenes, %u bit-exact stereo frames, both orders, bypass, 8192 boundary, unused lane and flush PASS\n",scenes,frames);
}
