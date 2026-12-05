#include "src/RackThruZeroDSP.hpp"
#include <array>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
using D=rack_thruzero_dsp::ThruZero;
void check(bool b){if(!b)std::abort();}
int main(){unsigned scenes=0,changed=0,controls=0;size_t words=0,different=0;float maxdiff=0;
for(float rate:{44100.f,48000.f,96000.f})for(float level:{.1f,.3f,.6f})for(unsigned lane=0;lane<5;++lane){
 D live(rate),cold(rate),same(rate);float original=live.programs[0].param[lane];live.setParameter(lane,original>.5f?.25f:.75f);live.setParameter(lane,original);same.setParameter(lane,original);
 check(live.phi==cold.phi&&live.fb1==cold.fb1&&live.fb2==cold.fb2&&live.bufpos==cold.bufpos);check(live.fb==same.fb&&cold.fb==0.f);
 bool diff=false;for(int block=0;block<16;++block){std::array<float,256> l{},r{},a{},b{},c{},d{},e{},f{};
 for(int i=0;i<256;++i){int n=block*256+i;l[i]=level*std::sin(float(n+1)*.043f);r[i]=level*.8f*std::cos(float(n+1)*.071f);}
 const float* in[]{l.data(),r.data()};float* out1[]{a.data(),b.data()},*out2[]{c.data(),d.data()},*out3[]{e.data(),f.data()};live.processReplacing(in,out1,256);cold.processReplacing(in,out2,256);same.processReplacing(in,out3,256);check(live.finite()&&cold.finite()&&same.finite()&&a==e&&b==f);
 for(int i=0;i<256;++i)for(auto [x,y]:{std::pair{a[i],c[i]},std::pair{b[i],d[i]}}){check(std::isfinite(x)&&std::isfinite(y));if(x!=y){diff=true;++different;maxdiff=std::max(maxdiff,std::abs(x-y));}++words;}
 }if(diff)++changed;++scenes;++controls;
 if(lane==0)std::printf("rate=%.0f level=%.2f feedback live=%.9g cold=%.9g diff=%d\n",rate,level,live.fb,cold.fb,diff);
}std::printf("scenes=%u different=%u controls=%u words=%zu unequal=%zu max_abs_fs=%.9g\n",scenes,changed,controls,words,different,maxdiff);check(changed==45&&controls==45);}
