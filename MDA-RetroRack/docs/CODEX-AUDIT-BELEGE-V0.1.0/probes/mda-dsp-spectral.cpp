#include "RackKernel.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <numbers>
#include <vector>

using mda_rack::Fx;
using mda_rack::RackKernel;
constexpr auto tau=2*std::numbers::pi_v<double>;

static double amplitude(const std::vector<float>& values,unsigned rate,unsigned hz)
{
    double re=0.,im=0.;
    for (unsigned i=0;i<values.size();++i) {
        const double phase=tau*hz*i/rate;
        re += values[i]*std::cos(phase);
        im += values[i]*std::sin(phase);
    }
    return 2*std::hypot(re,im)/values.size();
}
static std::vector<float> signal(unsigned rate,unsigned hz,double amp)
{
    std::vector<float> pcm(rate);
    for(unsigned i=0;i<rate;++i) pcm[i]=float(amp*std::sin(tau*hz*i/rate));
    return pcm;
}
static std::vector<float> render(RackKernel& effect,const std::vector<float>& left)
{
    std::vector<float> result(left.size(),NAN), right(left.size(),0), other(left.size(),NAN);
    for (unsigned first=0;first<left.size();first+=127) {
        const auto count=std::min<std::size_t>(127,left.size()-first);
        const auto slice=[&](auto& channel){return std::span(channel).subspan(first,count);};
        if (!(effect.process(slice(left),slice(right),slice(result),slice(other))&&effect.finite())) std::abort();
    }
    for (unsigned i=0;i<result.size();++i)
        if (!std::isfinite(result[i])||other[i]!=0.f) std::abort();
    return result;
}
int main()
{
    for (unsigned rate : {44100u,48000u,88200u,96000u}) {
        const unsigned source=rate*35/100, oscillator=16000;
        const unsigned low=unsigned(std::abs(int(source)-int(oscillator)));
        const unsigned fold=rate-source-oscillator;
        const double amp=.5;
        auto input=signal(rate,source,amp);
        auto rd=std::make_unique<RackKernel>(Fx::RingMod);
        if (!rd->prepare(float(rate))||!rd->set(0,1.f)||!rd->set(1,0.f)||!rd->set(2,0.f)) return 1;
        const auto output=render(*rd,input);
        const double lowA=amplitude(output,rate,low), foldA=amplitude(output,rate,fold);
        const double lowDry=amplitude(input,rate,low), foldDry=amplitude(input,rate,fold);
        if (std::abs(lowA-amp/2.)>1.e-3||std::abs(foldA-amp/2.)>1.e-3||
            lowDry>1.e-5||foldDry>1.e-5) return 2;
        std::printf("RINGMOD sr=%u source=%u carrier=%u low=%u A=%.9g alias=%u A=%.9g dry=%.9g/%.9g\n",rate,source,oscillator,low,lowA,fold,foldA,lowDry,foldDry);
        for (double level:{.125,.5}) {
            const unsigned center=rate/5-121, thirdAlias=rate-3*center;
            const auto dry=signal(rate,center,level);
            auto od=std::make_unique<RackKernel>(Fx::Overdrive);
            if (!od->prepare(float(rate))||!od->set(0,1.f)) return 3;
            const auto wet=render(*od,dry);
            double absError=0.;
            for(unsigned i=0;i<wet.size();++i) {
                const double expected=std::copysign(std::sqrt(std::abs(double(dry[i]))),dry[i]);
                absError=std::max(absError,std::abs(wet[i]-expected));
            }
            const double fundamental=amplitude(wet,rate,center), alias=amplitude(wet,rate,thirdAlias);
            const double dryAlias=amplitude(dry,rate,thirdAlias);
            if (absError>1.e-6 || alias/fundamental<.13 || dryAlias>1.e-5) return 4;
            std::printf("OVERDRIVE sr=%u level=%.3g fundamental=%u A=%.9g alias=%u A=%.9g dry_alias=%.9g residual=%.9g\n",rate,level,center,fundamental,thirdAlias,alias,dryAlias,absError);
        }
    }
    return 0;
}
