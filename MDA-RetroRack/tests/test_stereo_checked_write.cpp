#include "../src/RackStereoDSP.hpp"
#include <array>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <source_location>
static void check(bool b,std::source_location loc=std::source_location::current()){
    if(!b){std::fprintf(stderr,"%s:%u check failed\n",loc.file_name(),loc.line());std::abort();}
}
static bool exact(float a,float b){return std::bit_cast<std::uint32_t>(a)==std::bit_cast<std::uint32_t>(b);}
template<class D> void run(D& d,const float* l,const float* r,float* a,float* b,int n){const float* in[]{l,r};float* out[]{a,b};d.processReplacing(in,out,n);}
int main(){
    unsigned blocks=0;std::array<float,512> l{},r{},a{},b{},x{},y{};
    for(float sr:{44100.f,48000.f,96000.f})for(int n:{63,128,512})for(int scene=0;scene<8;++scene){
        batch3_dsp::Stereo original(sr);rack_stereo_dsp::Stereo tested(sr);
        for(int block=0;block<600;++block){
            if(scene&&block%47==0)for(int k=0;k<5;++k){const float v=(scene==7?1.f:float((scene*13+block*7+k*19)%101)/100.f);original.setParameter(k,v);tested.setParameter(k,v);}
            for(int i=0;i<n;++i){const auto j=float(block*n+i);l[i]=block%53<33?.41f*std::sin(j*.0123f):0.f;r[i]=block%53<33?.32f*std::cos(j*.0432f):0.f;}
            // SA22: independent historical scalar reference defines phase chronology.
            for(int i=0;i<n;++i)run(original,l.data()+i,r.data()+i,a.data()+i,b.data()+i,1);
            run(tested,l.data(),r.data(),x.data(),y.data(),n);
            const bool stateOK=tested.finite()&&exact(original.phi,tested.phi)&&original.bufpos==tested.bufpos;
            if(!stateOK)std::fprintf(stderr,"Stereo state mismatch rate=%.0f blockSize=%d scene=%d block=%d finite=%d fault=%d phase=%08x/%08x cursor=%d/%d delay=%.9g modulation=%.9g\n",sr,n,scene,block,int(tested.finite()),int(tested.fault),std::bit_cast<uint32_t>(original.phi),std::bit_cast<uint32_t>(tested.phi),original.bufpos,tested.bufpos,tested.fdel,tested.mod);
            check(stateOK);
            for(int i=0;i<n;++i){
                const bool pcmOK=exact(a[i],x[i])&&exact(b[i],y[i]);
                if(!pcmOK)std::fprintf(stderr,"Stereo PCM mismatch rate=%.0f blockSize=%d scene=%d block=%d sample=%d left=%08x/%08x right=%08x/%08x phase=%08x delay=%.9g modulation=%.9g\n",sr,n,scene,block,i,std::bit_cast<uint32_t>(a[i]),std::bit_cast<uint32_t>(x[i]),std::bit_cast<uint32_t>(b[i]),std::bit_cast<uint32_t>(y[i]),std::bit_cast<uint32_t>(tested.phi),tested.fdel,tested.mod);
                check(pcmOK);
            }
            ++blocks;
        }
        for(int i=0;i<4800;++i){
            const bool bufferOK=exact(original.buffer[i],tested.buffer[i]);
            if(!bufferOK)std::fprintf(stderr,"Stereo delay memory mismatch rate=%.0f blockSize=%d scene=%d index=%d reference=%08x actual=%08x\n",sr,n,scene,i,std::bit_cast<uint32_t>(original.buffer[i]),std::bit_cast<uint32_t>(tested.buffer[i]));
            check(bufferOK);
        }
    }
    std::printf("%u bit-exact reference blocks passed\n",blocks);std::fflush(stdout);
    // Exact state at the Windows mismatch (44100 Hz, 63-frame blocks,
    // scene 1, block 259, frame 1). The integer delay address straddles
    // 2116 depending on evaluation precision. Use the original expression
    // on the actual compiler, not a Linux-derived fixed index.
    {
        batch3_dsp::Stereo original(44100.f);rack_stereo_dsp::Stereo tested(44100.f);
        for(auto* d:{&original,static_cast<batch3_dsp::Stereo*>(&tested)}){
            d->phi=std::bit_cast<float>(std::uint32_t(0x401c6ba3));
            d->fdel=793.968018f;d->mod=2058.20996f;d->bufpos=1326;
            d->fli=d->fld=d->fri=0.f;d->frd=-1.f;
            for(int i=0;i<4800;++i)d->buffer[i]=float(i)/8192.f;
        }
        l[0]=r[0]=0.f;
        run(original,l.data(),r.data(),a.data(),b.data(),1);
        run(tested,l.data(),r.data(),x.data(),y.data(),1);
        check(tested.finite()&&exact(a[0],x[0])&&exact(b[0],y[0]));
        check(b[0]==float((1326+2115)%4410)/8192.f||b[0]==float((1326+2116)%4410)/8192.f);
        std::printf("integer-boundary reference read index %d\n",int(b[0]*8192.f));
    }
    // Independent delay oracle: unmodulated original writes at cursor
    // before reading (cursor+delay)%4410, with inclusive write endpoint.
    // Test actual PCM at the endpoint without invoking the reference DSP.
    for(int delay:{0,1,4409,4410}){
        rack_stereo_dsp::Stereo d(48000.f);d.bufpos=4410;d.fdel=float(delay);
        d.fli=0.f;d.fld=-1.f;d.fri=1.f;d.frd=0.f;
        for(int j=0;j<4800;++j)d.buffer[j]=float(j)/8192.f;
        l[0]=.25f;r[0]=-.125f;
        run(d,l.data(),r.data(),a.data(),b.data(),1);
        check(d.finite()&&d.bufpos==4409&&d.buffer[4410]==.125f);
        check(a[0]==float(delay%4410)/8192.f&&b[0]==.125f);
    }
    // An overflow at the end of a block must not corrupt any delay word
    // or expose a partially rendered block; the next valid call stays latched.
    for(float modulation:{0.f,1.f})for(float sign:{-1.f,1.f}){
        rack_stereo_dsp::Stereo d(48000.f);d.setParameter(3,modulation);
        std::fill(l.begin(),l.end(),.125f);std::fill(r.begin(),r.end(),-.25f);
        l.back()=r.back()=sign*std::numeric_limits<float>::max();
        a.fill(7.f);b.fill(-7.f);const auto old=d;
        run(d,l.data(),r.data(),a.data(),b.data(),int(l.size()));
        check(!d.finite()&&d.bufpos==old.bufpos&&exact(d.phi,old.phi));
        for(int j=0;j<4800;++j)check(exact(d.buffer[j],old.buffer[j]));
        for(unsigned j=0;j<a.size();++j)check(a[j]==7.f&&b[j]==-7.f);
    }
    for(int mode=0;mode<5;++mode){
        rack_stereo_dsp::Stereo d(48000.f);d.setParameter(3,1.f);
        if(mode==0)d.phi=std::numeric_limits<float>::max();
        if(mode==1)d.dphi=std::numeric_limits<float>::max();
        if(mode==2)d.dphi=-.001f;
        if(mode==3)d.dphi=std::numeric_limits<float>::infinity();
        if(mode==4)d.mod=std::numeric_limits<float>::infinity();
        l[0]=r[0]=.125f;a[0]=b[0]=7.f;
        run(d,l.data(),r.data(),a.data(),b.data(),1);check(!d.finite()&&a[0]==7.f&&b[0]==7.f);
    }
    std::puts("4 independent delay-address cases, 4 late-overflow atomic rejection cases, 5 phase/parameter rejection cases PASS");
    unsigned faults=0;
    for(float sr:{44100.f,48000.f,96000.f})for(float sign:{-1.f,1.f})for(float modulation:{0.f,1.f}){
        rack_stereo_dsp::Stereo d(sr);d.setParameter(3,modulation);l[0]=r[0]=sign*std::numeric_limits<float>::max();
        run(d,l.data(),r.data(),a.data(),b.data(),1);check(!d.finite());for(float v:d.buffer)check(std::isfinite(v));
        l[0]=r[0]=.25f; a[0]=b[0]=7.f;run(d,l.data(),r.data(),a.data(),b.data(),1);check(a[0]==7.f&&b[0]==7.f&&!d.finite());
        d=rack_stereo_dsp::Stereo(sr);run(d,l.data(),r.data(),a.data(),b.data(),1);check(d.finite()&&std::isfinite(a[0])&&std::isfinite(b[0]));++faults;
    }
    std::printf("%u overflow/latch/reset cases passed\n",faults);std::fflush(stdout);
    unsigned indices=0;
    for(float sr:{44100.f,48000.f,96000.f})for(int mode=0;mode<5;++mode){
        rack_stereo_dsp::Stereo d(sr);d.setParameter(3,1.f);
        if(mode==0)d.bufpos=-1;if(mode==1)d.bufpos=4411;if(mode==2)d.phi=std::numeric_limits<float>::quiet_NaN();if(mode==3)d.fdel=std::numeric_limits<float>::quiet_NaN();if(mode==4)d.mod=5000.f,d.phi=1.5707963f;
        run(d,l.data(),r.data(),a.data(),b.data(),1);check(!d.finite());++indices;
    }
    std::printf("%u exact stereo blocks; %u overflow/latch/reset; %u invalid state probes\n",blocks,faults,indices);
}
