#include "Batch5DSP.hpp"
#include <vector>
#include <cmath>
#include <iostream>
int main(){for(float sr:{44100.f,48000.f,96000.f})for(int block:{1,63,512,22050}){batch5_dsp::RePsycho k(sr);k.setParameter(6,1.f);std::vector<float> l(22050),r(22050),a(22050),b(22050);l[0]=.6f;r[0]=.4f;l.back()=.07f;r.back()=-.08f;for(int off=0;off<22050;){int len=std::min(block,22050-off);const float* in[]={l.data()+off,r.data()+off};float* out[]={a.data()+off,b.data()+off};k.processReplacing(in,out,len);off+=len;}if(k.tim!=22050||a.back()!=l.back()||b.back()!=r.back())return 1;}std::cout<<"RePsycho unity/HQ final sample: 12/12 exact stereo endpoints\n";}
