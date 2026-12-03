#include "OriginalTestTone.hpp"
#include "TestToneDSP.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <iostream>
#include <vector>
#include <cstdlib>
int main(){unsigned cases=0;float peak=0;for(float sr:{44100.f,48000.f,96000.f})for(int block:{63,512,8192})for(int mode=0;mode<9;++mode)for(float pan:{0.f,.5f,1.f}){
 original_tone::reference_seed=1;original_tone::TestTone ref(sr);tone_dsp::TestTone dsp(sr);auto set=[&](int i,float v){ref.setParameter(i,v);dsp.setParameter(i,v);};set(0,(mode+.25f)/8.9f);set(1,.55f);set(2,pan);set(3,.3f);set(4,.6f);set(5,0.f);set(6,0.f);
 int n=int(sr*4.25f);std::vector<float> l(n+1),r(n+1),a(n+1),b(n+1),x(n+1),y(n+1);unsigned active=0;
 for(int off=1;off<=n;){int len=std::min(block,n-off+1);float* ri[]={l.data()+off,r.data()+off};float* ro[]={a.data()+off,b.data()+off};const float* in[]={l.data()+off,r.data()+off};float* out[]={x.data()+off,y.data()+off};ref.processReplacing(ri,ro,len);dsp.processReplacing(in,out,len);for(int i=off;i<off+len;++i){if(!std::isfinite(a[i])||!std::isfinite(b[i])||std::bit_cast<uint32_t>(a[i])!=std::bit_cast<uint32_t>(x[i])||std::bit_cast<uint32_t>(b[i])!=std::bit_cast<uint32_t>(y[i]))return 1;if(a[i]!=0.f||b[i]!=0.f)++active;if((pan==0.f&&b[i]!=0.f)||(pan==1.f&&a[i]!=0.f))return 2;peak=std::max({peak,std::abs(a[i]),std::abs(b[i])});}off+=len;}
 if((mode==4&&active!=0)||(mode!=4&&active==0))return 3;++cases;
 }std::cout<<cases<<" exact long-mode comparisons; peak "<<peak<<" FS\n";
}
