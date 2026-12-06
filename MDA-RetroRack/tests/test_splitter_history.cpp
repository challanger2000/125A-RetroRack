#include "../src/RackSplitterDSP.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>
using PCM=std::vector<float>;
static void check(bool b){if(!b)std::abort();}
constexpr int frames=8192;
template<class D> PCM render(float rate,float frequency,int block,int impulse){
    D d(rate);d.setParameter(1,frequency);
    PCM l(frames),r(frames),a(frames),b(frames);
    r[impulse]=.5f;
    for(int at=0;at<frames;at+=block){const float* in[]{l.data()+at,r.data()+at};float* out[]{a.data()+at,b.data()+at};d.processReplacing(in,out,std::min(block,frames-at));}
    for(int i=0;i<frames;++i)check(a[i]==0.f&&std::isfinite(b[i]));
    return b;
}
int main(){unsigned cases=0,oldFails=0,fails=0;double worst=0,ratio=1;
    for(float rate:{44100.f,48000.f,88200.f,96000.f})for(float frequency:{.25f,.75f})for(int block:{1,64,128,512}){
        auto ref=render<batch3_dsp::Splitter>(rate,frequency,frames,block-1),old=render<batch3_dsp::Splitter>(rate,frequency,block,block-1),fixed=render<rack_splitter_dsp::Splitter>(rate,frequency,block,block-1);
        double e=0,energy=0,oldEnergy=0,oldError=0;for(int i=block;i<frames;++i){e=std::max(e,std::abs(double(ref[i])-fixed[i]));oldError=std::max(oldError,std::abs(double(ref[i])-old[i]));energy+=double(ref[i])*ref[i];oldEnergy+=double(old[i])*old[i];}
        check(energy>0);oldFails+=oldError!=0;fails+=e!=0;++cases;worst=std::max(worst,oldError);ratio=std::min(ratio,oldEnergy/energy);
    }
    std::printf("SPLITTER_HISTORY cases=%u old_fail=%u fixed_fail=%u max_old_error=%.9g min_old_energy_ratio=%.9g\n",cases,oldFails,fails,worst,ratio);return fails||oldFails!=cases?1:0;
}
