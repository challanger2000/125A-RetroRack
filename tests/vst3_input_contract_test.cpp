#include "Vst3InputContract.hpp"
#include <cstdio>
#include <cstdlib>
#include <thread>
using namespace retrorack;
static void check(bool b,const char* why){if(!b){std::fprintf(stderr,"%s\n",why);std::exit(1);}}
int main(){
    using C=Vst3InputContract;
    check(!C::validMaximum(-1)&&!C::validMaximum(0)&&C::validMaximum(1)&&C::validMaximum(65536)&&!C::validMaximum(65537),"declared block maximum");
    check(C::validFrames(0,512)&&C::validFrames(512,512)&&!C::validFrames(513,512)&&!C::validFrames(-1,512),"actual block bounds and zero flush");
    int reads=0;auto read=[&](int i)noexcept{++reads;return i==reads-1;};
    check(!C::queues(4096,read)&&reads==0,"oversized descriptor list rejected before host calls");
    check(!C::queues(-1,read)&&reads==0,"negative count rejected before host calls");
    check(C::queues(146,read)&&reads==146,"all distinct slots permitted");
    reads=0;check(!C::queues(146,[&](int i)noexcept{++reads;return i<3;})&&reads==4,"malformed descriptor stops iteration");
    Vst3CallGate gate;
    {Vst3CallGate::Lease audio(gate);check(static_cast<bool>(audio),"first owner acquired");
        std::thread competing([&]{Vst3CallGate::Lease control(gate);check(!control,"lifecycle must not mutate while audio owns component");});competing.join();
        Vst3CallGate::Lease reentrant(gate);check(!reentrant,"reentrant process rejected before mutation");}
    {Vst3CallGate::Lease control(gate);check(static_cast<bool>(control),"lifecycle after audio exits");
        std::thread competing([&]{Vst3CallGate::Lease audio(gate);check(!audio,"audio must not wait on lifecycle");});competing.join();}
    Vst3CallGate::Lease next(gate);check(static_cast<bool>(next),"next callback can proceed");
    std::puts("VST3 input contract: block/descriptor limits and nonwaiting component ownership PASS");
}
