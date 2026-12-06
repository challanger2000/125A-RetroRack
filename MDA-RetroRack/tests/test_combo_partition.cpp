#include "../src/RackCheckedBuffers.hpp"
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>
using C=rack_checked_buffer_dsp::Combo;
using PCM=std::array<std::vector<float>,2>;
static void check(bool b){if(!b)std::abort();}
static PCM run(float sr,int speaker,float drive,float stereo,float boost,int n){
    C d(sr);d.setParameter(0,(speaker+.5f)/6.9f);d.setParameter(1,drive);d.setParameter(4,stereo);d.setParameter(5,boost);
    constexpr int frames=8192;PCM l{std::vector<float>(frames),std::vector<float>(frames)},a=l;l[0][0]=.5f;l[1][0]=.25f;
    for(int at=0;at<frames;at+=n){const float* in[]{l[0].data()+at,l[1].data()+at};float* out[]{a[0].data()+at,a[1].data()+at};d.processReplacing(in,out,std::min(n,frames-at));check(d.finite());}
    return a;
}
int main(){unsigned cases=0,fail=0;unsigned long long compared=0;double worst=0,ratio=1;
    for(float rate:{44100.f,48000.f,88200.f,96000.f})for(int sp=0;sp<7;++sp)for(float drive:{.25f,.75f})for(float stereo:{.25f,.75f})for(float boost:{0.f,.3f}){
        const auto a=run(rate,sp,drive,stereo,boost,8192);
        for(int n:{1,64,128,512}){
            const auto b=run(rate,sp,drive,stereo,boost,n);double e=0,ea=0,eb=0;
            for(int c=0;c<2;++c)for(int i=0;i<8192;++i){check(std::isfinite(a[c][i])&&std::isfinite(b[c][i]));e=std::max(e,std::abs(double(a[c][i])-b[c][i]));ea+=double(a[c][i])*a[c][i];eb+=double(b[c][i])*b[c][i];}
            check(ea>1.e-8);++cases;compared+=8192;fail+=e!=0.;worst=std::max(worst,e);ratio=std::min(ratio,eb/ea);
        }
    }
    std::printf("COMBO_PARTITION cases=%u stereo_frames=%llu failures=%u maxdiff=%.9g min_energy=%.9g\n",cases,compared,fail,worst,ratio);return fail?1:0;
}
