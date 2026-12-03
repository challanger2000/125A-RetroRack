#include "../research/portable-pilot/Batch3DSP.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <iomanip>
void check(bool v){if(!v)std::abort();}
int main(){
 int cases=0,nonfinite=0,overload=0;float peak=0,at=0,unitPeak=0,unitAt=0;
 for(float sr:{44100.f,48000.f,96000.f})for(float ratio:{0.f,.05f,.1f,.15f}){
  batch3_dsp::Dynamics model(sr);model.setParameter(0,.5f);model.setParameter(1,ratio);model.setParameter(2,0.f);model.setParameter(3,0.f);model.setParameter(4,0.f);
  float pole=model.thr*(1.f-1.f/model.rat);check(pole>0&&std::isfinite(pole));
  for(int k=-128;k<=128;++k){float level=pole*(1.f+float(k)*.0001f);batch3_dsp::Dynamics d=model;
   std::array<float,512> l{},r{},a{},b{};l.fill(level);r.fill(-level);const float* in[]={l.data(),r.data()};float* out[]={a.data(),b.data()};bool finite=true;float p=0;
   for(int block=0;block<8;++block){d.processReplacing(in,out,int(l.size()));for(size_t i=0;i<l.size();++i){if(!std::isfinite(a[i])||!std::isfinite(b[i]))finite=false;else p=std::max({p,std::abs(a[i]),std::abs(b[i])});}}
   ++cases;if(!finite)++nonfinite;if(p>1.f)++overload;if(p>peak){peak=p;at=level;}if(level<=1.f&&p>unitPeak){unitPeak=p;unitAt=level;}
  }
 }
 check(overload>0&&unitPeak>100.f);
 std::cout<<std::setprecision(9)<<cases<<" constant-input scenes; "<<nonfinite<<" nonfinite output scenes; "<<overload<<" above-unity scenes; peak "<<peak<<" FS at input "<<at<<" FS; peak for input <=1 FS: "<<unitPeak<<" FS at "<<unitAt<<" FS\n";
}
