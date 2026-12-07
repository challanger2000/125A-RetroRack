// Portable cross-family routing coverage; not a public VST3 or DSP-fidelity oracle.
#include "../src/Catalog.hpp"
#include "../src/RackPilot.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <memory>
#include <source_location>
#include <string_view>
using namespace mda_rack;
constexpr size_t capacity=1024;
using Audio=std::array<std::array<float,capacity>,2>;
static size_t firstFx,secondFx,step;
static float currentRate;
static void check(bool b,std::source_location loc=std::source_location::current()){
    if(!b){std::fprintf(stderr,"PAIRWISE_FAIL rate=%.0f first=%zu second=%zu step=%zu line=%u\n",currentRate,firstFx,secondFx,step,loc.line());std::abort();}
}
static bool exact(const Audio& a,const Audio& b,size_t n){
    for(size_t c=0;c<2;++c)for(size_t i=0;i<n;++i)
        if(std::bit_cast<uint32_t>(a[c][i])!=std::bit_cast<uint32_t>(b[c][i]))return false;
    return true;
}
static bool finite(const Audio& a,size_t n){
    for(const auto& ch:a)for(size_t i=0;i<n;++i)if(!std::isfinite(ch[i]))return false;
    return true;
}
int main(int argc,char** argv){
    static_assert(std::size(effects)==35);
    const bool negative=argc==2&&std::string_view(argv[1])=="--omit-ringmod";
    constexpr std::array<size_t,12> sizes{127,512,31,1024,63,512,127,1024,1,512,31,1024};
    constexpr std::array<float,4> rates{44100.f,48000.f,88200.f,96000.f};
    size_t pairs=0,blocks=0,words=0,changes=0,bothDry=0,edited=0;
    for(float rate:rates)for(size_t i=0;i<std::size(effects);++i)for(size_t j=i+1;j<std::size(effects);++j){
        if(negative&&!(rate==44100.f&&effects[i].type==Fx::RingMod&&effects[j].type==Fx::SpecMeter))continue;
        currentRate=rate;firstFx=i;secondFx=j;step=0;
        auto rack=std::make_unique<Rack>();check(rack->prepare(rate));
        const std::array<Id,2> ids{rack->add(effects[i].type),rack->add(effects[j].type)};
        check(ids[0]&&ids[1]&&ids[0]!=ids[1]&&rack->size()==2);
        std::array<std::unique_ptr<RackKernel>,2> direct{
            std::make_unique<RackKernel>(effects[i].type),std::make_unique<RackKernel>(effects[j].type)};
        for(auto& d:direct)check(d->prepare(rate));
        Audio input{},output{},a{},b{};
        size_t elapsed=0;
        for(size_t k=0;k<sizes.size();++k){
            step=k;const size_t n=sizes[k];
            const bool reverse=(k%2)!=0;
            const std::array<size_t,2> order{reverse?1u:0u,reverse?0u:1u};
            check(rack->move(ids[order[0]],0)&&rack->at(0)==ids[order[0]]&&rack->at(1)==ids[order[1]]);
            const std::array<bool,2> skip{k==2||k==4,k==3||k==4};
            for(size_t d=0;d<2;++d)check(rack->bypass(ids[d],skip[d]));
            if(k==6)for(size_t d=0;d<2;++d)if(direct[d]->count()){
                const float v=direct[d]->p[0]>.95f?direct[d]->p[0]-.025f:direct[d]->p[0]+.025f;
                check(rack->set(ids[d],0,v)&&direct[d]->set(0,v));++edited;
            }
            if(k==8){rack->reset();for(auto& d:direct)d->reset();}
            for(size_t s=0;s<n;++s){
                const float t=float(elapsed+s);
                input[0][s]=k>=10?0.f:.16f*std::sin(t*.037f)+.05f*std::cos(t*.091f);
                input[1][s]=k>=10?0.f:.10f*std::cos(t*.023f)-.025f*std::sin(t*.071f);
            }
            if(k==0||k==8){input[0][0]=.27f;input[1][0]=-.13f;}
            elapsed+=n;
            a=input;Audio* from=&a;Audio* to=&b;
            // Direct kernels with disjoint stereo buffers and independent order/bypass.
            // No call to Rack::render/restore is used to derive this reference.
            for(size_t d:order)if(!skip[d]){
                if(negative&&effects[i].type==Fx::RingMod&&effects[j].type==Fx::SpecMeter&&d==0)continue;
                for(auto& ch:*to)ch.fill(std::numeric_limits<float>::quiet_NaN());
                check(direct[d]->process(std::span((*from)[0]).first(n),std::span((*from)[1]).first(n),
                                         std::span((*to)[0]).first(n),std::span((*to)[1]).first(n)));
                check(direct[d]->finite()&&finite(*to,n));
                changes+=!exact(*from,*to,n);
                std::swap(from,to);
            }
            if(k%2){
                output=input;
                check(rack->render(std::span(output[0]).first(n),std::span(output[1]).first(n),
                                   std::span(output[0]).first(n),std::span(output[1]).first(n))==Render::ok);
            }else{
                for(auto& ch:output)ch.fill(std::numeric_limits<float>::quiet_NaN());
                check(rack->render(std::span(input[0]).first(n),std::span(input[1]).first(n),
                                   std::span(output[0]).first(n),std::span(output[1]).first(n))==Render::ok);
            }
            check(exact(output,*from,n)&&finite(output,n));
            if(skip[0]&&skip[1]){check(exact(output,input,n));++bothDry;}
            ++blocks;words+=2*n;
        }
        ++pairs;
    }
    // In negative mode only the actual PCM assertion may signal detection.
    if(negative){std::fputs("NEGATIVE NOT DETECTED\n",stderr);return 0;}
    check(pairs==2380&&blocks==28560&&bothDry==pairs&&changes>0&&edited>0);
    std::printf("PAIRWISE %zu pair-rate scenarios, %zu stereo blocks, %zu exact PCM words, %zu changed stages, %zu both-bypassed blocks, %zu live setters PASS\n",
                pairs,blocks,words,changes,bothDry,edited);
}
