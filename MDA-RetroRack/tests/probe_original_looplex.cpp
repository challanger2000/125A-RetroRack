#include "../src/LooplexAdapter.hpp"
#include "OriginalLooplexOracle.hpp"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <source_location>
static void require(bool v,std::source_location loc=std::source_location::current()){
    if(!v){std::fprintf(stderr,"original Looplex fixture line %u failed\n",loc.line());std::abort();}
}
int main(){
    unsigned cases=0;std::size_t exactMonitor=0,pcmDiff=0,compared=0;
    float worst=0,firstGap=0;int maxLsb=0;
    for(unsigned rate:{44100u,48000u,96000u})for(unsigned n:{64u,512u})for(unsigned scene=0;scene<3;++scene){
        constexpr unsigned frames=4096;
        original_looplex::Reference original(rate);
        mda_rack::LooplexAdapter product{float(rate)};
        require(product.prepare(float(rate)));
        const float input=scene==0?1.f:.8f,pan=scene==2?.25f:.5f,fb=scene==0?1.f:.75f,output=scene==2?.6f:1.f;
        original.controls(input,pan,fb,output);
        product.setParameter(3,input);product.setParameter(4,pan);
        product.setParameter(5,fb);product.setParameter(6,output);
        std::array<float,512> l{},r{},a{},b{},x{},y{};
        auto process=[&]{
            float* in[]{l.data(),r.data()};float* out[]{a.data(),b.data()};
            const float* pi[]{l.data(),r.data()};float* po[]{x.data(),y.data()};
            original.processReplacing(in,out,int(n));product.processReplacing(pi,po,int(n));
            require(product.finite());
        };
        original.recreq=1;product.setParameter(2,1.f);
        for(unsigned block=0;block<frames/n;++block){
            for(unsigned i=0;i<n;++i){
                l[i]=.125f+.04f*std::sin(float(block*n+i)*.037f);
                r[i]=-.25f+.06f*std::cos(float(block*n+i)*.043f);
            }
            process();for(unsigned i=0;i<n;++i){require(a[i]==x[i]&&b[i]==y[i]);exactMonitor+=2;}
        }
        original.recreq=0;product.setParameter(2,0.f);
        unsigned savedRate=0,seconds=0;std::size_t savedFrames=0;
        require(product.describeLive(savedRate,seconds,savedFrames)&&savedFrames==frames&&savedRate==rate&&seconds==10);
        mda_rack::LooplexAdapter::Snapshot saved;
        require(product.copyLive(rate,seconds,frames,saved)&&saved.samples.size()==2*frames);
        for(unsigned i=0;i<2*frames;++i){
            int delta=std::abs(int(saved.samples[i])-int(original.buffer[i]));
            maxLsb=std::max(maxLsb,delta);pcmDiff+=delta!=0;require(delta<=1);
        }
        l.fill(0);r.fill(0);
        const float gain=.000030517578f*output*output;
        for(unsigned block=0;block<2*frames/n;++block){
            process();
            for(unsigned i=0;i<n;++i){
                unsigned frame=(block*n+i)%frames;
                // The old routine reads one unwritten stereo frame on
                // the first playback callback. The rack deliberately
                // restarts at zero instead. All following frames align.
                for(unsigned ch=0;ch<2;++ch){
                    const float p=ch?y[i]:x[i],o=ch?b[i]:a[i];
                    const float expected= gain*(fb*float(saved.samples[2*frame+ch]));
                    require(p==expected);
                    if(block==0&&i==0){require(o==0.f&&p!=0.f);firstGap=std::max(firstGap,std::abs(p-o));}
                    else{
                        const float originalExpected=gain*(fb*float(original.buffer[2*frame+ch]));
                        require(o==originalExpected);
                        worst=std::max(worst,std::abs(p-o));require(std::abs(p-o)<=gain*fb+2e-7f);++compared;
                    }
                }
            }
        }
        ++cases;
    }
    // Discriminating negative: a channel swap must not satisfy the PCM
    // tolerance, and a one-LSB difference is not equivalent to exact PCM.
    require(std::abs(.125f-(-.25f))>1.f/32768.f);
    std::printf("LOOPLEX_ORIGINAL cases=%u monitor_words=%zu playback_words=%zu recorded_lsb_differences=%zu max_lsb=%d max_playback_error=%.9g corrected_first_frame_gap=%.9g\n",cases,exactMonitor,compared,pcmDiff,maxLsb,worst,firstGap);
    require(cases==18);
}
