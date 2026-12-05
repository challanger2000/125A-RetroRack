#include "../src/CallbackTiming.hpp"
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <source_location>
using namespace mda_rack::callback_timing;
static void check(bool b,std::source_location loc=std::source_location::current()){
    if(!b){std::fprintf(stderr,"%u: failed\n",loc.line());std::abort();}
}
int main(){
    std::array<double,500> durations{};
    for(unsigned i=0;i<500;++i)durations[i]=500-i;
    Summary s;check(summarize(durations,495,s));
    check(s.p50==250&&s.p95==475&&s.p99==495&&s.maximum==500&&s.overruns==5);
    check(summarize(durations,500,s)&&s.overruns==0);
    std::array<double,3> shortSet{4,1,3};check(summarize(shortSet,3,s)&&s.p50==3&&s.p95==4&&s.p99==4&&s.overruns==1);
    const auto old=s;
    for(double bad:{-1.,std::numeric_limits<double>::quiet_NaN(),std::numeric_limits<double>::infinity()}){
        std::array<double,2> badSet{1,bad};check(!summarize(badSet,1,s)&&s.maximum==old.maximum&&s.overruns==old.overruns);
    }
    check(!summarize({},1,s)&&!summarize(shortSet,0,s)&&!summarize(shortSet,-1,s));
    std::array<double,1> single{2};check(summarize(single,1,s)&&s.p50==2&&s.p95==2&&s.p99==2&&s.maximum==2&&s.overruns==1);
    std::puts("Callback timing: nearest-rank percentiles, exact deadline and invalid-data rollback PASS");
}
