#include "../src/RackVocoderDSP.hpp"
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>
using PCM=std::vector<float>;
static void check(bool b){if(!b)std::abort();}
constexpr int frames=8192,edge=4096;
template<class D> PCM render(float rate,float bands,float swap,int block){
    D d(rate);d.setParameter(0,swap);d.setParameter(1,.5f);d.setParameter(2,0.f);d.setParameter(3,0.f);d.setParameter(4,.3f);d.setParameter(7,bands);
    PCM mod(frames),carrier(frames),l(frames),r(frames);
    // Independent modulator first, then carrier. The modulator envelope
    // is intended to remain available even while the carrier is silent.
    for(int i=0;i<edge-2;++i)mod[i]=.25f*std::sin(float(i)*.07f);
    for(int i=edge;i<frames;++i)carrier[i]=.15f*std::sin(float(i-edge)*.11f);
    for(int at=0;at<frames;at+=block){const float* in[]{(swap>.5f?carrier:mod).data()+at,(swap>.5f?mod:carrier).data()+at};float* out[]{l.data()+at,r.data()+at};d.processReplacing(in,out,std::min(block,frames-at));}
    for(int i=0;i<frames;++i)check(std::isfinite(l[i])&&l[i]==r[i]);
    return l;
}
int main(){unsigned cases=0,oldFails=0,fails=0;double worst=0,ratio=1;
    for(float rate:{44100.f,48000.f,88200.f,96000.f})for(float bands:{.25f,.75f})for(float swap:{.25f,.75f})for(int block:{1,64,128,512}){
        auto ref=render<batch6_dsp::Vocoder>(rate,bands,swap,frames),old=render<batch6_dsp::Vocoder>(rate,bands,swap,block),fixed=render<rack_vocoder_dsp::Vocoder>(rate,bands,swap,block);
        double e=0,energy=0,oldEnergy=0,oldError=0;for(int i=edge;i<frames;++i){e=std::max(e,std::abs(double(ref[i])-fixed[i]));oldError=std::max(oldError,std::abs(double(ref[i])-old[i]));energy+=double(ref[i])*ref[i];oldEnergy+=double(old[i])*old[i];}
        check(energy>1.e-10);oldFails+=oldError!=0;fails+=e!=0;++cases;worst=std::max(worst,oldError);ratio=std::min(ratio,oldEnergy/energy);
    }
    std::printf("VOCODER_HISTORY cases=%u old_fail=%u fixed_fail=%u max_old_error=%.9g min_old_energy_ratio=%.9g\n",cases,oldFails,fails,worst,ratio);return fails||oldFails!=cases?1:0;
}
