#include "../src/RezFilterDSP.hpp"
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <cstdint>
static void check(bool b){if(!b)std::abort();}
int main(){
    constexpr int n=1024;
    std::array<float,n> l{},r{},a{},b{};
    std::uint32_t rng=0x5c402c1du;
    auto noise=[&]{rng=rng*1664525u+1013904223u;return (double(rng>>8)/16777216.-.5)*.02;};
    for(int i=0;i<n;++i){l[i]=float(noise());r[i]=float(noise());}
    const float* in[]{l.data(),r.data()};float* out[]{a.data(),b.data()};
    unsigned cases=0,held=0;std::uint64_t frames=0;double maxError=0.;
    for(float rate:{44100.f,48000.f,88200.f,96000.f})
    for(int c=0;c<=10;++c)for(int q=0;q<=10;++q)
    for(float gain:{0.f,.5f,1.f})for(float maximum:{0.f,.75f,1.f}){
        const float cutoff=float(c)/10.f,resonance=float(q)/10.f;
        mda_rack::RezFilterDSP dsp(rate);
        dsp.setParameter(0,cutoff);dsp.setParameter(1,resonance);dsp.setParameter(2,gain);
        dsp.setParameter(3,.5f);dsp.setParameter(6,.5f);dsp.setParameter(9,maximum);
        dsp.processReplacing(in,out,n);check(dsp.finite());
        // Independent double original two-integrator recurrence, with the
        // documented product ceiling of one and ENV/LFO depth zero.
        const double f=std::clamp(1.5*double(cutoff)*cutoff-.15,0.,std::min({1.,.99+.3*resonance,1.3*maximum}));
        const double damp=.99*std::pow(double(resonance),.3),g=.5*std::pow(10.,2.*gain-1.);
        double z0=0.,z1=0.;
        for(int i=0;i<n;++i){
            const double x=double(l[i])+r[i];
            const double feedback=damp+damp*(1.+f*(1.+1.1*f));
            z0+=f*(g*x-z0+feedback*(z0-z1));z1+=f*(z0-z1);
            const double err=std::abs(double(a[i])-z1);maxError=std::max(maxError,err);
            check(std::isfinite(a[i])&&a[i]==b[i]&&err<=2.e-7+2.e-7*std::abs(z1));++frames;
        }
        // Exact cutoff-zero state hold from a driven nonzero history.
        dsp.setParameter(0,0.f);dsp.processReplacing(in,out,n);check(dsp.finite());
        for(int i=0;i<n;++i){check(a[i]==b[i]&&std::abs(double(a[i])-z1)<=2.e-7+2.e-7*std::abs(z1));++frames;}
        if(z1!=0.)++held;
        ++cases;
    }
    std::printf("REZ_STATIONARY cases=%u nonzero_hold=%u stereo_frames=%llu max_abs_error=%.12g PASS\n",cases,held,(unsigned long long)frames,maxError);
}
