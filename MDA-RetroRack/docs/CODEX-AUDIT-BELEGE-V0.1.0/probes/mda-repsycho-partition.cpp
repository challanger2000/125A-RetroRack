#include "RackKernel.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <span>

using Stereo = std::array<std::array<float, 1024>, 2>;

static Stereo render(float rate, bool highQuality, bool splitAtTrigger, bool retrigger)
{
    auto effect = std::make_unique<mda_rack::RackKernel>(mda_rack::Fx::RePsycho);
    if (!effect->prepare(rate) || !effect->set(3, 0.f) || !effect->set(4, 0.f)
        || !effect->set(6, highQuality ? 1.f : 0.f))
        std::abort();

    Stereo input, output{};
    input[0].fill(-.2f);
    input[1].fill(-.1f);
    input[0][0] = .2f;
    input[1][0] = .1f;
    if (retrigger) {
        input[0][768] = .2f;
        input[1][768] = .1f;
    }
    const auto block = [&](int start, int count) {
        const auto slice = [=](auto& channel) { return std::span(channel).subspan(start, count); };
        if (!effect->process(slice(input[0]), slice(input[1]), slice(output[0]), slice(output[1]))
            || !effect->finite())
            std::abort();
    };
    block(0,512);
    if (splitAtTrigger) {
        block(512,256);
        block(768,256);
    } else {
        block(512,512);
    }
    return output;
}

int main()
{
    unsigned divergences = 0;
    for (float rate : {44100.f, 48000.f, 88200.f, 96000.f}) {
        for (bool high : {false,true}) {
            if (render(rate,high,false,false) != render(rate,high,true,false)) return 1;
            const auto across = render(rate,high,false,true);
            if (across != render(rate,high,false,true)) return 2;
            const auto boundary = render(rate,high,true,true);
            unsigned unequal = 0;
            float peak = 0.f;
            for (std::size_t channel = 0; channel < 2; ++channel) {
                for (std::size_t i = 0; i < across[channel].size(); ++i) {
                    const auto diff = std::abs(across[channel][i] - boundary[channel][i]);
                    unequal += diff != 0.f;
                    peak = std::max(peak,diff);
                    if (diff && (i < 768 || i >= 848)) return 3;
                }
            }
            const auto expected = high ? -.2f : -.15f;
            if (across[0][768] != expected || boundary[0][768] != 0.f || unequal != 160) return 4;
            ++divergences;
            std::printf("rate=%.0f hq=%d unequal=%u peak=%.9g frame768=%.9g/%.9g\n",rate,high,unequal,peak,across[0][768],boundary[0][768]);
        }
    }
    std::printf("RePsycho %u divergent scenes, same-partition and no-retrigger controls exact\n",divergences);
    return divergences!=8;
}
