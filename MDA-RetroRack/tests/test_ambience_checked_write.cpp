#include "../src/RackAmbienceDSP.hpp"
#include "AmbienceTailOracle.hpp"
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
for(float sr:{44100.f,48000.f,96000.f})for(int n:{63,128,512})for(int scene=0;scene<8;++scene){AmbienceTailOracle orig(sr);rack_ambience_dsp::Ambience cand(sr);orig.setParameter(0,float(scene)/7.f);cand.setParameter(0,float(scene)/7.f);for(int block=0;block<600;++block){if(scene&&block%47==0)for(int k=1;k<4;++k){float v=float((scene*13+block*7+k*19)%101)/100.f;orig.setParameter(k,v);cand.setParameter(k,v);}for(int i=0;i<n;++i){auto j=float(block*n+i);l[i]=block%53<33?.41f*std::sin(j*.0123f):0.f;r[i]=block%53<33?.32f*std::cos(j*.043f):0.f;}run(orig,l.data(),r.data(),a.data(),b.data(),n);run(cand,l.data(),r.data(),x.data(),y.data(),n);check(cand.finite()&&eq(orig.fil,cand.fil)&&orig.pos==cand.pos&&orig.rdy==cand.rdy);for(int i=0;i<n;++i)check(eq(a[i],x[i])&&eq(b[i],y[i]));++blocks;}for(int i=0;i<1024;++i)check(eq(orig.buf1[i],cand.buf1[i])&&eq(orig.buf2[i],cand.buf2[i])&&eq(orig.buf3[i],cand.buf3[i])&&eq(orig.buf4[i],cand.buf4[i]));}
unsigned faults=0;for(float sr:{44100.f,48000.f,96000.f})for(float sign:{-1.f,1.f}){rack_ambience_dsp::Ambience d(sr);batch5_dsp::Ambience old(sr);for(int i=0;i<4;i++){d.setParameter(i,1.f);old.setParameter(i,1.f);}float m=sign*std::numeric_limits<float>::max();run(old,&m,&m,a.data(),b.data(),1);run(d,&m,&m,x.data(),y.data(),1);check(d.fault&&!d.finite());bool oldInvalid=false;for(int i=0;i<1024;++i){oldInvalid|=!std::isfinite(old.buf1[i]);check(std::isfinite(d.buf1[i])&&std::isfinite(d.buf2[i])&&std::isfinite(d.buf3[i])&&std::isfinite(d.buf4[i]));}check(oldInvalid);d=rack_ambience_dsp::Ambience(sr);float z=.1f;run(d,&z,&z,x.data(),y.data(),1);check(d.finite());++faults;}
for(float sr:{44100.f,48000.f,96000.f}){rack_ambience_dsp::Ambience d(sr);d.size=std::numeric_limits<float>::quiet_NaN();float z=0;run(d,&z,&z,x.data(),y.data(),1);check(d.fault);++faults;}std::printf("%u exact blocks; %u fault cases\n",blocks,faults);}
