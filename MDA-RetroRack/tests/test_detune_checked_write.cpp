#include "../src/RackDetuneCheckedDSP.hpp"
#include <array>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
void check(bool b){if(!b)std::abort();}
bool eq(float a,float b){return std::bit_cast<uint32_t>(a)==std::bit_cast<uint32_t>(b);}
template<class D> void run(D& d,const float* l,const float* r,float* a,float* b,int n){const float* in[]{l,r};float* out[]{a,b};d.processReplacing(in,out,n);}
int main(){unsigned blocks=0;std::array<float,512> l{},r{},a{},b{},x{},y{};
for(float sr:{44100.f,48000.f,96000.f})for(int n:{63,128,512})for(int scene=0;scene<8;++scene){rack_detune_dsp::Detune orig(sr);rack_detune_checked_dsp::Detune cand(sr);for(int block=0;block<600;++block){if(scene&&block%47==0)for(int k=0;k<4;++k){float v=float((scene*13+block*7+k*19)%101)/100.f;orig.setParameter(k,v);cand.setParameter(k,v);}for(int i=0;i<n;++i){auto j=float(block*n+i);l[i]=block%53<33?.41f*std::sin(j*.0123f):0.f;r[i]=block%53<33?.32f*std::cos(j*.043f):0.f;}run(orig,l.data(),r.data(),a.data(),b.data(),n);run(cand,l.data(),r.data(),x.data(),y.data(),n);check(cand.finite()&&eq(orig.pos1,cand.pos1)&&eq(orig.pos2,cand.pos2)&&orig.pos0==cand.pos0);for(int i=0;i<n;++i)check(eq(a[i],x[i])&&eq(b[i],y[i]));++blocks;}for(int i=0;i<4096;++i)check(eq(orig.buf[i],cand.buf[i])&&eq(orig.win[i],cand.win[i]));}
unsigned faults=0;for(float sr:{44100.f,48000.f,96000.f})for(float sign:{-1.f,1.f}){rack_detune_checked_dsp::Detune d(sr);rack_detune_dsp::Detune old(sr);for(int i=0;i<4;i++){d.setParameter(i,1.f);old.setParameter(i,1.f);}float m=sign*std::numeric_limits<float>::max();run(old,&m,&m,a.data(),b.data(),1);run(d,&m,&m,x.data(),y.data(),1);check(d.fault&&!d.finite());bool oldInvalid=false;for(int i=0;i<4096;++i){oldInvalid|=!std::isfinite(old.buf[i]);check(std::isfinite(d.buf[i]));}check(oldInvalid);d=rack_detune_checked_dsp::Detune(sr);float z=.1f;run(d,&z,&z,x.data(),y.data(),1);check(d.finite());++faults;}
for(float sr:{44100.f,48000.f,96000.f})for(int scene=0;scene<3;++scene){rack_detune_checked_dsp::Detune d(sr);if(scene==0)d.dpos1=std::numeric_limits<float>::quiet_NaN();if(scene==1)d.dpos2=-1e9f;if(scene==2)d.buflen=0;float z=0;run(d,&z,&z,x.data(),y.data(),1);check(d.fault&&!d.finite());++faults;}std::printf("%u exact blocks; %u fault cases\n",blocks,faults);}
