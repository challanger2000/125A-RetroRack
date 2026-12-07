#include "../src/RackThruZeroDSP.hpp"
#include "ThruZeroHistoryOracle.hpp"
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <limits>
static void check(bool b){if(!b)std::abort();}
static bool exact(float a,float b){return std::bit_cast<std::uint32_t>(a)==std::bit_cast<std::uint32_t>(b);}
template<class D> void run(D& d,const float* l,const float* r,float* a,float* b,int n){const float* in[]{l,r};float* out[]{a,b};d.processReplacing(in,out,n);}
int main(){
    unsigned blocks=0;std::array<float,512> l{},r{},a{},b{},x{},y{};
    for(float sr:{44100.f,48000.f,96000.f})for(int n:{63,128,512})for(int scene=0;scene<8;++scene){
        ThruZeroHistoryOracle original(sr);rack_thruzero_dsp::ThruZero tested(sr);
        for(int block=0;block<600;++block){
            if(scene&&block%47==0)for(int k=0;k<5;++k){const float v=float((scene*13+block*7+k*19)%101)/100.f;original.setParameter(k,v);tested.setParameter(k,v);}
            for(int i=0;i<n;++i){const auto j=float(block*n+i);l[i]=block%53<33?.41f*std::sin(j*.0123f):0.f;r[i]=block%53<33?.32f*std::cos(j*.043f):0.f;}
            run(original,l.data(),r.data(),a.data(),b.data(),n);run(tested,l.data(),r.data(),x.data(),y.data(),n);
            check(tested.finite()&&exact(original.phi,tested.phi)&&exact(original.fb1,tested.fb1)&&exact(original.fb2,tested.fb2)&&original.bufpos==tested.bufpos);
            for(int i=0;i<n;++i)check(exact(a[i],x[i])&&exact(b[i],y[i]));
            ++blocks;
        }
        for(int i=0;i<2048;++i)check(exact(original.buffer[i],tested.buffer[i])&&exact(original.buffer2[i],tested.buffer2[i]));
    }
    unsigned hidden=0;
    for(float sr:{44100.f,48000.f,96000.f})for(float sign:{-1.f,1.f})for(bool right:{false,true}){
        rack_thruzero_dsp::ThruZero d(sr);batch4_dsp::ThruZero old(sr);
        for(int k=0;k<5;++k){const float v=k==0||k==2?0.f:1.f;d.setParameter(k,v);old.setParameter(k,v);}
        const float extreme=sign*std::numeric_limits<float>::max();
        l.fill(right?0.f:extreme);r.fill(right?extreme:0.f);
        d.fb1=old.fb1=l[0];d.fb2=old.fb2=r[0];
        run(old,l.data(),r.data(),a.data(),b.data(),1);run(d,l.data(),r.data(),x.data(),y.data(),1);
        check(std::isfinite(a[0])&&std::isfinite(b[0])&&!std::isfinite(right?old.buffer2[2047]:old.buffer[2047]));
        check(!d.finite()&&d.fault);for(float v:d.buffer)check(std::isfinite(v));for(float v:d.buffer2)check(std::isfinite(v));
        l.fill(.1f);r.fill(-.05f);x.fill(123.f);y.fill(456.f);run(d,l.data(),r.data(),x.data(),y.data(),128);
        check(!d.finite()&&x[0]==123.f&&y[0]==456.f);
        d=rack_thruzero_dsp::ThruZero(sr);run(d,l.data(),r.data(),x.data(),y.data(),128);check(d.finite());++hidden;
    }
    unsigned invalid=0;
    for(float sr:{44100.f,48000.f,96000.f}){rack_thruzero_dsp::ThruZero d(sr);d.dep=std::numeric_limits<float>::quiet_NaN();run(d,l.data(),r.data(),x.data(),y.data(),1);check(!d.finite()&&d.fault);++invalid;}
    std::printf("%u bit-exact stereo blocks and final ring states; %u hidden-overflow latch/reset cases; %u invalid index cases\n",blocks,hidden,invalid);
}
