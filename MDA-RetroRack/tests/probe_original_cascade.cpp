#include "../research/portable-pilot/OriginalBatch4.hpp"
#include "../research/portable-pilot/OriginalBatch7.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <vector>
// Match the native timing input, sample count and constructor defaults.
// A leading element keeps the original pre-decrement pointers in bounds.
template<class D> void measure(const char* name){
    for(float rate:{44100.f,48000.f,96000.f})for(int frames:{64,128,512}){
        std::vector<std::unique_ptr<D>> rack;
        for(unsigned i=0;i<12;++i)rack.push_back(std::make_unique<D>(rate));
        std::array<double,12> peaks{};
        std::array<float,513> l{},r{},a{},b{};
        for(unsigned block=0;block<564;++block){
            // Native fixture has 64 warmups and 500 measured calls.
            for(int i=1;i<=frames;++i){
                const double t=double(block*frames+i-1)/rate;
                l[i]=float(.1*std::sin(6.283185307179586*437*t));
                r[i]=float(.08*std::sin(6.283185307179586*683*t));
            }
            for(unsigned stage=0;stage<rack.size();++stage){
                float* in[]{l.data()+1,r.data()+1};float* out[]{a.data()+1,b.data()+1};
                rack[stage]->processReplacing(in,out,frames);
                for(int i=1;i<=frames;++i){
                    if(!std::isfinite(a[i])||!std::isfinite(b[i]))std::abort();
                    peaks[stage]=std::max({peaks[stage],std::abs(double(a[i])),std::abs(double(b[i]))});
                }
                l.swap(a);r.swap(b);
            }
        }
        std::printf("%s rate=%.0f frames=%d",name,rate,frames);
        for(unsigned stage:{1u,2u,4u,8u,12u})std::printf(" peak%u=%.9g",stage,peaks[stage-1]);
        std::printf("\n");
    }
}
int main(){measure<original_batch4::Delay>("Original Delay");measure<original_batch7::Leslie>("Original Leslie");}
