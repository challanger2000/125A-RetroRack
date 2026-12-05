#include "../src/OutputTrim.hpp"
#include <cstdio>
#include <cstdlib>
#include <cmath>
int main(){
    using namespace mda_rack::output_trim;
    if(gain(0)!=0||gain(1)!=1)return 1;
    for(int i=1;i<=1000;++i){
        float v=i*.001f;
        double expected=std::pow(10.,(80.*(double(v)-1.))/20.);
        if(std::abs(double(gain(v))/expected-1.)>2e-6)return 2;
    }
    if(std::abs(gain(.5f)-.01f)>1e-8f)return 3;
    std::puts("Output trim: exact mute/unity and 1000 independent dB gain checks PASS");
}
