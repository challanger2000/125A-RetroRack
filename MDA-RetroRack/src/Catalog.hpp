#pragma once
#include "RackKernel.hpp"
#include <string_view>

namespace mda_rack {
struct Effect {
    Fx type;
    std::string_view name;
    std::array<std::string_view,13> parameters;
};

inline constexpr Effect effects[]={
    {Fx::Overdrive,"Overdrive",{"Drive","Muffle","Output"}},
    {Fx::RingMod,"RingMod",{"Freq","Fine","Feedback"}},
    {Fx::Envelope,"Envelope",{"Output","Attack","Release","Gain"}},
    {Fx::Transient,"Transient",{"Attack","Release","Output","Filter","Att Hold","Rel Hold"}},
    {Fx::Image,"Image",{"Mode","S Width","S Pan","M Level","M Pan","Output"}},
    {Fx::Limiter,"Limiter",{"Thresh","Output","Release","Attack","Knee"}},
    {Fx::DeEss,"DeEsser",{"Thresh","Freq","HF Drive"}},
    {Fx::RoundPan,"Round Pan",{"Pan","Auto"}},
    {Fx::Bandisto,"Bandisto",{"Listen","L <> M","M <> H","L Dist","M Dist","H Dist","L Out","M Out","H Out","Mode"}},
    {Fx::Loudness,"Loudness",{"Loudness","Output","Link"}},
    {Fx::SubSynth,"SubSynth",{"Type","Level","Tune","Dry Mix","Thresh","Release"}},
    {Fx::Stereo,"Stereo",{"Width","Delay","Balance","Mod","Rate"}},
    {Fx::Splitter,"Splitter",{"Mode","Freq","Freq Mode","Level","Level Mode","Envelope","Output"}},
    {Fx::Delay,"Delay",{"L Delay","R Delay","Feedback","Fb Tone","FX Mix","Output"}},
    {Fx::ThruZero,"Thru-Zero",{"Rate","Depth","Mix","Feedback","DepthMod"}},
    {Fx::DubDelay,"DubDelay",{"Delay","Feedback","Fb Tone","LFO Dep.","LFO Rate","FX Mix","Output"}},
    {Fx::MultiBand,"MultiBand",{"Listen","L <> M","M <> H","L Comp","M Comp","H Comp","L Out","M Out","H Out","Attack","Release","Stereo Width","Process"}},
    {Fx::Ambience,"Ambience",{"Size","HF Damp","Mix","Output"}},
    {Fx::RePsycho,"RePsycho!",{"Tune","Fine","Decay","Thresh","Hold","Mix","High Quality"}},
    {Fx::Detune,"Detune",{"Detune","Mix","Output","Latency"}},
    {Fx::Tracker,"Tracker",{"Mode","Dynamics","Mix","Glide","Trnspose","Maximum","Trigger","Output"}},
    {Fx::Vocoder,"Vocoder",{"Mod In","Output","Hi Thru","Hi Band","Envelope","Filter Q","Mid Freq","Quality"}},
    {Fx::Combo,"Combo",{"Model","Drive","Bias","Output","Process","HPF Freq","HPF Reso"}},
    {Fx::Leslie,"Leslie",{"Speed Mode","Lo Width","Lo Throb","Hi Width","Hi Depth","Hi Throb","X-Over","Output","Speed"}},
    {Fx::Shepard,"Shepard",{"Mode","Rate","Output"}},
    {Fx::Dither,"Dither",{"Word Len","Dither","Dith Amp","DC Trim","Zoom"}},
    {Fx::VocInput,"VocInput",{"Tracking","Pitch","Breath","S Thresh","Max Freq"}},
    {Fx::TalkBox,"TalkBox",{"Wet","Dry","Carrier","Quality"}},
    {Fx::TestTone,"TestTone",{"Mode","Level","Channel","F1","F2","Sweep","Thru","0dB ="}},
    {Fx::Degrade,"Degrade",{"Headroom","Quant","Rate","PostFilt","Non-Lin","Output"}},
    {Fx::BeatBox,"BeatBox",{"Hat Thr","Hat Rate","Hat Mix","Kik Thr","Kik Trig","Kik Mix","Snr Thr","Snr Trig","Snr Mix","Dynamics","Record","Thru Mix"}},
    {Fx::SpecMeter,"SpecMeter",{}},
    {Fx::Looplex,"Looplex",{"Max Delay","Reset","Record","In Mix","In Pan","Feedback","Out Mix"}},
    {Fx::Dynamics,"Dynamics",{"Thresh","Ratio","Output","Attack","Release","Limiter","Gate Thr","Gate Att","Gate Rel","Mix"}},
    {Fx::RezFilter,"RezFilter",{"Freq","Res","Output","Env->VCF","Attack","Release","LFO->VCF","LFO Rate","Trigger","Max Freq"}}
};

inline const Effect* describe(Fx type) noexcept {
    const auto index=static_cast<std::size_t>(type);
    return index<std::size(effects)&&effects[index].type==type? &effects[index]:nullptr;
}
}
