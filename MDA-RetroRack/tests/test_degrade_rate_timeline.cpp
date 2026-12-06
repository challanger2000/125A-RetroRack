#include "../research/portable-pilot/RackDegradeDSP.hpp"
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>
using rack_degrade_dsp::Degrade;
static void check(bool b){if(!b)std::abort();}
static void configure(Degrade& d,float setting){d.setParameter(0,1.f);d.setParameter(1,1.f);d.setParameter(2,setting);d.setParameter(3,.9f);d.setParameter(4,.5f);d.setParameter(5,.5f);}
int main(){
 unsigned cases=0,failures=0;unsigned long long compared=0,updates=0;
 constexpr unsigned frames=16384;
 for(float rate:{44100.f,48000.f,88200.f,96000.f})for(unsigned scene=0;scene<6;++scene){
  Degrade d(rate);configure(d,.25f);
  unsigned elapsed=0,acc=0;double sumL=0,sumR=0,heldL=0,heldR=0;bool previous=false;
  double peak=0;unsigned mismatch=0,events=0;
  for(unsigned i=0;i<frames;++i){
   float setting;
   switch(scene){
    case 0:setting=i%2?.35f:.25f;break;
    case 1:setting=i%2?.75f:.65f;break;
    case 2:setting=i%2?.75f:.25f;break;
    case 3:setting=.6f+.35f*float(i%997)/996.f;break;
    case 4:setting=.2f+.6f*float(i%1999)/1998.f;break;
    default:setting=(i/4096)%2?.65f:.99f;break;
   }
   const bool average=setting>.5f;
   const unsigned period=unsigned(std::exp(18.f*std::abs(setting-.5f)));
   float l=float(1+i%31)/128.f,r=-float(1+(i*3)%23)/128.f,a=0,b=0;
   if(average!=previous){acc=0;sumL=sumR=0;}previous=average;
   if(average){sumL+=l;sumR+=r;++acc;}
   if(++elapsed>=period){
    const auto quant=[](double x){return double(int(-16384.*x))/32768.;};
    heldL=quant(average?sumL/acc:l);heldR=quant(average?sumR/acc:r);
    acc=0;sumL=sumR=0;elapsed=0;++events;
   }
   d.setParameter(2,setting);const float* in[]{&l,&r};float* out[]{&a,&b};d.processReplacing(in,out,1);
   check(!d.left.conversionFault&&!d.right.conversionFault&&std::isfinite(a)&&std::isfinite(b));
   constexpr double lsb=1./32768.;
   if(d.left.tcount!=int(elapsed+1)||d.right.tcount!=int(elapsed+1)||std::abs(d.left.buf5-heldL)>lsb||std::abs(d.right.buf5-heldR)>lsb)++mismatch;
   peak=std::max({peak,std::abs(double(a)),std::abs(double(b))});++compared;
  }
  check(events>0);updates+=events;const bool ok=mismatch==0&&peak>.01;
  std::printf("RATE_TIMELINE rate=%.0f scene=%u updates=%u mismatches=%u peak=%.9g %s\n",rate,scene,events,mismatch,peak,ok?"PASS":"FAIL");++cases;failures+=!ok;
 }
 std::printf("RATE_TIMELINE_TOTAL cases=%u frames=%llu expected_updates=%llu failures=%u\n",cases,compared,updates,failures);return failures?1:0;
}
