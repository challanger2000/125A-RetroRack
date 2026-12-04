#include "../research/portable-pilot/RackDegradeDSP.hpp"
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstdio>

namespace {
void check(bool valid,const char* message) {
    if(!valid){std::fprintf(stderr,"%s\n",message);std::abort();}
}
}
int main(){
    for(float rate : {44100.f,48000.f,96000.f}){
        rack_degrade_dsp::Degrade effect(rate);
        effect.setParameter(0,1.f);
        effect.setParameter(2,.5f);
        effect.setParameter(3,0.f);
        effect.setParameter(4,.5f);
        effect.setParameter(5,1.f);
        std::array<float,1024> left{},right{},a{},b{};
        left.fill(.625f);
        right.fill(-.25f);
        const float* in[]={left.data(),right.data()};
        float* out[]={a.data(),b.data()};
        for(int i=0;i<80;++i)effect.processReplacing(in,out,1024);
        // Defined stationary transfer, maximum output setting, and independent channels.
        check(std::abs(a.back()+3.125f)<.05f&&std::abs(b.back()-1.25f)<.025f,"stationary unit-gain recurrence");
        float peak=0.f;
        for(int i=0;i<40;++i){
            effect.setParameter(3,i%2?0.f:1.f);
            effect.processReplacing(in,out,127);
            for(int k=0;k<127;++k){
                peak=std::max({peak,std::abs(a[k]),std::abs(b[k])});
                check(std::abs(a[k]+3.125f)<.06f&&std::abs(b[k]-1.25f)<.03f,"post filter automation changes DC gain");
            }
        }
        std::printf("Degrade %.0f Hz: alternating cutoff kept DC levels, peak %.9g\n",rate,peak);
    }
}
