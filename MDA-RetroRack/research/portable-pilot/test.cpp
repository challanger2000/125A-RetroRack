#include "Pilot.hpp"
#include <iostream>
#include <vector>
#include <cstdlib>
#include <limits>
using namespace mda_pilot;
void check(bool b,const char* why){if(!b){std::cerr<<why<<'\n';std::exit(1);}}
int main(){
    constexpr std::size_t n=2048;std::vector<float> l(n),r(n),x(n),y(n),a(n),b(n);
    for(std::size_t i=0;i<n;++i){l[i]=.25f*std::sin(float(i)*.07f);r[i]=.19f*std::cos(float(i)*.035f);}
    int cases=0;
    for(auto fx:{Fx::Overdrive,Fx::RingMod,Fx::Envelope,Fx::Transient})for(float sr:{44100.f,48000.f,96000.f}){
        Kernel k(fx);check(k.prepare(sr),"prepare");auto def=k.p;
        check(!k.set(99,.5f)&&!k.set(0,std::numeric_limits<float>::quiet_NaN())&&!k.set(0,1.1f)&&k.p==def,"reject invalid without state change");
        check(k.process(l,r,x,y),"default render");check(std::all_of(x.begin(),x.end(),[](float t){return std::isfinite(t);}),"finite defaults");
        if(fx==Fx::Overdrive||fx==Fx::Transient)for(std::size_t i=0;i<n;++i)check(std::abs(x[i]-l[i])<1e-6f&&std::abs(y[i]-r[i])<1e-6f,"neutral default");
        // Independent expected signal for ring mod: phase recurrence at original defaults, no feedback.
        if(fx==Fx::RingMod){float phase=0,step=float(6.2831853f*1000.0/sr);for(std::size_t i=0;i<n;++i){float g=std::sin(phase);check(x[i]==l[i]*g&&y[i]==r[i]*g,"ring oracle");phase=std::fmod(phase+step,6.2831853f);}}
        for(std::size_t param=0;param<k.count();++param)for(float val:{0.f,.2f,.8f,1.f}){
            k.defaults();check(k.set(param,val),"legal parameter");k.reset();check(k.process(l,r,x,y),"render");
            Kernel other(fx);check(other.prepare(sr),"prepare other");check(other.set(param,val),"set other");other.reset();check(other.process(l,r,a,b),"other render");
            check(x==a&&y==b,"fresh instance repeatability");for(std::size_t i=0;i<n;++i)check(std::isfinite(x[i])&&std::isfinite(y[i]),"finite endpoints");
            k.reset();a=l;b=r;check(k.process(a,b,a,b),"in-place");check(x==a&&y==b,"in-place equality");
            ++cases;
        }
        // Discriminating controls: driven overdrive, frequency, envelope mode, transient attack.
        k.defaults();k.reset();check(k.process(l,r,x,y),"before");check(k.set(0,1.f),"mutate");k.reset();check(k.process(l,r,a,b),"after");check(x!=a||y!=b,"control must affect audio");
    }
    std::cout<<"portable research smoke: "<<cases<<" parameter/rate cases, 12 default/independence cases\n";
}
