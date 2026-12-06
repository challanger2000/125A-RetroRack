#include "../src/RackCheckedBuffers.hpp"
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
static void check(bool b){if(!b)std::abort();}
static float pole(float hz,float sr){const float r=.999f,j=r*r-1,k=float(2.f-2.f*r*r*std::cos(.647f*hz/sr));return float((std::sqrt(k*k-4.f*j*j)-k)/(2.f*j));}
int main(){constexpr int n=2048;unsigned failures=0,cases=0;double worst=0;
for(float rate:{44100.f,48000.f,88200.f,96000.f})for(int speaker=2;speaker<=6;++speaker)for(int mode:{0,1}){
 rack_checked_buffer_dsp::Combo d(rate);d.ster=1;d.mode=mode;d.drive=1;d.clip=.5f;d.bias=0;d.hpf=pole(speaker==5?459.f:speaker==6?382.f:25.f,rate);
 const std::array<float,5> hz{1685,1385,1685,2795,1744},trim{1.10f,.98f,.96f,.59f,.30f},m1{-1.70f,-.53f,-.85f,-.29f,-.96f},m2{.82f,.21f,.41f,.38f,1.6f},f1{6546,7345,6546,982,356},f2{4315,1193,3315,2402,1263};
 const auto k=speaker-2;d.lpf=pole(hz[k],rate);d.trim=trim[k]*2;d.mix1=m1[k];d.mix2=m2[k];d.del1=int(rate/f1[k]);d.del2=int(rate/f2[k]);
 std::array<float,n> l{},r{},a{},b{};l[0]=.25f;r[0]=-.125f;l[1003]=-.2f;r[1003]=.1f;const float* in[]{l.data(),r.data()};float* out[]{a.data(),b.data()};d.processReplacing(in,out,n);check(d.finite());
 float g=1.f-d.lpf;g=d.trim*g*g*g*g;float peak=0;unsigned unequal=0;for(int ch=0;ch<2;++ch){auto& input=ch?r:l;auto& actual=ch?b:a;std::array<float,n> raw{};float x1=0,x2=0,x3=0,x4=0,x5=0;for(int i=0;i<n;++i){float u=input[i];raw[i]=mode?u/(1.f+std::abs(u)):std::clamp(u,-d.clip,d.clip);float comb=raw[i];comb+=d.mix1*(i>=d.del1?raw[i-d.del1]:0.f)+d.mix2*(i>=d.del2?raw[i-d.del2]:0.f);x1=d.lpf*x1+g*comb;x2=d.lpf*x2+x1;x3=d.lpf*x3+x2;x4=d.lpf*x4+x3;x5=d.hpf*(x5-x4)+x4;const float expected=x4-x5;peak=std::max(peak,std::abs(expected));double diff=std::abs(double(expected)-actual[i]);worst=std::max(worst,diff);unequal+=diff>1.e-7;}}
 check(peak>1.e-4f);bool ok=unequal==0&&d.bufpos==952;failures+=!ok;++cases;std::printf("rate=%.0f speaker=%d mode=%d cursor=%d unequal=%u %s\n",rate,speaker,mode,d.bufpos,unequal,ok?"PASS":"FAIL");}
std::printf("cases=%u failures=%u maxdiff=%.9g\n",cases,failures,worst);return failures?1:0;}
