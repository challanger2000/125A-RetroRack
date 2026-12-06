#include "../src/RezFilterDSP.hpp"
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <vector>
using P=std::array<float,10>;
using R=long double;
static void check(bool b){if(!b)std::abort();}
// Independent trace/determinant form of the documented Schur transfer,
// with original envelope and LFO control equations. This is not a claim
// of equivalence to the original time-varying direct-form state.
struct Reference {
    R e=0,ph=0,lfo=0,x=0,y=0;
    bool triggered=false;
    uint32_t rng=1;
    unsigned randomEvents=0,holds=0;
    R step(R input,const P& p,R rate){
        const R attack=std::pow(10.L,-.01L-4.L*p[4]);
        const R release=1.L-std::pow(10.L,-2.L-4.L*p[5]);
        const R threshold=p[8]<.1?0.L:3.L*p[8]*p[8];
        const R magnitude=std::abs(input);
        if(magnitude>e)e=threshold==0?e+attack*(magnitude-e):magnitude;else e*=release;
        const bool random=p[6]<.5;
        if(threshold>0){if(e>threshold&&!triggered&&random)ph=2;triggered=e>threshold;}
        const R delta=R(p[6])-.5L,depth=2*delta*delta;
        if(random){if(ph>1){rng=rng*214013u+2531011u;lfo=.001L*depth*(int((rng>>16)&32767u)%2000-1000);ph=0;++randomEvents;}}
        else lfo=depth*std::sin(ph);
        ph+=6.2832L*std::pow(10.L,3.L*p[7]-1.5L)/rate*(random?.15915L:1.L);
        constexpr R tau=6.283185307179586L;
        if(!random&&ph>=tau)ph-=tau;
        const R sensitivity=2.L*(R(p[3])-.5L)*std::abs(R(p[3])-.5L);
        const R q=.99L*std::pow(R(p[1]),.3L),g=.5L*std::pow(10.L,2.L*p[2]-1.L);
        const R i=std::clamp(1.5L*p[0]*p[0]-.15L+sensitivity*e+lfo,0.L,std::min({1.L,.99L+.3L*p[1],1.3L*p[9]}));
        if(i==0){++holds;return x;}
        const R feedback=q*(2+i+1.1L*i*i);
        const R determinant=(1-i)*(1+i*(feedback-1));
        const R trace=1+determinant-i*i;
        const R k=-trace/(1+determinant);
        const R sine=std::sqrt((1-k)*(1+k));
        const R h0=i*i*g;
        const R nextX=-k*x-sine*y+h0*input;
        const R nextY=determinant*(sine*x-k*y)+h0*k*determinant/sine*input;
        x=nextX;y=nextY;return x;
    }
};
static P parameters(unsigned scene){
    P p{.58f,.8f,.5f,.85f,.2f,.45f,.85f,.8f,0.f,.85f};
    if(scene&1)p[6]=.15f;
    if(scene&2)p[8]=.2f;
    if(scene&4)p[3]=.1f;
    if(scene&8){p[0]=.33f;p[1]=.99f;p[6]=scene&1?.02f:.98f;}
    return p;
}
int main(){
    constexpr int frames=32768;
    unsigned cases=0,events=0,holds=0;uint64_t total=0;
    double maxErr=0,maxPeak=0;
    for(float rate:{44100.f,48000.f,88200.f,96000.f})for(unsigned scene=0;scene<16;++scene){
        auto p=parameters(scene);mda_rack::RezFilterDSP dsp(rate),partitioned(rate);
        for(int k=0;k<10;++k){dsp.setParameter(k,p[k]);partitioned.setParameter(k,p[k]);}
        Reference ref;
        std::vector<float> l(frames),r(frames),a(frames),b(frames),x(frames),y(frames);
        for(int i=0;i<frames;++i){
            // Dyadic input levels include repeated above/below-threshold segments.
            l[i]=i%4096<2048?float((i%97)-48)/128.f:0.f;
            r[i]=i%4096<2048?float((i%31)-15)/128.f:0.f;
        }
        const float* in[]{l.data(),r.data()};float* out[]{a.data(),b.data()};
        dsp.processReplacing(in,out,frames);check(dsp.finite());
        for(int first=0,block=0;first<frames;++block){const int n=std::min(std::array{1,63,512,8192}[block%4],frames-first);const float* u[]{l.data()+first,r.data()+first};float* v[]{x.data()+first,y.data()+first};partitioned.processReplacing(u,v,n);first+=n;}
        check(partitioned.finite());double err=0,peak=0;
        for(int i=0;i<frames;++i){const R expected=ref.step(R(l[i])+r[i],p,rate);const double delta=std::abs(double(a[i])-double(expected));err=std::max(err,delta);peak=std::max(peak,std::abs(double(a[i])));check(std::isfinite(a[i])&&a[i]==b[i]&&a[i]==x[i]&&b[i]==y[i]);check(delta<=2.e-6+2.e-6*std::abs(double(expected)));++total;}
        if(ref.holds==frames)check(peak==0);else check(peak>.0001);if(scene&1)check(ref.randomEvents>0);
        events+=ref.randomEvents;holds+=ref.holds;maxErr=std::max(maxErr,err);maxPeak=std::max(maxPeak,peak);++cases;
    }
    std::printf("REZ_MODULATION cases=%u stereo_frames=%llu random_updates=%u holds=%u max_error=%.12g max_peak=%.9g PASS\n",cases,(unsigned long long)total,events,holds,maxErr,maxPeak);
}
