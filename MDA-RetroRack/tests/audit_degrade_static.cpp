#include "../research/portable-pilot/RackDegradeDSP.hpp"
#define rack_degrade_dsp prior_degrade_dsp
#include "before.hpp"
#undef rack_degrade_dsp
#include <array>
#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
int main(){unsigned scenes=0;unsigned long long compared=0;for(float rate:{44100.f,48000.f,88200.f,96000.f})for(float setting:{0.f,.25f,.35f,.5f,.65f,.75f,1.f})for(int block:{1,63,512,8192}){
 rack_degrade_dsp::Degrade a(rate);prior_degrade_dsp::Degrade b(rate);
 a.setParameter(2,setting);b.setParameter(2,setting);a.setParameter(1,1.f);b.setParameter(1,1.f);
 std::array<float,8192> l{},r{},x{},y{},u{},v{};for(int at=0;at<32768;at+=block){const int n=std::min(block,32768-at);for(int i=0;i<n;++i){l[i]=float((at+i)%97-48)/128.f;r[i]=float((at+i)%31-15)/64.f;}const float* in[]{l.data(),r.data()};float* out1[]{x.data(),y.data()};float* out2[]{u.data(),v.data()};a.processReplacing(in,out1,n);b.processReplacing(in,out2,n);for(int i=0;i<n;++i){if(std::bit_cast<std::uint32_t>(x[i])!=std::bit_cast<std::uint32_t>(u[i])||std::bit_cast<std::uint32_t>(y[i])!=std::bit_cast<std::uint32_t>(v[i]))std::abort();++compared;}}++scenes;}
 std::printf("STATIC cases=%u stereo_frames=%llu exact PASS\n",scenes,compared);}
