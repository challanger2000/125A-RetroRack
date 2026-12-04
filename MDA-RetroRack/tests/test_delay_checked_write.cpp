#include "../src/RackDelayDSP.hpp"
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <limits>
#include <memory>
static void check(bool b){if(!b)std::abort();}
static bool exact(float a,float b){return std::bit_cast<std::uint32_t>(a)==std::bit_cast<std::uint32_t>(b);}
template<class D> void run(D& d,const float* l,const float* r,float* a,float* b,int n){const float* in[]{l,r};float* out[]{a,b};d.processReplacing(in,out,n);}
int main(){
    unsigned blocks=0;std::array<float,512> l{},r{},a{},b{},x{},y{};
    for(float sr:{44100.f,48000.f,96000.f})for(int n:{63,128,512})for(int scene=0;scene<8;++scene){
        auto original=std::make_unique<batch4_dsp::Delay>(sr);auto tested=std::make_unique<rack_delay_dsp::Delay>(sr);
        for(int block=0;block<600;++block){
            if(scene&&block%47==0)for(int k=0;k<6;++k){const float v=float((scene*13+block*7+k*19)%101)/100.f;original->setParameter(k,v);tested->setParameter(k,v);}
            for(int i=0;i<n;++i){const auto j=float(block*n+i);l[i]=block%53<33?.41f*std::sin(j*.0123f):0.f;r[i]=block%53<33?.32f*std::cos(j*.043f):0.f;}
            run(*original,l.data(),r.data(),a.data(),b.data(),n);run(*tested,l.data(),r.data(),x.data(),y.data(),n);
            check(tested->finite()&&exact(original->fil0,tested->fil0)&&original->ipos==tested->ipos);
            for(int i=0;i<n;++i)check(exact(a[i],x[i])&&exact(b[i],y[i]));
            ++blocks;
        }
        for(int i=0;i<32768;++i)check(exact(original->buffer[i],tested->buffer[i]));
    }
    for(float sr:{44100.f,48000.f,96000.f})for(float sign:{-1.f,1.f}){
        auto d=std::make_unique<rack_delay_dsp::Delay>(sr);auto old=std::make_unique<batch4_dsp::Delay>(sr);
        for(int k:{2,4,5}){const float v=k==2?0.f:1.f;d->setParameter(k,v);old->setParameter(k,v);}
        l.fill(sign*std::numeric_limits<float>::max());r=l;
        run(*old,l.data(),r.data(),a.data(),b.data(),1);
        run(*d,l.data(),r.data(),x.data(),y.data(),1);
        check(std::isfinite(a[0])&&std::isfinite(b[0])); // fault invisible in output of this block
        check(!d->finite()&&d->fault);
        for(float v:d->buffer)check(std::isfinite(v));
        l.fill(.1f);r.fill(-.05f);x.fill(123.f);y.fill(456.f);
        run(*d,l.data(),r.data(),x.data(),y.data(),128);
        check(!d->finite()&&x[0]==123.f&&y[0]==456.f);
        d=std::make_unique<rack_delay_dsp::Delay>(sr);
        run(*d,l.data(),r.data(),x.data(),y.data(),128);check(d->finite());
    }
    std::printf("%u bit-exact stereo blocks and final ring states; six hidden-overflow latch/reset cases\n",blocks);
}
