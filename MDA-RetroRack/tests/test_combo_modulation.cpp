#include "../src/RackCheckedBuffers.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>

int main(){
    for(float rate : {44100.f,48000.f,96000.f}){
        rack_checked_buffer_dsp::Combo effect(rate);
        effect.setParameter(0,2.f/6.f);
        effect.setParameter(1,.25f);
        effect.setParameter(4,1.f);
        std::array<float,512> left{},right{},a{},b{};
        const float* in[]={left.data(),right.data()};
        float* out[]={a.data(),b.data()};
        float peak=0.f;
        for(unsigned n=0;n<120;++n){
            for(unsigned i=0;i<left.size();++i){
                const float t=float(n*left.size()+i);
                left[i]=.14f*std::sin(t*.013f);
                right[i]=-.09f*std::cos(t*.034f);
            }
            if(n>=60){
                const auto state=[](const batch7_dsp::Combo& c){
                    const auto i=1.0-c.lpf;
                    return std::array<double,6>{c.ff1/(i*i*i),c.ff2/(i*i),c.ff3/i,
                                                c.ff6/(i*i*i),c.ff7/(i*i),c.ff8/i};
                };
                const auto old=state(effect);
                effect.setParameter(0,n%2?2.f/6.f:0.f);
                const auto after=state(effect);
                for(std::size_t k=0;k<old.size();++k){
                    if(std::abs(old[k]-after[k])>2e-6*(1.+std::abs(old[k]))){
                        std::fprintf(stderr,"Combo %.0f Hz stage %zu: normalized state %g -> %g\n",
                                     rate,k,old[k],after[k]);
                        return 1;
                    }
                }
            }
            effect.processReplacing(in,out,int(left.size()));
            for(unsigned i=0;i<a.size();++i){
                peak=std::max({peak,std::abs(a[i]),std::abs(b[i])});
                // Unit-gain cascades and a subtraction high-pass: the
                // source's coefficients for these two models bound both rails.
                if(!std::isfinite(a[i])||!std::isfinite(b[i])||peak>10.f){
                    std::fprintf(stderr,"Combo %.0f Hz switching peak %.9g at block %u\n",rate,peak,n);
                    return 1;
                }
            }
        }
        if(peak==0.f)return 1;
        std::printf("Combo %.0f Hz: 60 live speaker changes, peak %.9g\n",rate,peak);
    }
}
