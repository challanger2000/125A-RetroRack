#include "../src/RackKernel.hpp"
#define batch4_dsp original_batch4_dsp
#include "../research/portable-pilot/Batch4DSP.hpp"
#undef batch4_dsp
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <span>
#include <vector>
namespace {
using Stereo=std::array<std::vector<float>,2>;
void check(bool b,const char* why){if(!b){std::fprintf(stderr,"%s\n",why);std::abort();}}
Stereo buffers(std::size_t n){return {std::vector<float>(n),std::vector<float>(n)};}
template<class D> Stereo render(float rate,std::span<const float> params,const Stereo& input,std::span<const unsigned> lengths){
    auto d=std::make_unique<D>(rate);
    for(unsigned i=0;i<params.size();++i)d->setParameter(int(i),params[i]);
    auto pcm=buffers(input[0].size());
    for(std::size_t at=0,block=0;at<input[0].size();++block){
        const auto n=std::min<std::size_t>(lengths[block%lengths.size()],input[0].size()-at);
        const float* in[]{input[0].data()+at,input[1].data()+at};
        float* out[]{pcm[0].data()+at,pcm[1].data()+at};
        std::fill_n(out[0],n,NAN);std::fill_n(out[1],n,NAN);
        d->processReplacing(in,out,int(n));
        for(unsigned c=0;c<2;++c)for(std::size_t i=0;i<n;++i)check(std::isfinite(out[c][i]),"PCM not written/finite");
        at+=n;
    }
    return pcm;
}
float peak(const Stereo& x){float p=0;for(auto& c:x)for(float v:c)p=std::max(p,std::abs(v));return p;}
template<class D> Stereo partition(float rate,std::span<const float> p,const Stereo& in){
    const std::array<unsigned,1> big{8192};
    const auto canonical=render<D>(rate,p,in,big);
    for(auto block:{1u,63u,128u,512u,2048u}){
        const std::array<unsigned,1> plan{block};
        check(render<D>(rate,p,in,plan)==canonical,"constant partition changed audio");
    }
    const std::array<unsigned,7> mixed{7,31,513,128,1,4096,63};
    check(render<D>(rate,p,in,mixed)==canonical,"mixed partition changed audio");
    return canonical;
}
}
int main(){
    unsigned scenes=0;
    for(float rate:{44100.f,48000.f,88200.f,96000.f}){
        auto dc=buffers(20000);std::fill(dc[0].begin(),dc[0].end(),.125f);std::fill(dc[1].begin(),dc[1].end(),-.1875f);
        const std::array<unsigned,1> whole{20000};
        for(float control:{0.f,.1f,.5f,.9f,1.f}){
            const std::array<float,6> p{.8f,.5f,control,.9f,.58f,.5f};
            const auto ref=render<original_batch4_dsp::Degrade>(rate,p,dc,whole);
            const auto actual=partition<rack_degrade_dsp::Degrade>(rate,p,dc);
            check(actual==ref&&peak(actual)>0.f,"Degrade continuous original mismatch or silence");
            const auto onset=std::find_if(actual[0].begin(),actual[0].end(),[](float v){return v!=0.f;});
            const unsigned period=unsigned(std::exp(18.f*std::abs(control-.5f)));
            check(std::size_t(onset-actual[0].begin())+1==period,"Degrade quantizer onset");
            ++scenes;
        }
        auto pulses=buffers(1024);
        for(unsigned i=0;i<1024;++i){const bool trig=!i||i==768;pulses[0][i]=trig?.2f:-.2f;pulses[1][i]=trig?.1f:-.1f;}
        for(float q:{0.f,1.f}){
            const std::array<float,7> p{1.f,1.f,.5f,0.f,0.f,1.f,q};
            const std::array<unsigned,1> plan{1024};
            const auto ref=render<batch5_dsp::RePsycho>(rate,p,pulses,plan);
            const auto actual=partition<rack_repsycho_dsp::RePsycho>(rate,p,pulses);
            check(actual==ref&&actual[0][768]==(q?-.2f:-.15f),"RePsycho original retrigger fade");
            ++scenes;
        }
        auto signal=buffers(unsigned(rate));
        for(std::size_t i=0;i<signal[0].size();++i){signal[0][i]=.2f*std::sin(float(i)*.061f)+.06f*std::sin(float(i)*.19f);signal[1][i]=.15f*std::sin(float(i)*.083f+.2f);}
        const std::array<unsigned,1> plan{unsigned(rate)};
        for(float mod:{0.f,.8f}){
            const std::array<float,7> p{.5f,.7f,.4f,mod,.5f,.33f,.5f};
            const auto ref=render<batch4_dsp::DubDelay>(rate,p,signal,plan);
            const auto actual=partition<rack_dub_delay_dsp::DubDelay>(rate,p,signal);
            check(actual==ref&&peak(actual)>0.f,"DubDelay continuous original mismatch");++scenes;
        }
        for(float speed:{0.f,.33f,.66f}){
            const std::array<float,9> p{speed,.5f,.6f,.7f,.6f,.7f,.48f,.5f,.5f};
            const auto actual=partition<rack_checked_buffer_dsp::Leslie>(rate,p,signal);
            check(peak(actual)>.01f,"Leslie silent");++scenes;
        }
    }
    check(scenes==48,"scene count");
    std::printf("CODEX_CONTINUOUS_DSP scenes=%u exact partitions per scene=6; original single-call controls and onset PASS\n",scenes);
}
