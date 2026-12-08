#include "RackKernel.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <numbers>
#include <span>
#include <vector>

using mda_rack::Fx;
using Stereo = std::array<std::vector<float>,2>;

static Stereo run(mda_rack::RackKernel& kernel,const Stereo& input)
{
    Stereo output{std::vector<float>(input[0].size(),NAN),std::vector<float>(input[0].size(),NAN)};
    constexpr std::array<unsigned,5> plan{31,128,63,512,17};
    for (unsigned at=0,block=0;at<output[0].size();++block) {
        const auto n=std::min<std::size_t>(plan[block%plan.size()],output[0].size()-at);
        const auto slice=[&](auto& ch){return std::span(ch).subspan(at,n);};
        if(!kernel.process(slice(input[0]),slice(input[1]),slice(output[0]),slice(output[1]))
           || !kernel.finite()) std::abort();
        at+=n;
    }
    for (const auto& channel:output)
        if (!std::ranges::all_of(channel,[](float x){return std::isfinite(x);})) std::abort();
    return output;
}

static bool beatbox(float rate)
{
    constexpr auto frames=4096u;
    constexpr auto thru=.37f, dynamic=.83f;
    mda_rack::RackKernel kernel(Fx::BeatBox);
    if (!kernel.prepare(rate)) std::abort();
    auto* box=kernel.beatBox();
    // Known constant, centred one-shot; no detector can advance past this
    // recorded length during the scene. The direct audio stays stereo.
    std::vector<float> hat(8192,.125f), silent(8192,0.f);
    if (!box->restoreKit({rate,7,hat,silent,silent,silent})
        || !kernel.set(9,dynamic) || !kernel.set(11,thru)) std::abort();
    Stereo input{std::vector<float>(frames),std::vector<float>(frames)};
    for (unsigned i=0;i<frames;++i) {
        input[0][i]=i<853?.23f:i<1987?-.13f:0.f;
        input[1][i]=i<379?-.07f:i<2099?.19f:-.09f;
    }
    const auto pcm=run(kernel,input);
    const double attackRetention=std::exp(-std::log(10.)*1000./rate);
    const double releaseRetention=std::exp(-std::log(10.)*6./rate);
    constexpr double hatGain=1.0001*.125;
    double envelope=0, maxError=0, maxBalance=0, muteDifference=0, maxFloatError=0;
    float referenceFloatEnvelope=0.f;
    const auto floatAttack=static_cast<float>(attackRetention);
    const auto floatRelease=static_cast<float>(releaseRetention);
    for (unsigned i=0;i<frames;++i) {
        const double total=double(input[0][i])+input[1][i];
        envelope=total>envelope ? std::lerp(total,envelope,attackRetention)
                               : envelope*releaseRetention;
        const double drum=hatGain*(1.+dynamic*(2.*envelope-1.));
        // The source algorithm stores and updates the envelope in binary32.
        // Compare that recurrence separately from the analytic double one.
        const float totalFloat=input[0][i]+input[1][i];
        referenceFloatEnvelope=totalFloat>referenceFloatEnvelope
            ? totalFloat-floatAttack*(totalFloat-referenceFloatEnvelope)
            : referenceFloatEnvelope*floatRelease;
        const float sourceDrum=(1.f+dynamic*(2.f*referenceFloatEnvelope-1.f))*(1.0001f*.125f);
        for(unsigned c=0;c<2;++c) {
            const double expected=thru*double(input[c][i])+drum;
            maxError=std::max(maxError,std::abs(expected-pcm[c][i]));
            maxFloatError=std::max(maxFloatError,std::abs(double(thru*input[c][i]+sourceDrum)-pcm[c][i]));
            muteDifference=std::max(muteDifference,std::abs(expected));
        }
        maxBalance=std::max(maxBalance,std::abs(double(pcm[0][i])-pcm[1][i]
                       -thru*(double(input[0][i])-input[1][i])));
    }
    const bool pass=maxFloatError<1.e-7&&maxBalance<1.e-7&&muteDifference>.1;
    std::printf("BeatBox rate=%.0f double_error=%.9g original_binary32_error=%.9g balance_error=%.9g mute_negative=%.9g %s\n",
        rate,maxError,maxFloatError,maxBalance,muteDifference,pass?"PASS":"FAIL");
    return pass;
}

static bool ringmod(float rate)
{
    constexpr unsigned frames=8192;
    constexpr auto tau=2*std::numbers::pi_v<double>;
    Stereo signal{std::vector<float>(frames),std::vector<float>(frames)};
    Stereo rightOnly=signal;
    for(unsigned i=0;i<frames;++i) {
        const double t=double(i)/rate;
        signal[0][i]=float(.29*std::sin(tau*621*t));
        signal[1][i]=rightOnly[1][i]=float(.24*std::sin(tau*359*t+.2));
    }
    mda_rack::RackKernel coupled(Fx::RingMod), independent(Fx::RingMod), uncoupled(Fx::RingMod);
    for(auto* kernel:{&coupled,&independent,&uncoupled})
        if(!kernel->prepare(rate)||!kernel->set(0,.104f)) std::abort();
    if(!coupled.set(2,.8f)||!independent.set(2,.8f)) std::abort();
    const auto actual=run(coupled,signal);
    const auto right=run(independent,rightOnly);
    const auto noFeedback=run(uncoupled,signal);
    double crossfeed=0, effect=0, maxLeft=0;
    for(unsigned i=0;i<frames;++i) {
        crossfeed=std::max(crossfeed,std::abs(double(actual[1][i])-right[1][i]));
        effect=std::max(effect,std::abs(double(actual[1][i])-noFeedback[1][i]));
        maxLeft=std::max(maxLeft,std::abs(double(right[0][i])));
    }
    const bool pass=crossfeed==0&&maxLeft==0&&effect>.01;
    std::printf("RingMod rate=%.0f crossfeed=%.9g left_zero=%.9g nofeedback_negative=%.9g %s\n",
        rate,crossfeed,maxLeft,effect,pass?"PASS":"FAIL");
    return pass;
}

int main()
{
    unsigned count=0;
    for(float rate:{44100.f,48000.f,88200.f,96000.f}) {
        count+=beatbox(rate);
        count+=ringmod(rate);
    }
    std::printf("Stereo and dynamics: %u/8 PASS\n",count);
    return count!=8;
}
