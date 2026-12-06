#include "RackKernel.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <span>

using Stereo = std::array<std::array<float, 4096>, 2>;

static Stereo render(float rate, float rateControl, unsigned block)
{
    auto effect = std::make_unique<mda_rack::RackKernel>(mda_rack::Fx::Degrade);
    if (!effect->prepare(rate) || !effect->set(2,rateControl)) std::abort();
    Stereo input, output{};
    input[0].fill(.125f);
    input[1].fill(-.1875f);
    for (unsigned first = 0; first < input[0].size(); first += block) {
        const auto count = std::min<std::size_t>(block, input[0].size()-first);
        const auto slice = [=](auto& channel) { return std::span(channel).subspan(first,count); };
        if (!effect->process(slice(input[0]),slice(input[1]),slice(output[0]),slice(output[1]))
            || !effect->finite()) std::abort();
    }
    return output;
}
static float peak(const Stereo& stereo)
{
    float maximum = 0.f;
    for (const auto& channel : stereo)
        for (auto sample : channel) maximum=std::max(maximum,std::abs(sample));
    return maximum;
}
int main()
{
    unsigned reproduced = 0;
    for (float rate : {44100.f,48000.f,88200.f,96000.f}) {
        for (float control : {.1f,.9f}) {
            const auto dt = static_cast<unsigned>(std::exp(18.f*std::abs(control-.5f)));
            const auto small = render(rate,control,512);
            const auto large = render(rate,control,2048);
            const auto equivalent = render(rate,control,2048);
            const auto fast = render(rate,.5f,512);
            const auto first = std::find_if(large[0].begin(),large[0].end(),[](float x){return x!=0.f;});
            if (peak(small) != 0.f || peak(large) < .05f || peak(fast) < .05f
                || large!=equivalent || dt!=std::size_t(first-large[0].begin())+1) return 1;
            ++reproduced;
            std::printf("rate=%.0f normalized=%.2f period=%u first_nonzero=%zu peak512=%.9g peak2048=%.9g fast512=%.9g\n",rate,control,dt,std::size_t(first-large[0].begin()),peak(small),peak(large),peak(fast));
        }
    }
    std::printf("Degrade %u complete audio-loss scenes with 512-sample blocks; audibly ranged positive and repeat controls PASS\n",reproduced);
    return reproduced!=8;
}
