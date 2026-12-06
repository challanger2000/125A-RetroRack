#include "../src/RackCheckedBuffers.hpp"
#include "ComboStereoOracle.hpp"
#include <algorithm>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
static void check(bool b){if(!b)std::abort();}
static bool same(float a,float b){return std::bit_cast<uint32_t>(a)==std::bit_cast<uint32_t>(b);}
int main(){unsigned cases=0,failures=0;unsigned long long frames=0;double worst=0;
 for(float rate:{44100.f,48000.f,88200.f,96000.f})for(int speaker=0;speaker<7;++speaker)for(float drive:{.25f,.75f})for(float stereo:{.25f,.75f})for(int block:{1,63,512,2048}){
  rack_checked_buffer_dsp::Combo actual(rate);ComboStereoOracle ref(rate);
  for(int p=0;p<7;++p){const float v=std::array<float,7>{(float(speaker)+.5f)/6.9f,drive,.5f,.5f,stereo,0.f,.5f}[p];actual.setParameter(p,v);ref.setParameter(p,v);}
  check(actual.ster==(stereo>.5f)&&actual.mode==(drive<.5f));
  std::array<float,2048> l{},r{},a{},b{},x{},y{};bool ok=true;float peak=0;
  for(int at=0;at<8192;at+=block){const int n=std::min(block,8192-at);for(int i=0;i<n;++i){const int j=at+i;l[i]=j<4096?float(j%97-48)/512.f:0.f;r[i]=j<4096?float(j%31-15)/256.f:0.f;}
   const float* in[]{l.data(),r.data()};float* out[]{a.data(),b.data()};float* reference[]{x.data(),y.data()};actual.processReplacing(in,out,n);ref.processReplacing(in,reference,n);check(actual.finite());
   for(int i=0;i<n;++i){ok&=same(a[i],x[i])&&same(b[i],y[i]);worst=std::max({worst,std::abs(double(a[i])-x[i]),std::abs(double(b[i])-y[i])});peak=std::max({peak,std::abs(a[i]),std::abs(b[i])});++frames;}
  }
  check(peak>.0001f);ok&=actual.bufpos==ref.bufpos;for(int i=0;i<1024;++i)ok&=same(actual.buffer[i],ref.buffer[i])&&same(actual.buffe2[i],ref.buffe2[i]);++cases;failures+=!ok;
 }
 std::printf("COMBO_SETTER cases=%u stereo_frames=%llu max_error=%.9g failures=%u\n",cases,frames,worst,failures);return failures?1:0;}
