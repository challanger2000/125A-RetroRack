#include "RezFilterCandidateFast.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <vector>
using namespace rez_candidate;
void check(bool b){if(!b)std::abort();}
constexpr Policy policy{8,1,16,1};
void config(Filter& f,int scene){
    check(f.set(0,.35+.1*(scene%4)));check(f.set(1,.7));check(f.set(2,.25));
    check(f.set(3,scene%2?.2:.8));check(f.set(6,scene%3==0?.1:.9));
    check(f.set(7,.85));check(f.set(8,scene%2?.2:0));
}
int main(){
    double worst=0,peak=0;int cases=0;
    for(double sr:{44100.,48000.,96000.})for(double i:{.01,.1,.3,.5,.8,1.})for(double q:{0.,.3,.6,.9,.99}){
        rez_response::Peak p;if(!rez_response::peak(i,q,p)||p.ratio>policy.ratio)continue;
        Filter f(sr,policy);check(f.set(0,std::sqrt((i+.15)/1.5)));check(f.set(1,std::pow(q/.99,1/.3)));
        check(f.set(2,.5)&&f.set(3,.5)&&f.set(6,.5)&&f.set(9,1));
        // Original fmax also depends on requested normalized resonance.
        const double actual=std::min(i,.99+.3*std::pow(q/.99,1/.3)),t=q*(2+actual+1.1*actual*actual);
        double b0=0,b1=0;
        for(int n=0;n<8192;++n){double a=n==0?.001:0;b0+=actual*(.5*a-b0+t*(b0-b1));b1+=actual*(b0-b1);double y=f.step(a,0);check(f.status()==Fault::none);worst=std::max(worst,std::abs(y-b1));}
        ++cases;
    }
    check(worst<1e-10);std::cout<<"Stationary full-control cases="<<cases<<" max_abs_error="<<worst<<'\n';
    int partitions=0;unsigned active=0;
    constexpr size_t n=16384;
    std::vector<float> l(n),r(n),ref(n),rr(n),a(n),b(n);
    for(size_t k=0;k<n;++k){l[k]=.08f*std::sin(k*.071);r[k]=.05f*std::cos(k*.043);if(k%4096<32)l[k]=.4f;}
    for(double sr:{44100.,48000.,96000.})for(int scene=0;scene<12;++scene){
        Filter whole(sr,policy);config(whole,scene);check(whole.render(l,r,ref,rr));check(whole.status()==Fault::none);
        for(float v:ref){check(std::isfinite(v)&&std::abs(v)<=policy.output);if(v!=0)++active;peak=std::max(peak,double(std::abs(v)));}
        for(size_t block:{1,63,512,8192}){Filter f(sr,policy);config(f,scene);for(size_t off=0;off<n;off+=block){size_t len=std::min(block,n-off);check(f.render(std::span(l).subspan(off,len),std::span(r).subspan(off,len),std::span(a).subspan(off,len),std::span(b).subspan(off,len)));}
            check(f.status()==Fault::none);for(size_t k=0;k<n;++k)check(std::bit_cast<uint32_t>(ref[k])==std::bit_cast<uint32_t>(a[k])&&a[k]==b[k]);++partitions;}
    }
    check(active>0);std::cout<<"LFO/ENV/trigger partition comparisons="<<partitions<<" active_samples="<<active<<" peak="<<peak<<'\n';
    // A real absolute-sample control timeline, independently partitioned.
    int automated=0;
    for(double sr:{44100.,48000.,96000.})for(int scene=0;scene<6;++scene){
        auto run=[&](size_t block,std::vector<float>& x,std::vector<float>& y){Filter f(sr,policy);config(f,scene);
            for(size_t off=0;off<n;){if(off%257==0){check(f.set(0,.35+.1*std::sin(off*.001))&&f.set(1,.5+.1*std::cos(off*.002)));}
                size_t len=std::min({block,n-off,257-off%257});check(f.render(std::span(l).subspan(off,len),std::span(r).subspan(off,len),std::span(x).subspan(off,len),std::span(y).subspan(off,len)));off+=len;}
            check(f.status()==Fault::none);};
        run(n,ref,rr);for(size_t block:{1,63,512,8192}){run(block,a,b);check(a==ref&&b==rr);++automated;}
    }
    std::cout<<"Timed parameter timeline partition comparisons="<<automated<<'\n';
    Filter dangerous(48000,policy);check(dangerous.set(0,.99)&&dangerous.set(1,1)&&dangerous.set(9,1)&&dangerous.set(3,.5)&&dangerous.set(6,.5));
    double max=0;for(int k=0;k<20000;++k){double y=dangerous.step(k%2?.001:-.001,0);check(dangerous.status()==Fault::none);max=std::max(max,std::abs(y));}check(dangerous.restricted()&&max>0&&max<.01);std::cout<<"Original unstable domain: projected peak="<<max<<'\n';
    Filter fault(48000,{8,1,16,.000001});check(fault.set(0,.8)&&fault.set(3,.5)&&fault.set(6,.5));check(fault.step(.5,0)==0&&fault.status()==Fault::output);check(fault.step(.1,0)==0);fault.reset();check(fault.status()==Fault::none);
    check(!fault.set(10,0)&&!fault.set(0,-1)&&!fault.set(0,std::numeric_limits<double>::quiet_NaN()));check(fault.step(std::numeric_limits<double>::quiet_NaN(),0)==0&&fault.status()==Fault::input);
    Filter bad(0,policy);check(bad.status()==Fault::policy&&bad.step(0,0)==0);
    // Rapid simultaneous parameter changes and drive; containment, not transparent sound proof.
    unsigned rng=123,latched=0;auto next=[&](){rng=rng*1664525u+1013904223u;return double(rng>>8)/16777215.;};
    for(int s=0;s<100;++s){Filter f(48000,policy);for(int k=0;k<4096;++k){if(k%7==0){check(f.set(0,next())&&f.set(1,next())&&f.set(2,next()));}double y=f.step(next()*2-1,next()*2-1);check(std::isfinite(y)&&std::abs(y)<=policy.output);}
        if(f.status()!=Fault::none)++latched;}
    check(latched>0);std::cout<<"Driven automation scenes=100 latched="<<latched<<"; fault/reset/invalid control checks PASS\n";
}
