#include "../src/AutomationBlock.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <source_location>
#include <vector>
using namespace mda_rack::automation;
static void check(bool b,std::source_location loc=std::source_location::current()) {
    if(!b){std::fprintf(stderr,"%u: check failed\n",loc.line());std::abort();}
}
struct Queue {
    std::vector<Point> points;
    int fail=-1;
    static bool get(void* p,int i,Point& out) noexcept {
        const auto& q=*static_cast<Queue*>(p);
        if(i==q.fail||i<0||std::size_t(i)>=q.points.size())return false;
        out=q.points[std::size_t(i)];return true;
    }
    QueueReader reader() noexcept {return {this,get};}
};
// Independent direct piecewise affine oracle; no Curve or cursor.
static double expected(const Queue& q,int at,double previous,bool stepped=false){
    int x=-1;double y=previous;
    for(auto p:q.points){
        if(at<p.offset)return stepped?y:y+(p.value-y)*double(at-x)/double(p.offset-x);
        x=p.offset;y=p.value;
    }
    return y;
}
int main(){
    Block<450> block;unsigned scenes=0,frames=0,segments=0;
    for(int n:{1,2,63,128,257,512,8192}){
        std::array<Queue,4> queues;
        queues[0].points={{0,.5},{n-1,.75}};
        if(n==1)queues[0].points={{0,.75}};
        queues[1].points={{n-1,.25}};
        queues[2].points={{n/2,1.}};
        queues[3].points={{0,.5}};
        if(n>2){queues[3].points.push_back({n/2,.5});queues[3].points.push_back({n-1,.5});}
        std::array<float,4> values{.5f,.5f,0.f,.5f};const auto previous=values;
        check(block.begin(n));
        for(unsigned id=0;id<4;++id)check(block.add(id,queues[id].reader(),int(queues[id].points.size()),values[id],id==2));
        check(block.seal());
        for(int at=0;at<n;){Batch b;check(block.advance(at,b));++segments;
            for(auto u:b.updates){check(u.lane<4&&u.value!=values[u.lane]);values[u.lane]=u.value;}
            for(int i=at;i<b.end;++i){
                for(unsigned id=0;id<4;++id)check(std::abs(values[id]-expected(queues[id],i,previous[id],id==2))<1e-7);
                // Independent gain law for the two actual Overdrive gain
                // lanes, and step bypass. Both stereo channels checked.
                const float gain=values[2]>=.5f?1.f:std::pow(10.f,2*(values[0]+values[1]-1.f));
                const double g=expected(queues[2],i,0.,true)>=.5?1.:std::pow(10.,2*(expected(queues[0],i,.5)+expected(queues[1],i,.5)-1.));
                check(std::abs(.25f*gain-.25*g)<1e-6&&std::abs(-.5f*gain+.5*g)<2e-6);++frames;
            }
            at=b.end;
        }
        ++scenes;
    }
    // Redundant equal points must not split an unchanging original DSP block.
    Queue flat{{{0,.5},{17,.5},{127,.5}}};Batch result;
    check(block.begin(128)&&block.add(17,flat.reader(),3,.5)&&block.seal()&&block.advance(0,result));
    check(result.end==128&&result.updates.empty());
    // A flat segment before a ramp, interleaved with a second lane's event.
    Queue plateau{{{31,.5},{63,.75}}},step{{{16,1.}}};
    check(block.begin(128)&&block.add(0,plateau.reader(),2,.5)&&block.add(1,step.reader(),1,0.,true)&&block.seal());
    float a=.5f,b=0.f;
    for(int at=0;at<128;){check(block.advance(at,result));for(auto u:result.updates)(u.lane==0?a:b)=u.value;
        for(int i=at;i<result.end;++i)check(std::abs(a-expected(plateau,i,.5))<1e-7&&b==expected(step,i,0.,true));
        at=result.end;}
    // The exact formerly failing offset-59 jump: no early change and no
    // split before the true change boundary, despite two queue points.
    Queue jump{{{58,.5},{59,.75}}};
    check(block.begin(128)&&block.add(0,jump.reader(),2,.5)&&block.seal());
    check(block.advance(0,result)&&result.end==59&&result.updates.empty());
    check(block.advance(59,result)&&result.end==128&&result.updates.size()==1&&result.updates[0].value==.75f);
    // Same timeline with every host partition length 1..257. Endpoints
    // are exact dyadic values, so the oracle includes float delivery.
    unsigned partitionFrames=0;
    for(int length=1;length<=257;++length){
        float value=0.f;
        for(int offset=0;offset<1024;){
            int n=std::min(length,1024-offset);
            Queue end{{{n-1,double(offset+n)/1024.}}};
            check(block.begin(n)&&block.add(0,end.reader(),1,value)&&block.seal());
            for(int at=0;at<n;){check(block.advance(at,result));
                for(auto u:result.updates)value=u.value;
                for(int i=at;i<result.end;++i){check(value==float(offset+i+1)/1024.f);++partitionFrames;}
                at=result.end;
            }
            offset+=n;
        }
    }
    // All 450 lanes, with dense points on all lanes of an audio block.
    Queue dense;
    for(int i=0;i<128;++i)dense.points.push_back({i,double(i+1)/128.});
    check(block.begin(128));
    for(unsigned id=0;id<450;++id)check(block.add(id,dense.reader(),128,0.));
    check(block.seal());
    for(int at=0;at<128;++at){check(block.advance(at,result)&&result.end==at+1&&result.updates.size()==450);
        for(unsigned id=0;id<450;++id)check(result.updates[id].lane==id&&result.updates[id].value==float(at+1)/128.f);
    }
    // All 450 IDs, no heap-sized matrix and one virtual sample for flush.
    Queue flush{{{0,.75}}};check(block.begin(0));for(unsigned id=0;id<450;++id)check(block.add(id,flush.reader(),1,.5));
    check(block.seal()&&block.advance(0,result)&&result.end==1&&result.updates.size()==450);
    for(unsigned id=0;id<450;++id)check(result.updates[id].lane==id&&result.updates[id].value==.75f);
    // Every malformed group is rejected before a batch can be consumed.
    unsigned rejected=0;
    for(unsigned mode=0;mode<10;++mode){
        Queue q{{{0,.5},{1,.75}}};check(block.begin(2)&&block.add(0,flat.reader(),0,.5));
        unsigned id=1;int count=2;double prev=.5;
        switch(mode){case 0:id=0;break;case 1:id=450;break;case 2:count=-1;break;case 3:count=3;break;case 4:q.points[1].offset=0;break;case 5:q.points[1].offset=2;break;case 6:q.points[1].value=std::numeric_limits<double>::quiet_NaN();break;case 7:q.fail=1;break;case 8:prev=1.1;break;case 9:q.points[0].offset=-1;break;}
        check(!block.add(id,q.reader(),count,prev)&&!block.seal()&&!block.advance(0,result));++rejected;
    }
    check(block.begin(128)&&block.seal()&&block.advance(0,result)&&result.end==128&&result.updates.empty());
    std::printf("%u timeline scenes, %u stereo gain frames, %u segments, %u invalid groups, %u partition frames, 57600 dense updates, 450-lane flush, flat/step controls PASS; block storage %zu bytes\n",scenes,frames,segments,rejected,partitionFrames,sizeof(block));
}
