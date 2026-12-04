#include "../src/RackStereoDSP.hpp"
#include <array>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
static void check(bool b){if(!b)std::abort();}
static bool exact(float a,float b){return std::bit_cast<std::uint32_t>(a)==std::bit_cast<std::uint32_t>(b);}
template<class D> void run(D& d,const float* l,const float* r,float* a,float* b,int n){const float* in[]{l,r};float* out[]{a,b};d.processReplacing(in,out,n);}
int main(){
    unsigned blocks=0;std::array<float,512> l{},r{},a{},b{},x{},y{};
    for(float sr:{44100.f,48000.f,96000.f})for(int n:{63,128,512})for(int scene=0;scene<8;++scene){
        batch3_dsp::Stereo original(sr);rack_stereo_dsp::Stereo tested(sr);
        for(int block=0;block<600;++block){
            if(scene&&block%47==0)for(int k=0;k<5;++k){const float v=(scene==7?1.f:float((scene*13+block*7+k*19)%101)/100.f);original.setParameter(k,v);tested.setParameter(k,v);}
            for(int i=0;i<n;++i){const auto j=float(block*n+i);l[i]=block%53<33?.41f*std::sin(j*.0123f):0.f;r[i]=block%53<33?.32f*std::cos(j*.0432f):0.f;}
            run(original,l.data(),r.data(),a.data(),b.data(),n);run(tested,l.data(),r.data(),x.data(),y.data(),n);
            check(tested.finite()&&exact(original.phi,tested.phi)&&original.bufpos==tested.bufpos);
            for(int i=0;i<n;++i)check(exact(a[i],x[i])&&exact(b[i],y[i]));
            ++blocks;
        }
        for(int i=0;i<4800;++i)check(exact(original.buffer[i],tested.buffer[i]));
    }
    unsigned faults=0;
    for(float sr:{44100.f,48000.f,96000.f})for(float sign:{-1.f,1.f})for(float modulation:{0.f,1.f}){
        rack_stereo_dsp::Stereo d(sr);d.setParameter(3,modulation);l[0]=r[0]=sign*std::numeric_limits<float>::max();
        run(d,l.data(),r.data(),a.data(),b.data(),1);check(!d.finite());for(float v:d.buffer)check(std::isfinite(v));
        l[0]=r[0]=.25f; a[0]=b[0]=7.f;run(d,l.data(),r.data(),a.data(),b.data(),1);check(a[0]==7.f&&b[0]==7.f&&!d.finite());
        d=rack_stereo_dsp::Stereo(sr);run(d,l.data(),r.data(),a.data(),b.data(),1);check(d.finite()&&std::isfinite(a[0])&&std::isfinite(b[0]));++faults;
    }
    unsigned indices=0;
    for(float sr:{44100.f,48000.f,96000.f})for(int mode=0;mode<5;++mode){
        rack_stereo_dsp::Stereo d(sr);d.setParameter(3,1.f);
        if(mode==0)d.bufpos=-1;if(mode==1)d.bufpos=4411;if(mode==2)d.phi=std::numeric_limits<float>::quiet_NaN();if(mode==3)d.fdel=std::numeric_limits<float>::quiet_NaN();if(mode==4)d.mod=5000.f,d.phi=1.5707963f;
        run(d,l.data(),r.data(),a.data(),b.data(),1);check(!d.finite());++indices;
    }
    std::printf("%u exact stereo blocks; %u overflow/latch/reset; %u invalid state probes\n",blocks,faults,indices);
}
