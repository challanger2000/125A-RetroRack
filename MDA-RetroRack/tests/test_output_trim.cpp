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
    for(const auto text:{"0", "0 dB", "+0", " -0.0 DB "}){
        const auto v=parseDecibels(text);if(!v||*v!=1.f)return 4;
    }
    for(const auto text:{"-80", "-80 dB", "mute", " MUTE "}){
        const auto v=parseDecibels(text);if(!v||*v!=0.f)return 5;
    }
    for(const auto text:{"-6.5", " -6,5 dB ", "-6.5DB"}){
        const auto v=parseDecibels(text);if(!v||std::abs(*v-.91875f)>1e-7f)return 6;
    }
    unsigned invalid=0;
    for(const auto text:{"", " ", "foo", "dB", "-", "+", "--6", "+-6", "-6 foo", "-6.5.0", "-6,5.0", "-6e0", "NaN", "-Inf", "inf", "-81", "1", "50%", "mute dB", "0garbage"}){
        if(parseDecibels(text))return 7;
        ++invalid;
    }
    for(int tenth=-800;tenth<=0;++tenth){
        char text[32];std::snprintf(text,sizeof(text),"%.1f dB",double(tenth)/10.);
        const auto v=parseDecibels(text);
        if(!v||std::abs(decibels(*v)-float(tenth)*.1f)>1e-5f)return 8;
    }
    std::printf("Output trim: 1000 gain, 801 dB text round trips, 11 valid syntax and %u invalid checks PASS\n",invalid);
}
