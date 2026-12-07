#include "../research/portable-pilot/Pilot.hpp"
#include <array>
#include <vector>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <algorithm>
using mda_pilot::Kernel;
using mda_pilot::Fx;
static void check(bool b){if(!b)std::abort();}
// Two independent copies of the original LEFT-channel recurrence.
// The historical right output uses the newly updated left feedback instead.
struct Mono {
    float phase=0,previous=0,delta=0,feedback=0;
    float step(float input){const float gain=std::sin(phase);phase=std::fmod(phase+delta,6.2831853f);previous=(feedback*previous+input)*gain;return previous;}
};
int main(){
    constexpr int frames=8192,edit=4096;
    unsigned cases=0,negative=0,controls=0;double leak=0;
    for(float rate:{44100.f,48000.f,88200.f,96000.f})for(float freq:{.001f,.0625f,.5f,1.f})for(float fb:{0.f,.25f,.75f,1.f})for(int scene=0;scene<3;++scene){
        std::vector<float> l(frames),r(frames),a(frames),b(frames),old(frames),x(frames),y(frames);
        Mono left,right;left.feedback=right.feedback=.95f*fb;
        auto pitch=[&](float fine){left.delta=right.delta=float(6.2831853f*100.0*(fine+160.0*freq)/rate);};pitch(0);
        bool different=false;
        for(int i=0;i<frames;++i){
            if(i==edit)pitch(.7f);
            l[i]=scene==1?0.f:.3f*std::sin(float(i)*.07f);
            r[i]=scene==0?0.f:.2f*std::cos(float(i)*.09f);
            const float g=std::sin(left.phase);
            a[i]=left.step(l[i]);b[i]=right.step(r[i]);old[i]=(left.feedback*a[i]+r[i])*g;
            different|=old[i]!=b[i];
            if(scene==0){check(b[i]==0.f);leak=std::max(leak,std::abs(double(old[i])));}
            if(scene==1)check(a[i]==0.f);
            if(fb==0)check(old[i]==b[i]);
        }
        negative+=different;controls+=fb==0;
        for(int block:{1,63,512,8192}){
            Kernel tested(Fx::RingMod);check(tested.prepare(rate)&&tested.set(0,freq)&&tested.set(2,fb));
            for(int at=0;at<frames;){
                if(at==edit)check(tested.set(1,.7f));
                const int n=std::min(block,(at<edit?edit:frames)-at);
                check(tested.process({l.data()+at,size_t(n)},{r.data()+at,size_t(n)},{x.data()+at,size_t(n)},{y.data()+at,size_t(n)}));at+=n;
            }
            check(x==a&&y==b);for(float v:y)check(std::isfinite(v));
            tested.reset();check(tested.s[0]==0&&tested.s[1]==0&&tested.s[2]==0);
            ++cases;
        }
    }
    check(cases==768&&negative==144&&controls==48);
    std::printf("RINGMOD_ISOLATION exact=%u historical_differences=%u zero_feedback_controls=%u max_left_to_right=%.9g FS\n",cases,negative,controls,leak);
}
