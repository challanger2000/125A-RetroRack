#include "../src/AutomationBlock.hpp"
#include "../research/portable-pilot/Batch7DSP.hpp"
#include "PartitionProbe.hpp"
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <source_location>
using namespace mda_rack::automation;
static void check(bool b,std::source_location loc=std::source_location::current()){
    if(!b){std::fprintf(stderr,"%u: check failed\n",loc.line());std::abort();}
}
struct Queue {
    Point endpoint;
    unsigned reads{};
    static bool get(void* p,int i,Point& out) noexcept {
        auto& q=*static_cast<Queue*>(p);++q.reads;
        if(i!=0)return false;
        out=q.endpoint;return true;
    }
    QueueReader reader(){return {this,get};}
};
// Equal unwritten buffers must not masquerade as partition equivalence.
static void checkOutputCompleteness(){
    struct Dummy {};
    auto make=[] {return std::make_unique<Dummy>();};
    unsigned controls=0,detected=0;
    for(unsigned segment:{8u,4u,1u})for(int kind=0;kind<6;++kind){
        auto render=[=](Dummy&,const float* l,const float* r,float* a,float* b,unsigned n){
            for(unsigned i=0;i<n;++i){
                if(kind!=1&&!(kind==2&&i==n-1))a[i]=kind==5?0.f:l[i];
                if(kind!=1&&!(kind==3&&i==n-1))b[i]=kind==5?0.f:r[i];
                if(kind==4)b[i]=std::numeric_limits<float>::infinity();
            }
            return true;
        };
        const bool valid=kind==0||kind==5;
        bool rejected=false;
        try{
            const auto result=mda_rack::partition_probe::compare(17,8,segment,make,render);
            check(valid&&result.changed==0&&result.peak==0&&
                  (kind==0?result.referenceRms>0:result.referenceRms==0));
        }catch(const std::runtime_error&){rejected=true;}
        check(rejected!=valid);
        if(valid)++controls;else ++detected;
    }
    check(controls==6&&detected==12);
    std::printf("Partition output completeness: %u controls, %u missing/nonfinite output rejections PASS\n",controls,detected);
}
int main(){
    checkOutputCompleteness();
    Block<450> plan;std::bitset<450> leslie,overdrive;leslie.set(20);overdrive.set(4);
    unsigned checked=0,blocks=0;
    for(unsigned rate:{44100u,48000u,96000u}){
        auto reference=std::make_unique<batch7_dsp::Leslie>(float(rate));
        auto projected=std::make_unique<batch7_dsp::Leslie>(float(rate));
        std::array<float,512> l{},r{},a{},b{},x{},y{};
        auto render=[](auto& d,const float* l,const float* r,float* a,float* b,unsigned n){const float* in[]{l,r};float* out[]{a,b};d.processReplacing(in,out,int(n));};
        for(unsigned first=0;first<rate;first+=512){
            const int n=int(std::min(512u,rate-first));
            for(int i=0;i<n;++i){const double t=double(first+i)/rate;l[i]=float(.2*std::sin(2*std::numbers::pi_v<double>*437*t));r[i]=float(.15*std::sin(2*std::numbers::pi_v<double>*683*t));}
            Queue ramp{{n-1,.75}};
            check(plan.begin(n)&&plan.add(4,ramp.reader(),1,.5)&&plan.seal());
            // An unchanged Leslie must execute the original host block once,
            // not once per sample of a different module's ramp.
            const auto reads=ramp.reads;
            Batch batch;check(plan.select(leslie)&&plan.advance(0,batch));
            check(batch.end==n&&batch.updates.empty()&&ramp.reads==reads);
            const auto poison=std::numeric_limits<float>::quiet_NaN();
            a.fill(poison);b.fill(poison);x.fill(poison);y.fill(poison);
            render(*reference,l.data(),r.data(),a.data(),b.data(),unsigned(n));
            render(*projected,l.data(),r.data(),x.data(),y.data(),unsigned(batch.end));
            for(int i=0;i<n;++i){check(a[i]==x[i]&&b[i]==y[i]);++checked;}
            // The unrelated lane still receives all exact ramp values.
            // Repeat the projection twice to verify independent cursor rewind.
            for(unsigned repeat=0;repeat<2;++repeat){
                check(plan.select(overdrive));float value=.5f;
                for(int at=0;at<n;){check(plan.advance(at,batch));for(auto u:batch.updates){check(u.lane==4);value=u.value;}
                    for(int i=at;i<batch.end;++i)check(std::abs(value-(.5+.25*double(i+1)/n))<1e-7);
                    at=batch.end;
                }
                check(value==.75f);
            }
            ++blocks;
        }
        auto make=[=]{return std::make_unique<batch7_dsp::Leslie>(float(rate));};
        auto measured=[&](auto& d,const float* l,const float* r,float* a,float* b,unsigned n){render(d,l,r,a,b,n);return true;};
        for(unsigned segment:{512u,128u,32u,1u}){
            auto diff=mda_rack::partition_probe::compare(rate,512,segment,make,measured);
            if(segment==512)check(diff.changed==0&&diff.peak==0);
            if(segment==1)check(diff.peak>.01);
            std::printf("Leslie %u segment %u changed %zu/%u peak %.9g rms %.9g reference rms %.9g\n",rate,segment,diff.changed,rate,diff.peak,diff.rms,diff.referenceRms);
        }
    }
    // Include a shared global bypass lane when projecting a stage; otherwise
    // an unrelated effect's own ramp must not force boundaries here.
    Queue global{{63,1.}},unrelated{{127,.75}};leslie.set(1);
    check(plan.begin(128)&&plan.add(1,global.reader(),1,0.,true)&&plan.add(4,unrelated.reader(),1,.5)&&plan.seal()&&plan.select(leslie));
    Batch batch;check(plan.advance(0,batch)&&batch.end==63&&batch.updates.empty());
    check(plan.advance(63,batch)&&batch.end==128&&batch.updates.size()==1&&batch.updates[0].lane==1&&batch.updates[0].value==1.f);
    std::printf("%u unchanged Leslie blocks, %u bit-exact stereo frames, two independent ramp projections and shared bypass PASS\n",blocks,checked);
}
