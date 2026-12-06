#include "../src/RackAmbienceDSP.hpp"
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>
using rack_ambience_dsp::Ambience;
constexpr int frames=8192;
struct Result {std::vector<float> l,r;};
template<class D> static Result render(float rate,float damp,int block){
    D d(rate);d.setParameter(1,damp);d.setParameter(2,1.f);
    std::array<float,frames> l{},r{};l[0]=.5f;r[0]=.25f;
    Result pcm{std::vector<float>(frames),std::vector<float>(frames)};
    for(int i=0;i<frames;i+=block){const float* in[]{l.data()+i,r.data()+i};float* out[]{pcm.l.data()+i,pcm.r.data()+i};d.processReplacing(in,out,std::min(block,frames-i));if constexpr(requires{d.finite();}){if(!d.finite())std::abort();}}
    return pcm;
}
int main(){unsigned failures=0,cases=0;for(float rate:{44100.f,48000.f,88200.f,96000.f})for(float damp:{.7f,1.f}){
    const auto ref=render<batch5_dsp::Ambience>(rate,damp,8192);
    float peak=0;for(int i=1;i<frames;++i)peak=std::max({peak,std::abs(ref.l[i]),std::abs(ref.r[i])});if(peak<.01f)std::abort();
    for(int block:{1,64,128,512,8192}){
        const auto pcm=render<Ambience>(rate,damp,block);double maxdiff=0, energy=0,refEnergy=0;
        for(int i=0;i<frames;++i){maxdiff=std::max({maxdiff,std::abs(double(ref.l[i])-pcm.l[i]),std::abs(double(ref.r[i])-pcm.r[i])});energy+=double(pcm.l[i])*pcm.l[i]+double(pcm.r[i])*pcm.r[i];refEnergy+=double(ref.l[i])*ref.l[i]+double(ref.r[i])*ref.r[i];}
        const bool ok=maxdiff==0.;
        std::printf("rate=%.0f damp=%.1f block=%d max_diff=%.9g energy_ratio=%.9g %s\n",rate,damp,block,maxdiff,energy/refEnergy,ok?"PASS":"FAIL");++cases;failures+=!ok;
    }
}
std::printf("AMBIENCE_TAIL cases=%u failures=%u\n",cases,failures);return failures?1:0;}
