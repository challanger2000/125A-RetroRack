#include "../research/portable-pilot/RackDegradeDSP.hpp"
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
using rack_degrade_dsp::Degrade;
static void check(bool b){if(!b)std::abort();}
int main(){
    unsigned cases=0,failures=0;
    for(float rate:{44100.f,48000.f,88200.f,96000.f})for(float setting:{.25f,.35f,.65f,.75f})for(int lane:{3,5}){
        Degrade control(rate),actual(rate);
        for(auto* d:{&control,&actual}){d->setParameter(0,1.f);d->setParameter(1,1.f);d->setParameter(2,setting);d->setParameter(3,.9f);d->setParameter(4,.5f);d->setParameter(5,.5f);}
        const int period=int(std::exp(18.f*std::abs(setting-.5f)));
        check(period>1&&control.left.tn==period&&actual.left.tn==period);
        float left=.25f,right=-.125f,a=0,b=0,x=0,y=0;
        const float* in[]{&left,&right};float* out[]{&a,&b};float* ref[]{&x,&y};
        int expected=1,updates=0,mismatches=0;double peak=0;
        for(int i=0;i<8192;++i){
            // Neither postfilter cutoff nor output gain changes sample/hold timing.
            actual.setParameter(lane,lane==3?(i%2?.91f:.9f):(i%2?.51f:.5f));
            control.processReplacing(in,ref,1);actual.processReplacing(in,out,1);
            if(expected==period){expected=0;++updates;}++expected;
            check(control.left.tcount==expected&&control.right.tcount==expected);
            check(!actual.left.conversionFault&&!actual.right.conversionFault&&std::isfinite(a)&&std::isfinite(b));
            if(actual.left.tcount!=expected||actual.right.tcount!=expected||actual.left.buf5!=control.left.buf5||actual.right.buf5!=control.right.buf5)++mismatches;
            peak=std::max({peak,std::abs(double(a)),std::abs(double(b))});
        }
        check(updates>0&&std::abs(control.left.buf5)>.1f&&std::abs(control.right.buf5)>.05f);
        const bool ok=mismatches==0&&peak>.05;
        std::printf("DECIMATOR rate=%.0f setting=%.2f lane=%d period=%d updates=%d mismatches=%d peak=%.9g %s\n",rate,setting,lane,period,updates,mismatches,peak,ok?"PASS":"FAIL");
        ++cases;failures+=!ok;
    }
    unsigned transitions=0;
    for(float rate:{44100.f,48000.f,88200.f,96000.f})for(float setting:{.25f,.35f,.65f,.75f})for(float next:{.26f,.74f}){
        Degrade d(rate);d.setParameter(2,setting);d.setParameter(1,1.f);d.setParameter(4,.5f);
        float left=.25f,right=-.125f,a=0,b=0;const float* in[]{&left,&right};float* out[]{&a,&b};
        for(int i=0;i<5;++i)d.processReplacing(in,out,1);
        const int period=int(std::exp(18.f*std::abs(next-.5f)));
        check(d.left.tcount==6&&d.left.buf0!=0.f);
        d.setParameter(2,next);
        check(d.left.tn==period&&d.right.tn==period);
        // Changing the target period preserves elapsed samples. Only a mode
        // switch discards the incompatible partial accumulation.
        const bool changedMode=(setting>.5f)!=(next>.5f);
        if(d.left.tcount!=6||d.right.tcount!=6||
           (changedMode&&(d.left.buf0!=0.f||d.right.buf0!=0.f)))++failures;
        int expected=6;
        for(int i=0;i<period*2;++i){
            d.processReplacing(in,out,1);if(expected>=period)expected=0;++expected;
            check(d.left.tcount==expected&&d.right.tcount==expected);
            check(!d.left.conversionFault&&!d.right.conversionFault&&std::isfinite(a)&&std::isfinite(b));
        }
        ++transitions;
    }
    std::printf("DECIMATOR_TOTAL cases=%u transitions=%u failures=%u\n",cases,transitions,failures);
    return failures?1:0;
}
