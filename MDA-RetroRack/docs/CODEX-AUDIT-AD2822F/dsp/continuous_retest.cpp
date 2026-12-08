#include "RackKernel.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <numbers>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

using mda_rack::Fx;
using Stereo = std::array<std::vector<float>,2>;

struct Edit { unsigned sample, lane; float value; };

struct Scene {
    Fx type;
    const char* name;
    Stereo signal;
    std::vector<Edit> edits;
    unsigned requiredRetest;
    float expected = 0.f;
};

static Stereo signal(unsigned frames)
{
    return {std::vector<float>(frames),std::vector<float>(frames)};
}

static Stereo render(const Scene& scene, float rate, std::span<const unsigned> blocks)
{
    mda_rack::RackKernel kernel(scene.type);
    if (!kernel.prepare(rate)) throw std::runtime_error("DSP preparation");
    Stereo output = signal(scene.signal[0].size());
    unsigned at = 0, block = 0, edit = 0;
    while (at < output[0].size()) {
        const auto n = std::min<std::size_t>(blocks[block++ % blocks.size()],output[0].size()-at);
        const auto end = at + static_cast<unsigned>(n);
        while (at < end) {
            for (;edit < scene.edits.size() && scene.edits[edit].sample == at;++edit) {
                if (!kernel.set(scene.edits[edit].lane,scene.edits[edit].value))
                    throw std::runtime_error("DSP edit");
            }
            const auto next = edit < scene.edits.size() ? std::min(end,scene.edits[edit].sample) : end;
            const auto sub = [=](auto& samples) { return std::span(samples).subspan(at,next-at); };
            std::ranges::fill(sub(output[0]),NAN);
            std::ranges::fill(sub(output[1]),NAN);
            if (!kernel.process(sub(scene.signal[0]),sub(scene.signal[1]),sub(output[0]),sub(output[1])) ||
                !kernel.finite())
                throw std::runtime_error("DSP render");
            at = next;
        }
    }
    for (const auto& channel:output)
        if (!std::ranges::all_of(channel,[](float x){return std::isfinite(x);}))
            throw std::runtime_error("nonfinite or unwritten output");
    return output;
}

struct Error { unsigned unequal{}; double peak{}, rms{}, referencePeak{}, gotPeak{}; };

static Error compare(const Stereo& reference,const Stereo& candidate)
{
    Error result;
    for (unsigned c=0;c<reference.size();++c) {
        for (unsigned i=0;i<reference[c].size();++i) {
            const double a=reference[c][i], b=candidate[c][i];
            const auto difference=std::abs(a-b);
            result.unequal += a!=b;
            result.peak = std::max(result.peak,difference);
            result.rms += difference*difference;
            result.referencePeak = std::max(result.referencePeak,std::abs(a));
            result.gotPeak = std::max(result.gotPeak,std::abs(b));
        }
    }
    result.rms = std::sqrt(result.rms/(2*reference[0].size()));
    return result;
}

static std::vector<Scene> scenes(unsigned rate)
{
    constexpr auto tau = 2*std::numbers::pi_v<double>;
    std::vector<Scene> list;
    for (float knob:{.1f,.9f}) {
        auto waves = signal(rate);
        for (unsigned i=0;i<rate;++i) {
            const auto time = double(i)/rate;
            waves[0][i]=float(.5*std::sin(tau*53*time));
            waves[1][i]=float(.35*std::sin(tau*73*time+.5));
        }
        list.push_back({Fx::Degrade,knob>.5f ? "Degrade-average":"Degrade-hold",
                        std::move(waves),{{0,2,knob}},0});
    }
    for (bool high:{false,true}) {
        auto waves = signal(28000);
        for (unsigned i=0;i<waves[0].size();++i) {
            const bool pulse = i==0 || i==768 || i==23500;
            waves[0][i]=pulse ? .2f : -.2f;
            waves[1][i]=pulse ? .1f : -.1f;
        }
        list.push_back({Fx::RePsycho,high ? "RePsycho-HQ" : "RePsycho-LQ",
            std::move(waves),{{0,3,0.f},{0,4,0.f},{0,6,high?1.f:0.f}},
            768,high?-.2f:-.15f});
        list.back().signal[0][23500] = .2f;
    }
    for (Fx type:{Fx::Leslie,Fx::DubDelay}) {
        auto waves=signal(2*rate);
        for (unsigned i=0;i<waves[0].size();++i) {
            const double time = double(i)/rate;
            if (i<rate || i>rate+4096) {
                waves[0][i]=float(.22*std::sin(tau*431*time)+.07*std::sin(tau*1811*time));
                waves[1][i]=float(.15*std::sin(tau*673*time+.2));
            }
        }
        if (type==Fx::Leslie)
            list.push_back({type,"Leslie-rotor",std::move(waves),
                            {{0,4,.9f},{0,0,.33f},{10003,0,.66f},{25411,8,.93f},{43800,0,.01f}},0});
        else
            list.push_back({type,"DubDelay-mod",std::move(waves),
                            {{0,3,.8f},{0,0,.25f},{0,5,.65f},{12953,4,.8f},{33257,1,.75f}},0});
    }
    return list;
}

int main()
{
    constexpr std::array<unsigned,1> referencePlan{2048};
    constexpr std::array<unsigned,1> ordinaryPlan{512};
    constexpr std::array irregular{512u,256u,57u,33u,7u,128u,2048u,40u};
    unsigned failed=0,all=0;
    for (auto rate:{44100u,48000u,88200u,96000u}) {
        for (const auto& scene:scenes(rate)) {
            const auto reference=render(scene,float(rate),referencePlan);
            const auto repeat=render(scene,float(rate),referencePlan);
            if (reference!=repeat) return 2;
            if (scene.requiredRetest&&reference[0][scene.requiredRetest]!=scene.expected) return 3;
            for (auto plan:{std::span<const unsigned>(ordinaryPlan),std::span<const unsigned>(irregular)}) {
                const auto alternative=render(scene,float(rate),plan);
                const auto error=compare(reference,alternative);
                const bool valid=error.unequal==0 && error.referencePeak>.02 &&
                    (scene.type!=Fx::RePsycho || alternative[0][23500]==0.f);
                ++all;
                failed+=!valid;
                std::printf("%s rate=%u first_block=%u pattern_len=%zu mismatch=%u peak_delta=%.9g rms_delta=%.9g output_peaks=%.9g/%.9g %s\n",
                    scene.name,rate,plan.front(),plan.size(),error.unequal,error.peak,error.rms,error.referencePeak,error.gotPeak,valid?"PASS":"FAIL");
            }
        }
    }
    std::printf("continuous DSP %u/%u exact and audibly ranged; %u FAIL\n",all-failed,all,failed);
    return failed?1:0;
}
