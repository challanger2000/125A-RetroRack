#include "../src/RackThruZeroDSP.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <vector>
using Stereo=std::array<std::vector<float>,2>;
constexpr int frames=8192;
template<class D> Stereo render(int rate,int block,float depth,float feedback,bool right){
 D d{float(rate)};d.setParameter(0,0.f);d.setParameter(1,depth);d.setParameter(2,1.f);d.setParameter(3,feedback);d.setParameter(4,1.f);
 Stereo in{std::vector<float>(frames),std::vector<float>(frames)},out=in;
 int delay=int(d.dep);int edge=(delay/block+1)*block-1;in[right][edge-delay]=.5f;
 for(int at=0;at<frames;at+=block){const float* a[]{in[0].data()+at,in[1].data()+at};float* b[]{out[0].data()+at,out[1].data()+at};d.processReplacing(a,b,std::min(block,frames-at));}
 return out;
}
// Reference has identical stimulus alignment to the candidate but one callback.
template<class D> Stereo reference(int rate,int block,float depth,float feedback,bool right){
 D d{float(rate)};d.setParameter(0,0.f);d.setParameter(1,depth);d.setParameter(2,1.f);d.setParameter(3,feedback);d.setParameter(4,1.f);
 Stereo in{std::vector<float>(frames),std::vector<float>(frames)},out=in;
 int delay=int(d.dep);int edge=(delay/block+1)*block-1;in[right][edge-delay]=.5f;
 const float* a[]{in[0].data(),in[1].data()};float* b[]{out[0].data(),out[1].data()};d.processReplacing(a,b,frames);return out;
}
int main(){unsigned cases=0,oldFail=0,fixFail=0,left=0;double worst=0;
 for(int rate:{44100,48000,88200,96000})for(int block:{1,7,64,512})for(float depth:{.25f,.5f,1.f})for(float feedback:{.75f,1.f})for(bool right:{false,true}){
 auto ref=reference<batch4_dsp::ThruZero>(rate,block,depth,feedback,right),old=render<batch4_dsp::ThruZero>(rate,block,depth,feedback,right),fix=render<rack_thruzero_dsp::ThruZero>(rate,block,depth,feedback,right);
 bool bad=ref!=old;oldFail+=right&&bad;left+=!right&&bad;fixFail+=ref!=fix;++cases;
 for(int i=0;i<frames;++i){if(!std::isfinite(fix[right][i])||fix[!right][i]!=0.f)return 1;worst=std::max(worst,std::abs(double(ref[right][i])-old[right][i]));}
 }
 std::printf("THRUZERO_HISTORY cases=%u rightOldFail=%u leftOldFail=%u fixFail=%u maxOldError=%.9g FS\n",cases,oldFail,left,fixFail,worst);return cases!=192||oldFail!=96||fixFail;
}
