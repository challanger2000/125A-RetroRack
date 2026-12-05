// Audit-only strengthened copy of test_all_kernels.cpp; product unchanged.
#include "../src/Catalog.hpp"
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <limits>
#include <string_view>

using namespace mda_rack;

int main(int argc,char** argv){
    const bool only882=argc==2&&std::string_view(argv[1])=="88200";
    unsigned completedTotal=0;
    constexpr int blocks[]={1,31,64,127,512,1024};
    std::uint32_t state=0x4d444152;
    auto random=[&] {
        state=state*1664525u+1013904223u;
        return static_cast<float>(state>>8)*(1.f/16777216.f);
    };
    int failures=0;
    for(float sr : {44100.f,48000.f,88200.f,96000.f})for(const auto& effect:effects){
        if((sr==88200.f)!=only882)continue;
        unsigned failuresForEffect=0, completed=0;
        float peak=0;
        for(unsigned mode=0;mode<7;++mode){
            auto kernel=std::make_unique<RackKernel>(effect.type);
            if(!kernel->prepare(sr)){++failures;continue;}
            std::array<float,1024> left{},right{},a{},b{};
            for(unsigned iteration=0;iteration<42;++iteration){
                const auto count=static_cast<std::size_t>(blocks[iteration%6]);
                if(iteration==0||mode>=4){
                    for(unsigned k=0;k<kernel->count();++k){
                        if(mode==0)continue;
                        float value=0.f;
                        if(mode==2)value=1.f;
                        if(mode==3)value=k%2?1.f:0.f;
                        if(mode==4)value=iteration%2?1.f:0.f;
                        if(mode==5)value=random();
                        if(mode==6)value=.15f+.7f*random();
                        if(!kernel->set(k,value))return 2;
                    }
                }
                for(std::size_t i=0;i<count;++i){
                    left[i]=random()-.5f;right[i]=.7f*(random()-.5f);
                    if(iteration%7==0)left[i]=right[i]=0.f;
                }
                const auto aa=std::span(a).first(count),bb=std::span(b).first(count);
                a.fill(std::numeric_limits<float>::quiet_NaN());
                b.fill(std::numeric_limits<float>::quiet_NaN());
                bool ok=kernel->process(std::span(left).first(count),std::span(right).first(count),aa,bb)&&kernel->finite();
                for(std::size_t i=0;i<count;++i){
                    ok&=std::isfinite(a[i])&&std::isfinite(b[i]);
                    peak=std::max({peak,std::abs(a[i]),std::abs(b[i])});
                }
                for(std::size_t i=count;i<a.size();++i)ok&=std::isnan(a[i])&&std::isnan(b[i]);
                if(!ok){
                    std::printf("FAULT %.0f %.*s mode %u at block %u\n",sr,int(effect.name.size()),effect.name.data(),mode,iteration);
                    ++failuresForEffect;++failures;break;
                }
                if(iteration==41){++completed;++completedTotal;}
            }
        }
        std::printf("DONE %.0f %.*s %u/7 ok, %u fault, peak %.9g\n",sr,int(effect.name.size()),effect.name.data(),completed,failuresForEffect,peak);
    }
    std::printf("TOTAL failures=%d completed=%u expected=%u\n",failures,completedTotal,only882?245u:735u);
    return failures||completedTotal!=(only882?245u:735u)?1:0;
}
