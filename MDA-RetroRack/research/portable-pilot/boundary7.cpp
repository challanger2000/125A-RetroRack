#include "Batch7DSP.hpp"
#include <array>
#include <bit>
#include <vector>
#include <iostream>
#include <cstdlib>
void check(bool b){if(!b)std::exit(1);}
int main(){
 for(float sr:{44100.f,48000.f,96000.f})for(int block:{1,63,512,1024}){batch7_dsp::Shepard s(sr);s.setParameter(1,.5f);std::vector<float> l(1024),r(1024),a(1024),b(1024);for(int off=0;off<1024;){int len=std::min(block,1024-off);const float* in[]={l.data()+off,r.data()+off};float* out[]={a.data()+off,b.data()+off};s.processReplacing(in,out,len);off+=len;}check(a[510]==0.f&&b[510]==0.f&&std::isfinite(a[511])&&a[511]!=0.f);}
 batch7_dsp::Dither rng(44100);for(int expected:{41,18467,6334,26500,19169})check(rng.rand()==expected);
 for(float sr:{44100.f,48000.f,96000.f})for(float mode:{.1f,.4f,.7f,1.f}){batch7_dsp::Dither a(sr),b(sr),other(sr);a.setParameter(1,mode);b.setParameter(1,mode);other.setParameter(1,.4f);float zero[512]{},x[512]{},y[512]{},z[512]{},w[512]{};const float* in[]={zero,zero};float* out[]={x,y};float* alt[]={z,w};for(int j=0;j<20;++j){a.processReplacing(in,out,512);other.processReplacing(in,alt,512);b.processReplacing(in,alt,512);for(int i=0;i<512;++i)check(std::bit_cast<uint32_t>(x[i])==std::bit_cast<uint32_t>(z[i])&&std::bit_cast<uint32_t>(y[i])==std::bit_cast<uint32_t>(w[i]));}}
 std::cout<<"Shepard boundary 12/12; Dither fixed sequence 5/5; interleaved Dither instances 12/12\n";
}
