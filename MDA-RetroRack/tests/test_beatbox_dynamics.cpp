#include "../src/BeatBoxDSP.hpp"
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <vector>
using mda_rack::BeatBoxDSP;
constexpr int frames=4096;
using PCM=std::array<std::vector<float>,2>;
static void check(bool b){if(!b)std::abort();}
static PCM render(float rate,float dynamics,const PCM& input,int block){
    auto box=std::make_unique<BeatBoxDSP>(rate);
    std::vector<float> hat(8192,.25f),zero(8192,0.f);
    check(box->restoreKit({rate,7,hat,zero,zero,zero}));
    box->setParameter(9,dynamics);
    PCM out{std::vector<float>(frames),std::vector<float>(frames)};
    for(int at=0;at<frames;at+=block){const float* in[]{input[0].data()+at,input[1].data()+at};float* p[]{out[0].data()+at,out[1].data()+at};box->processReplacing(in,p,std::min(block,frames-at));check(box->finite());}
    return out;
}
// Direct independent original mdaBeatBox.cpp constructor and replacing law.
// A constant known hat kit (with zero kick/snare) isolates the envelope;
// every playback cursor stays within the constant region at every rate.
static std::vector<float> reference(float rate,float dynamics,const PCM& in,bool zeroCoefficients){
    const float attack=zeroCoefficients?0.f:float(std::pow(10.0,-1000.0/rate));
    const float release=zeroCoefficients?0.f:float(std::pow(10.0,-6.0/rate));
    float e=0.f;std::vector<float> out(frames);
    for(int i=0;i<frames;++i){const float sum=in[0][i]+in[1][i];e=sum<e?e*release:sum-attack*(sum-e);out[i]=(1.f+dynamics*(e+e-1.f))*(1.0001f*.25f);}
    return out;
}
int main(int argc,char**){unsigned cases=0,exact=0,broken=0,zeroMatches=0;double worst=0;unsigned long long compared=0;for(float rate:{44100.f,48000.f,88200.f,96000.f})for(float dynamics:{0.f,.25f,.75f,1.f})for(int scene=0;scene<3;++scene){PCM in{std::vector<float>(frames),std::vector<float>(frames)};for(int i=0;i<frames;++i){float x=0;if(scene==0)x=i<512?.25f:0.f;else if(scene==1)x=i<512?.25f:i<1024?-.125f:0.f;else x=i%512<128?.125f:0.f;in[0][i]=x;in[1][i]=x*.5f;}auto ref=reference(rate,dynamics,in,false);auto legacy=reference(rate,dynamics,in,true);auto base=render(rate,dynamics,in,1);check(base[0]==base[1]);for(int block:{1,31,127,512,8192}){auto out=render(rate,dynamics,in,block);check(out==base);check(out[0].size()==ref.size());bool same=out[0]==ref;exact+=same;broken+=!same;zeroMatches+=out[0]==legacy;for(int i=0;i<frames;++i){check(std::isfinite(out[0][i]));worst=std::max(worst,std::abs(double(out[0][i])-ref[i]));}++cases;compared+=frames;}}
std::printf("BeatBox dynamics: cases=%u exact-original=%u differing=%u exact-zero-coefficients=%u stereo-frames=%llu max-abs-error=%.9g FS\n",cases,exact,broken,zeroMatches,compared,worst);
if(argc==1)return broken?1:0;
return cases==240&&exact==60&&broken==180&&zeroMatches==240&&worst>.1?0:2;}
