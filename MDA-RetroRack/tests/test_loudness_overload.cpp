#include "../src/RackLoudnessDSP.hpp"
#include <array>
#include <vector>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
// The previous production adapter is represented by applying its original
// block-end overload reset to an otherwise unaltered two-channel recurrence.
// Independent scalar oracle: previous recurrence with its guard each sample.
struct Reference:extra_dsp::Loudness{
 using extra_dsp::Loudness::Loudness;
 void processReplacing(const float* const* in,float* const* out,int n){
  for(int i=0;i<n;++i){
   for(int ch=0;ch<2;++ch){float &z0=ch?Z2:Z0,&z1=ch?Z3:Z1;float a=in[ch][i];
    if(mode==0){z0+=A0*(a-z0+0.3f*z1);a-=z0;z1+=A0*(a-z1);a-=z1;a-=z0*A1;}
    else{z0+=A0*(a-z0);z1+=A0*(z0-z1);a+=A1*(z1-A2*z0);}
    out[ch][i]=a*gain;
   }
  }
  if(std::fabs(Z1)>100.f)Z0=Z1=0.f;
  if(std::fabs(Z3)>100.f)Z2=Z3=0.f;
 }
};
using PCM=std::array<std::vector<float>,2>;
struct Result{PCM audio;std::array<float,4> history;};
template<class D>Result render(float sr,float setting,float amplitude,int block,int channel){
 constexpr int frames=8192;D d(sr);d.setParameter(0,setting);
 PCM in{std::vector<float>(frames),std::vector<float>(frames)},out=in;
 for(int i=0;i<frames;++i)in[channel][i]=i<4096?amplitude*float((i/1024)%2?-1:1):0.f;
 for(int at=0;at<frames;at+=block){const float* a[]{in[0].data()+at,in[1].data()+at};float* b[]{out[0].data()+at,out[1].data()+at};d.processReplacing(a,b,std::min(block,frames-at));}
 for(int i=0;i<frames;++i)if(!std::isfinite(out[channel][i])||out[1-channel][i]!=0.f)std::abort();
 return {out,{d.Z0,d.Z1,d.Z2,d.Z3}};
}
int main(){unsigned cases=0,neg=0,controls=0;double worst=0;
 for(float sr:{44100.f,48000.f,88200.f,96000.f})for(float setting:{.1f,.4f,.7f,1.f})for(float amp:{1.f,200.f,1000.f})for(int channel:{0,1})for(int block:{1,63,512,8192}){
 auto ref=render<Reference>(sr,setting,amp,1,channel),old=render<Reference>(sr,setting,amp,block,channel),fix=render<rack_loudness_dsp::Loudness>(sr,setting,amp,block,channel);
 if(fix.audio!=ref.audio||fix.history!=ref.history){std::fprintf(stderr,"mismatch %.0f %.3f %.0f %d %d\n",sr,setting,amp,channel,block);return 1;}
 bool differ=old.audio!=ref.audio||old.history!=ref.history;neg+=differ;if(amp==1.f){if(differ)return 2;++controls;}
 for(unsigned i=0;i<ref.audio[channel].size();++i)worst=std::max(worst,std::abs(double(ref.audio[channel][i])-old.audio[channel][i]));
 ++cases;
 }
 std::printf("LOUDNESS_OVERLOAD cases=%u historical_differences=%u ordinary_controls=%u maximum=%.9g FS\n",cases,neg,controls,worst);return neg==0;
}
