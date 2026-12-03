#include "OriginalBatch6.hpp"
#include "Batch6DSP.hpp"
#include <array>
#include <bit>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <vector>
#include <algorithm>
#include <cmath>
using namespace std;
constexpr size_t n=16384;
void check(bool ok){if(!ok){cerr<<"Vocoder comparison failed\n";exit(1);}}
int main(){int cases=0;size_t changed=0;
for(float sr:{44100.f,48000.f,96000.f})for(int block:{1,63,512})for(int preset=0;preset<5;++preset)for(int mode=0;mode<2;++mode){
 original_batch6::Vocoder ref(sr);batch6_dsp::Vocoder dsp(sr),interleaved(sr),other(sr);
 ref.curProgram=dsp.curProgram=interleaved.curProgram=preset;ref.resume();dsp.resume();interleaved.resume();
 vector<float> l(n+1),r(n+1),a(n+1),b(n+1),x(n+1),y(n+1),z(n+1),w(n+1);
 for(size_t i=1;i<=n;++i){l[i]=.18f*sin(float(i)*.07f)+.12f*sin(float(i)*.17f);r[i]=.19f*(float(i%53)/26.f-1.f);}
 size_t next=4096;
 for(size_t off=1;off<=n;){if(off==next+1){if(mode){float v=(next==8192)?0.f:1.f;ref.setParameter(7,v);dsp.setParameter(7,v);interleaved.setParameter(7,v);ref.setParameter(0,1.f-v);dsp.setParameter(0,1.f-v);interleaved.setParameter(0,1.f-v);}next+=4096;}
 size_t len=min({size_t(block),n-off+1,next+1-off});float* ri[]={l.data()+off,r.data()+off};float* ro[]={a.data()+off,b.data()+off};const float* in[]={l.data()+off,r.data()+off};float* out[]={x.data()+off,y.data()+off};float* io[]={z.data()+off,w.data()+off};ref.processReplacing(ri,ro,int(len));dsp.processReplacing(in,out,int(len));interleaved.processReplacing(in,io,int(len));for(size_t i=off;i<off+len;++i)check(bit_cast<uint32_t>(x[i])==bit_cast<uint32_t>(z[i])&&bit_cast<uint32_t>(y[i])==bit_cast<uint32_t>(w[i]));other.setParameter(7,(off&1)?1.f:0.f);other.processReplacing(in,io,int(len));

 for(size_t i=off;i<off+len;++i){check(isfinite(a[i])&&isfinite(b[i])&&bit_cast<uint32_t>(a[i])==bit_cast<uint32_t>(x[i])&&bit_cast<uint32_t>(b[i])==bit_cast<uint32_t>(y[i]));if(abs(a[i])>1.e-7f)++changed;}
 off+=len;}
 ++cases;}
 check(changed>0);cout<<"Vocoder preset/automation comparisons: "<<cases<<"/"<<cases<<", nonzero samples "<<changed<<"\n";
}
