#include "../src/RackCheckedBuffers.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <vector>
using Clock=std::chrono::steady_clock;
namespace checked=rack_checked_buffer_dsp;
static void check(bool b){if(!b)std::abort();}
template<class D> void originalScan(const D& d){
    if constexpr(std::is_same_v<D,batch7_dsp::Combo>){for(float x:d.buffer)check(std::isfinite(x));for(float x:d.buffe2)check(std::isfinite(x));}
    else if constexpr(std::is_same_v<D,batch7_dsp::Leslie>){for(float x:d.hbuf)check(std::isfinite(x));}
    else{for(const auto* p:{d.car0,d.car1,d.buf0,d.buf1})for(int i=0;i<1600;++i)check(std::isfinite(p[i]));}
}
template<class A,class B> void measure(const char* name,int lane,float center){
    for(int count:{1,12})for(int frames:{64,128}){
        constexpr float rate=96000.f;
        constexpr int warmup=64, measured=500;
        std::vector<A> refs;std::vector<B> candidates;
        refs.reserve(count);candidates.reserve(count);
        for(int i=0;i<count;++i){refs.emplace_back(rate);candidates.emplace_back(rate);}
        // Nonzero dry signal avoids a permanently silent TalkBox cascade.
        if constexpr(std::is_same_v<A,batch8_dsp::TalkBox>)for(int i=0;i<count;++i){refs[i].setParameter(1,.7f);candidates[i].setParameter(1,.7f);}
        std::array<float,128> l{},r{},a{},b{},x{},y{};
        std::array<double,measured> old{},now{};
        float prev=center; double peak=0;
        for(int block=0;block<warmup+measured;++block){
            for(int i=0;i<frames;++i){const double t=double(block*frames+i)/rate;l[i]=float(.1*std::sin(6.283185307179586*437*t));r[i]=float(.08*std::sin(6.283185307179586*683*t));}
            const float target=center+(block%2?.02f:-.02f);
            auto render=[&](auto& rack,auto& outL,auto& outR){
                outL=l;outR=r;
                const auto start=Clock::now();
                for(auto& d:rack)for(int i=0;i<frames;++i){
                    const float value=float(double(prev)+(double(target)-prev)*double(i+1)/frames);
                    d.setParameter(lane,value);
                    float left=0,right=0;const float* in[]{&outL[i],&outR[i]};float* out[]{&left,&right};
                    d.processReplacing(in,out,1);
                    if constexpr(std::is_same_v<std::decay_t<decltype(d)>,A>)originalScan(d);else check(d.finite());
                    check(std::isfinite(left)&&std::isfinite(right));outL[i]=left;outR[i]=right;
                }
                return std::chrono::duration<double,std::micro>(Clock::now()-start).count();
            };
            double t1,t2;
            if(block%2){t2=render(candidates,x,y);t1=render(refs,a,b);}else{t1=render(refs,a,b);t2=render(candidates,x,y);}
            for(int i=0;i<frames;++i){check(a[i]==x[i]&&b[i]==y[i]);peak=std::max({peak,std::abs(double(a[i])),std::abs(double(b[i]))});}
            if(block>=warmup){old[block-warmup]=t1;now[block-warmup]=t2;}prev=target;
        }
        const auto budget=1.e6*frames/rate;
        auto report=[&](auto& times){std::sort(times.begin(),times.end());return std::array<double,3>{times[494],times.back(),double(std::count_if(times.begin(),times.end(),[&](double v){return v>budget;}))};};
        const auto before=report(old),after=report(now);
        std::printf("%s x%d %d frames: p99 %.3f -> %.3f us, max %.3f -> %.3f us, misses %.0f -> %.0f, peak %.9g, exact PCM\n",name,count,frames,before[0],after[0],before[1],after[1],before[2],after[2],peak);
    }
}
int main(){measure<batch7_dsp::Combo,checked::Combo>("Combo",4,.4f);measure<batch7_dsp::Leslie,checked::Leslie>("Leslie",5,.7f);measure<batch8_dsp::TalkBox,checked::TalkBox>("TalkBox",0,.5f);}
