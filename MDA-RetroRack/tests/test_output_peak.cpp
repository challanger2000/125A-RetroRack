#include "../src/OutputPeak.hpp"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <source_location>
using mda_rack::OutputPeak;
static void check(bool v,std::source_location at=std::source_location::current()){
    if(!v){std::fprintf(stderr,"output peak line %u failed\n",at.line());std::abort();}
}
int main(){
    OutputPeak meter;
    const std::array<float,3> quiet{0.f,-.25f,.125f},right{.1f,.2f,-.5f};
    meter.observe(quiet,right);check(meter.samplePeak()==.5f&&meter.warnings()==0);
    const std::array<float,3> exact{0.f,1.f,-1.f};
    meter.observe(exact,right);check(meter.samplePeak()==1.f&&meter.warnings()==0);
    const std::array<float,3> hot{0.f,-836.7155f,.5f},hotCopy=hot;
    meter.observe(quiet,hot);check(meter.samplePeak()==836.7155f&&(meter.warnings()&OutputPeak::overload)&&hot==hotCopy);
    meter.observe(quiet,right);check(meter.samplePeak()==.5f&&(meter.warnings()&OutputPeak::overload));
    meter.observe({},{});check(meter.samplePeak()==.5f&&(meter.warnings()&OutputPeak::overload));
    meter.acknowledge();check(meter.warnings()==0&&meter.samplePeak()==.5f);
    const std::array<float,3> bad{std::numeric_limits<float>::quiet_NaN(),std::numeric_limits<float>::infinity(),-2.f};
    meter.observe(bad,right);check(meter.samplePeak()==2.f&&meter.warnings()==(OutputPeak::overload|OutputPeak::invalid));
    meter.acknowledge();meter.observe(quiet,hot);check(meter.warnings()==OutputPeak::overload);
    std::puts("Output peak telemetry: stereo, full scale, overload, invalid, latch, acknowledge and unchanged PCM PASS");
}
