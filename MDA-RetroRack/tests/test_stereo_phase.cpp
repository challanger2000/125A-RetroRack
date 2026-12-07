#include "../src/RackStereoDSP.hpp"
#include <algorithm>
#include <array>
#include <vector>
#include <cstdio>
#include <cmath>
#include <cstdlib>
using PCM=std::array<std::vector<float>,2>;
template<class D> PCM render(int rate,int block,float mod,float speed,float delay){
 D d{float(rate)};d.setParameter(1,delay);d.setParameter(3,mod);d.setParameter(4,speed);
 int n=rate*3; PCM in{std::vector<float>(n),std::vector<float>(n)},out=in;
 for(int i=0;i<n;++i){in[0][i]=.3f*std::sin(float(i)*.041f);in[1][i]=.2f*std::cos(float(i)*.023f);}
 for(int at=0;at<n;at+=block){const float* a[]{in[0].data()+at,in[1].data()+at};float* b[]{out[0].data()+at,out[1].data()+at};d.processReplacing(a,b,std::min(block,n-at));}
 return out;
}
int main(){unsigned cases=0,oldFail=0,fixFail=0,unmod=0;double worst=0;
 for(int sr:{44100,48000,88200,96000})for(float mod:{0.f,.5f,1.f})for(float speed:{.5f,.8f,1.f})for(float delay:{.2f,.8f})for(int block:{63,512,8192}){
 auto a=render<batch3_dsp::Stereo>(sr,1,mod,speed,delay),b=render<batch3_dsp::Stereo>(sr,block,mod,speed,delay),c=render<rack_stereo_dsp::Stereo>(sr,block,mod,speed,delay);
 bool bad=a!=b;oldFail+=bad;fixFail+=a!=c;unmod+=mod==0;
 if(mod==0 && bad)return 2;
 for(int ch=0;ch<2;++ch)for(size_t i=0;i<a[ch].size();++i){if(!std::isfinite(c[ch][i]))return 3;worst=std::max(worst,std::abs(double(a[ch][i])-b[ch][i]));}
 ++cases;
 }
 std::printf("STEREO_PHASE cases=%u historicalFail=%u fixedFail=%u unmodulated=%u worst=%.9g FS\n",cases,oldFail,fixFail,unmod,worst);return !oldFail||fixFail;
}
