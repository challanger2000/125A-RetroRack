#include "TestToneDSP.hpp"
#include <vector>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cmath>
using tone_dsp::TestTone;
void check(bool b){if(!b)std::abort();}
std::vector<float> render(int rate,int mode,int block){
 TestTone t{float(rate)};
 t.setParameter(0,(mode+.25f)/8.9f);t.setParameter(1,.4f);t.setParameter(2,.5f);t.setParameter(3,.1f);t.setParameter(4,.8f);t.setParameter(5,0.f);t.setParameter(6,0.f);t.setParameter(7,1.f);
 std::vector<float> input(block),l(block),r(block),result;
 result.reserve(rate*7);
 for(int off=0;off<rate*7;off+=block){int n=std::min(block,rate*7-off);const float* in[]{input.data(),input.data()};float* out[]{l.data(),r.data()};t.processReplacing(in,out,n);for(int i=0;i<n;++i){check(std::isfinite(l[i])&&l[i]==r[i]);result.push_back(l[i]);}}
 return result;
}
int main(){unsigned changed=0,controls=0;size_t total=0;for(int rate:{44100,48000,96000})for(int mode=0;mode<9;++mode){auto a=render(rate,mode,64),same=render(rate,mode,64);check(a==same);++controls;for(int block:{128,512,8192}){auto b=render(rate,mode,block);size_t different=0,first=a.size();double peak=0;for(size_t i=0;i<a.size();++i){if(a[i]!=b[i]){++different;first=std::min(first,i);peak=std::max(peak,std::abs(double(a[i])-b[i]));}}if(different){++changed;total+=different;}if(mode>=6)std::printf("rate=%d mode=%d block=%d unequal=%zu first=%zu peak=%.9g\n",rate,mode,block,different,first,peak);else check(!different);}}
 std::printf("different_cases=%u controls=%u unequal_left=%zu\n",changed,controls,total);check(changed>0);}
