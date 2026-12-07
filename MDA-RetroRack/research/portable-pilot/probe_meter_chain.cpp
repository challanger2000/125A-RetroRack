#include "src/SpecMeterDSP.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <vector>
using mda_rack::SpecMeterDSP;
static void check(bool b){if(!b)std::abort();}
static bool exact(float a,float b){return std::bit_cast<uint32_t>(a)==std::bit_cast<uint32_t>(b);}
using Audio=std::array<std::vector<float>,2>;
struct Result{std::vector<std::array<float,26>> bands; float correlation;};
static Result render(float sr,const Audio& in,int block,bool ip){
 SpecMeterDSP meter(sr);Audio out=in;const int n=int(in[0].size()),w=sr>64000?4096:2048;Result result{};
 for(int i=0;i<n;i+=w){for(int j=i;j<i+w;j+=block){const int len=std::min(block,i+w-j);const float* a[]={ (ip?out[0]:in[0]).data()+j,(ip?out[1]:in[1]).data()+j};float* b[]={out[0].data()+j,out[1].data()+j};meter.processReplacing(a,b,len);check(meter.finite());}
 std::array<float,26> v{};for(int c=0;c<2;++c)for(int k=0;k<13;++k){v[c*13+k]=meter.spectrum().channels[c].bands[k];check(std::isfinite(v[c*13+k])&&v[c*13+k]>=0.f);}result.bands.push_back(v);
 }
 for(int c=0;c<2;++c){for(int i=0;i<n;++i)check(exact(out[c][i],in[c][i]));}result.correlation=meter.spectrum().correlation;return result;
}
static double visual(float v){return std::clamp((20.*std::log10(std::max(double(v),1e-20))+70.)/70.,0.,1.);}
int main(){unsigned cases=0;uint64_t words=0;double worst=0,cdiff=0;for(float sr:{44100.f,48000.f,88200.f,96000.f})for(int scene=0;scene<12;++scene){const int n=4*(sr>64000?4096:2048);Audio in{std::vector<float>(n),std::vector<float>(n)};uint32_t rng=1234567;for(int i=0;i<n;++i){float a=.24f*std::sin(i*.027f),b=.17f*std::cos(i*.091f);switch(scene){case 0:break;case 1:b=a;break;case 2:b=-a;break;case 3:b=0;break;case 4:a=0;break;case 5:a=.125f;b=0;break;case 6:a=0;b=-.25f;break;case 7:a=b=0;break;case 8:a=(i%997==0)?1.f:0.f;b=(i%613==0)?-.5f:0.f;break;case 9:a*=1e-7f;b*=1e-7f;break;case 10:rng=rng*1664525u+1013904223u;a=float(rng>>8)/16777216.f-.5f;b=std::clamp(4*a,-.8f,.8f);break;case 11:if(i>n/2){a=b=0;}else{a*=5;b*=3;}break;}in[0][i]=a;in[1][i]=b;}
 const auto ref=render(sr,in,1,false);for(int block:{1,31,127,512,8192})for(bool ip:{false,true}){auto got=render(sr,in,block,ip);check(got.bands.size()==ref.bands.size());for(size_t w=0;w<got.bands.size();++w)for(int k=0;k<26;++k){const auto diff=std::abs(visual(got.bands[w][k])-visual(ref.bands[w][k]));worst=std::max(worst,diff);check(diff<1e-4);}cdiff=std::max(cdiff,std::abs(double(got.correlation)-ref.correlation));++cases;words+=2*n;}
 }std::printf("%u transparency and visible-band partition cases, %llu exact PCM words, largest normalized display difference %.9g, non-displayed correlation difference %.9g\n",cases,(unsigned long long)words,worst,cdiff);}
