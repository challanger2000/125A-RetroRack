#pragma once
#include <numbers>
#include "ComboStereoOracle.hpp"
#include "../research/portable-pilot/Batch6DSP.hpp"
#include "../research/portable-pilot/Batch3DSP.hpp"
#include <algorithm>
// Derived from immutable independent Codex counterexamples, corrected expected outcomes.
namespace codex_transport {


struct Render {
    std::array<float, 128> left{}, right{}, outLeft{}, outRight{};
    float* inputs[2] = {left.data(), right.data()};
    float* outputs[2] = {outLeft.data(), outRight.data()};
    AudioBusBuffers from{}, to{};
    ProcessData data{};

    explicit Render(ProcessContext* context, IParameterChanges* edits = nullptr) {
        left.fill(.25f);
        right.fill(-.5f);
        outLeft.fill(321.f);
        outRight.fill(321.f);
        from.numChannels = to.numChannels = 2;
        from.channelBuffers32 = inputs;
        to.channelBuffers32 = outputs;
        data.numSamples = int32(left.size());
        data.numInputs = data.numOutputs = 1;
        data.inputs = &from;
        data.outputs = &to;
        data.processContext = context;
        data.inputParameterChanges = edits;
    }

    bool gain(double expected) const {
        for (std::size_t i = 0; i < left.size(); ++i)
            if (!std::isfinite(outLeft[i]) || !std::isfinite(outRight[i])
                || std::abs(outLeft[i] - .25 * expected) > 2.e-6
                || std::abs(outRight[i] + .5 * expected) > 2.e-6)
                return false;
        return true;
    }
};

enum class Transition { samePlaying, missingFlush, missingAudio, rejectedStop, explicitStop, lifecycleStop };

bool transportCase(const char* module, double rate, Transition transition) {
    Host host(module);
    require(host.recall(project(.5f, .5f)), "original unity gain project");
    host.start(rate);
    ProcessContext playing{};
    playing.sampleRate = rate;
    playing.state = ProcessContext::kPlaying;
    Render initial(&playing);
    require(host.audio->process(initial.data) == kResultOk && initial.gain(1.), "playing unity PCM");
    require(host.controller->setParamNormalized(host.lane, .25) == kResultOk
            && host.state().data == project(.5f, .5f).data,
            "playing controller write must remain cache-only before transition");

    ProcessContext stopped{};
    stopped.sampleRate = rate;
    const char* name = nullptr;
    Queue q;
    q.id = host.second;
    q.points = {{0, .5}};
    Changes edits;
    edits.queues = {&q};
    ProcessData flush{};
    flush.inputParameterChanges = &edits;
    bool expectProcessorEdit = false;
    switch (transition) {
        case Transition::samePlaying:
            name = "explicit-playing-flush";
            flush.processContext = &playing;
            require(host.audio->process(flush) == kResultOk, "valid playing flush accepted");
            break;
        case Transition::missingFlush:
            name = "optional-contextless-flush";
            require(host.audio->process(flush) == kResultOk, "valid contextless flush accepted");
            break;
        case Transition::missingAudio: {
            name = "optional-contextless-audio";
            Render audio(nullptr);
            require(host.audio->process(audio.data) == kResultOk && audio.gain(1.), "valid contextless audio accepted");
            break;
        }
        case Transition::rejectedStop: {
            name = "rejected-queue-with-stop-context";
            q.points = {{128, .75}};
            Render rejected(&stopped, &edits);
            require(host.audio->process(rejected.data) == kResultFalse && rejected.outLeft[0] == 321.f
                    && rejected.outRight[0] == 321.f,
                    "malformed queue rejected without remapping output");
            break;
        }
        case Transition::explicitStop:
            name = "valid-stopped-context";
            flush.processContext = &stopped;
            require(host.audio->process(flush) == kResultOk, "valid stopped flush accepted");
            expectProcessorEdit = true;
            break;
        case Transition::lifecycleStop:
            name = "setProcessing(false)";
            require(host.audio->setProcessing(false) == kResultOk, "lifecycle stop accepted");
            expectProcessorEdit = true;
            break;
    }
    require(host.controller->setParamNormalized(host.lane, .75) == kResultOk,
            "controller must accept later scalar update");
    const auto saved = host.state();
    const bool unityState = saved.data == project(.5f, .5f).data;
    const bool changedState = saved.data == project(.75f, .5f).data;
    require(unityState || changedState, "unrelated state changes");
    if (transition == Transition::lifecycleStop)
        require(host.audio->setProcessing(true) == kResultOk, "lifecycle resume accepted");
    Render resumed(&playing);
    require(host.audio->process(resumed.data) == kResultOk, "resumption callback accepted");
    const double expected = expectProcessorEdit ? std::sqrt(10.) : 1.;
    const bool ok = resumed.gain(expected) && (expectProcessorEdit ? changedState : unityState);
    std::printf("transport rate=%.0f transition=%s expected_L0=%.9g actual_L0=%.9g actual_R0=%.9g saved=%s %s\n",
                rate, name, .25 * expected, resumed.outLeft[0], resumed.outRight[0],
                unityState ? "original" : "mutated", ok ? "PASS" : "FAIL");
    host.close();
    return ok;
}

bool busFlushCase(const char* module) {
    Host host(module);
    require(host.recall(project(.5f, .5f)), "bus flush baseline");
    host.start();
    AudioBusBuffers input{}, output{};
    Queue q;
    q.id = host.lane;
    q.points = {{0, .75}};
    Changes changes;
    changes.queues = {&q};
    ProcessData flush{};
    flush.numInputs = flush.numOutputs = 1;
    flush.inputs = &input;
    flush.outputs = &output;
    flush.inputParameterChanges = &changes;
    const auto result = host.audio->process(flush);
    const bool saved = host.state().data == project(.75f, .5f).data;
    Render resumed(nullptr);
    require(host.audio->process(resumed.data) == kResultOk, "callback after zero-channel bus flush");
    const bool wetPcm = resumed.gain(std::sqrt(10.));
    bool ok = result == kResultOk && saved && wetPcm;
    std::printf("zero-channel bus-descriptor flush result=%d saved=%d left=%.9g %s\n",
                result, saved, resumed.outLeft[0], ok ? "PASS" : "FAIL");
    host.close();
    return ok;
}

inline int run(int argc, char** argv) {
    try {
        require(argc == 2, "usage: mda-host-transport /path/to/125A MDA RetroRack.so");
        unsigned passed = 0;
        unsigned failed = 0;
        const auto count = [&](bool ok) { if (ok) ++passed; else ++failed; };
        for (double rate : {44100., 48000., 88200., 96000.})
            for (auto scene : {Transition::samePlaying, Transition::missingFlush, Transition::missingAudio,
                               Transition::rejectedStop, Transition::explicitStop, Transition::lifecycleStop})
                count(transportCase(argv[1], rate, scene));
        count(busFlushCase(argv[1]));
        std::printf("independent host probe passed=%u failed=%u\n", passed, failed);
        return failed ? 1 : 0;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "fixture error: %s\n", e.what());
        return 2;
    }
}

}
namespace codex_bypass {

namespace {
constexpr int disengage = 512, reengage = 1536, total = 2048;
using Pcm = std::array<float, 2 * total>;
Stream ringProject() {
    Stream s;
    encode32(s, magic);
    encode32(s, 920);
    encodeFloat(s, 1.f);
    encodeFloat(s, 0.f);
    encode32(s, 1);
    encode32(s, 1);
    s.data.push_back(1); // RingMod
    s.data.push_back(0);
    for (unsigned k = 0; k < 14; ++k)
        encodeFloat(s, k == 0 ? .0625f : 0.f);
    encode32(s, crc32(s.data));
    return s;
}
Pcm render(const char* module, double rate, int32 mode, int32 blockLength, bool useBypass) {
    Host host(module);
    const auto restored = ringProject();
    require(host.recall(restored), "RingMod project restore");
    host.start(rate, mode);
    Queue gate;
    bool found = false;
    for (const auto& entry : host.metadata)
        if (std::u16string_view(entry.title) == u"Slot 1 Bypass") {
            gate.id = entry.id;
            found = true;
        }
    require(found, "bank bypass lane exposed");
    Changes changes;
    changes.queues = {&gate};
    Pcm pcm{};
    std::array<float, 512> left{}, right{}, resultLeft{}, resultRight{};
    left.fill(.25f);
    right.fill(-.125f);
    float* inputs[] = {left.data(), right.data()};
    float* outputs[] = {resultLeft.data(), resultRight.data()};
    AudioBusBuffers from{}, to{};
    from.numChannels = to.numChannels = 2;
    from.channelBuffers32 = inputs;
    to.channelBuffers32 = outputs;
    ProcessContext context{};
    context.state = ProcessContext::kPlaying;
    context.sampleRate = rate;
    for (int32 at = 0; at < total; at += blockLength) {
        resultLeft.fill(std::numeric_limits<float>::quiet_NaN());
        resultRight.fill(std::numeric_limits<float>::quiet_NaN());
        context.projectTimeSamples = at;
        ProcessData d{};
        d.numSamples = blockLength;
        d.numInputs = d.numOutputs = 1;
        d.inputs = &from;
        d.outputs = &to;
        d.processMode = mode;
        d.processContext = &context;
        if (useBypass && (at == disengage || at == reengage)) {
            gate.points = {{0, at == disengage ? 1. : 0.}};
            d.inputParameterChanges = &changes;
        }
        require(host.audio->process(d) == kResultOk, "realtime/offline RingMod block");
        for (int i = 0; i < blockLength; ++i) {
            require(std::isfinite(resultLeft[i]) && std::isfinite(resultRight[i]), "RingMod must write finite PCM");
            pcm[2 * (at + i)] = resultLeft[i];
            pcm[2 * (at + i) + 1] = resultRight[i];
        }
    }
    require(host.state().data == restored.data, "final project equals initial");
    host.close();
    return pcm;
}
}
inline int run(int argc, char** argv) {
    try {
        require(argc == 2, "usage: mda-host-bypass-partition /path/to/125A MDA RetroRack.so");
        unsigned failed = 0;
        for (const double rate : {44100., 48000., 88200., 96000.}) {
            const auto realtime64 = render(argv[1], rate, kRealtime, 64, true);
            const auto offline512 = render(argv[1], rate, kOffline, 512, true);
            const auto offline64 = render(argv[1], rate, kOffline, 64, true);
            const auto realtime512 = render(argv[1], rate, kRealtime, 512, true);
            const auto active64 = render(argv[1], rate, kRealtime, 64, false);
            const auto active512 = render(argv[1], rate, kOffline, 512, false);
            require(realtime64 == offline64 && realtime512 == offline512,
                    "same-block mode controls should be bit-identical");
            require(active64 == active512, "without bypass, partition control should be bit-identical");
            require(std::equal(realtime64.begin(), realtime64.begin() + 2 * reengage, offline512.begin()),
                    "PCM must agree through the disengaged interval");
            for (int at = disengage + 512; at < reengage; ++at)
                require(realtime64[at * 2] == .25f && realtime64[at * 2 + 1] == -.125f,
                        "unconditional unity dry after bypass ramp");
            int unequal = 0;
            float peak = 0.f;
            for (int at = 2 * reengage; at < 2 * total; ++at) {
                unequal += realtime64[at] != offline512[at];
                peak = std::max(peak, std::abs(realtime64[at] - offline512[at]));
            }
            const auto zeroStep = int(std::floor(rate * .005));
            std::printf("RingMod rate=%.0f bypass slew=%d reenable differing words=%d/1024 peak_fs=%.9g %s\n",
                        rate, zeroStep, unequal, peak, unequal ? "FAIL" : "PASS");
            failed += unequal != 0;
        }
        return failed ? 1 : 0;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "fixture error: %s\n", e.what());
        return 2;
    }
}

}
namespace codex_dsp {




namespace {
enum class Effect : std::uint8_t { DubDelay=15, Ambience=17, RePsycho=18, Leslie=23, Degrade=29 };

std::array<float, 13> parameters(Effect effect, float setting)
{
    switch (effect) {
        case Effect::DubDelay: return {.5f,.7f,.4f,0.f,.5f,.33f,.5f};
        case Effect::Ambience: return {.7f,setting,1.f,.5f};
        case Effect::Leslie: return {.66f,.5f,.6f,.7f,.6f,.7f,.48f,.5f,.5f};
        case Effect::Degrade: return {.8f,.5f,setting,.9f,.58f,.5f};
        case Effect::RePsycho: return {1.f,1.f,.5f,0.f,0.f,1.f,setting};
    }
    throw std::runtime_error("unknown effect");
}

Stream configuration(Effect effect, float setting)
{
    Stream stream;
    for (auto value : {magic, 920u, 0x3f800000u, 0u, 1u, 1u}) encode32(stream, value);
    stream.data.push_back(static_cast<std::uint8_t>(effect));
    stream.data.push_back(0);
    for (float parameter : parameters(effect, setting)) encodeFloat(stream,parameter);
    encodeFloat(stream,0.f);
    encode32(stream,crc32(stream.data));
    stream.maxRead=7;
    return stream;
}

using Stereo = std::array<std::vector<float>, 2>;

Stereo fixture(Effect effect, unsigned rate, bool retrigger)
{
    const unsigned frames = effect == Effect::RePsycho ? 1024 : rate;
    Stereo signal{std::vector<float>(frames),std::vector<float>(frames)};
    for (unsigned i=0; i<frames; ++i) {
        const double t=double(i)/rate, twoPi=2*std::numbers::pi_v<double>;
        if (effect == Effect::RePsycho) {
            const bool pulse = !i || (retrigger && i==768);
            signal[0][i]=pulse?.2f:-.2f;
            signal[1][i]=pulse?.1f:-.1f;
        } else if (effect == Effect::Degrade) {
            signal[0][i]=float(.5*std::sin(twoPi*53*t));
            signal[1][i]=float(.35*std::sin(twoPi*73*t+.5));
        } else {
            signal[0][i]=float(.2*std::sin(twoPi*431*t)+.06*std::sin(twoPi*1811*t));
            signal[1][i]=float(.15*std::sin(twoPi*673*t+.2));
        }
    }
    return signal;
}

Stereo render(Host& host, Effect effect, float setting, unsigned rate, std::initializer_list<unsigned> lengths,
              int32 mode, const Stereo& signal,const Stream* overrideConfig=nullptr)
{
    require(host.recall(overrideConfig?*overrideConfig:configuration(effect, setting)), "public configuration rejected");
    ProcessSetup setup{mode,kSample32,2048,double(rate)};
    require(host.audio->setupProcessing(setup)==kResultOk,"setup processing");
    require(host.component->setActive(true)==kResultOk&&host.audio->setProcessing(true)==kResultOk,"activate processing");
    host.active=true;
    const auto frames=signal[0].size();
    Stereo pcm{std::vector<float>(frames,NAN),std::vector<float>(frames,NAN)};
    Stereo input=signal;
    auto length=lengths.begin();
    for (std::size_t first=0; first<frames;) {
        const auto count=std::min<std::size_t>(*length,frames-first);
        if (++length==lengths.end()) length=lengths.begin();
        float* inputs[]={input[0].data()+first,input[1].data()+first};
        float* outputs[]={pcm[0].data()+first,pcm[1].data()+first};
        AudioBusBuffers from{},to{};
        from.numChannels=to.numChannels=2;
        from.channelBuffers32=inputs;
        to.channelBuffers32=outputs;
        ProcessContext context{};
        context.sampleRate=rate;
        context.state=ProcessContext::kPlaying;
        context.projectTimeSamples=Steinberg::int64(first);
        ProcessData data{};
        data.processMode=mode;
        data.symbolicSampleSize=kSample32;
        data.numSamples=int32(count);
        data.numInputs=data.numOutputs=1;
        data.inputs=&from;
        data.outputs=&to;
        data.processContext=&context;
        require(host.audio->process(data)==kResultOk,"public PCM render");
        first+=count;
    }
    for (const auto& channel:pcm)
        for (auto sample:channel) require(std::isfinite(sample),"output unwritten or nonfinite");
    return pcm;
}

Stereo run(const char* module, Effect effect, float setting, unsigned rate, std::initializer_list<unsigned> lengths,
           int32 mode, bool retrigger=true)
{
    Host host(module);
    auto result=render(host,effect,setting,rate,lengths,mode,fixture(effect,rate,retrigger));
    host.close();
    return result;
}

double peak(const Stereo& result)
{
    double value=0;
    for (const auto& channel:result)
        for (auto sample:channel) value=std::max(value,std::abs(double(sample)));
    return value;
}

struct Error { std::size_t unequal{}; double peak{}, rms{}, referenceRms{}; };

Error compare(const Stereo& a, const Stereo& b)
{
    Error result;
    for (unsigned channel=0;channel<2;++channel) {
        for (std::size_t i=0;i<a[channel].size();++i) {
            const auto diff=double(a[channel][i])-b[channel][i];
            result.unequal+=diff!=0;
            result.peak=std::max(result.peak,std::abs(diff));
            result.rms+=diff*diff;
            result.referenceRms+=double(a[channel][i])*a[channel][i];
        }
    }
    result.rms=std::sqrt(result.rms/(2*a[0].size()));
    result.referenceRms=std::sqrt(result.referenceRms/(2*a[0].size()));
    return result;
}

// SA05/SA06: exercise the actual public automation and audio paths, with
// one continuous signal and absolute sample-time controls in all partitions.
Stereo auditRender(const char* module,Effect effect,float setting,unsigned rate,
                   unsigned length,int32 mode,int lane=-1,float alternate=0.f) {
    constexpr unsigned frames=8192;
    Host host(module);
    auto config=configuration(effect,setting);
    if(effect==Effect::Degrade){
        // Use the independent DC control: neutral nonlinearity, fine
        // quantizer, unity output gain. Preserve the selected decimator rate.
        const std::array<float,13> p{1.f,1.f,setting,.9f,.5f,.5f};
        config.data.resize(26);
        for(float v:p)encodeFloat(config,v);
        encodeFloat(config,0.f);encode32(config,crc32(config.data));
    }
    require(host.recall(config),"SA05/06 configuration");
    ProcessSetup setup{mode,kSample32,8192,double(rate)};
    require(host.audio->setupProcessing(setup)==kResultOk,"SA05/06 setup");
    require(host.component->setActive(true)==kResultOk&&host.audio->setProcessing(true)==kResultOk,"SA05/06 activation");
    host.active=true;
    Queue q;Changes changes;
    if(lane>=0){
        const auto title=lane==2?u"Slot 1 P3":lane==3?u"Slot 1 P4":u"Slot 1 P6";
        bool found=false;
        for(const auto& info:host.metadata)if(std::u16string_view(info.title)==title){q.id=info.id;found=true;}
        require(found,"SA06 automated parameter identity");
        changes.queues={&q};
    }
    Stereo input{std::vector<float>(frames),std::vector<float>(frames)},
           output{std::vector<float>(frames,NAN),std::vector<float>(frames,NAN)};
    if(effect==Effect::Ambience){input[0][0]=.5f;input[1][0]=.25f;}
    else {std::fill(input[0].begin(),input[0].end(),.25f);std::fill(input[1].begin(),input[1].end(),-.125f);}
    for(unsigned first=0;first<frames;){
        const unsigned n=std::min(length,frames-first);
        float* in[]{input[0].data()+first,input[1].data()+first};
        float* out[]{output[0].data()+first,output[1].data()+first};
        AudioBusBuffers from{},to{};
        from.numChannels=to.numChannels=2;from.channelBuffers32=in;to.channelBuffers32=out;
        ProcessContext ctx{};ctx.sampleRate=rate;ctx.state=ProcessContext::kPlaying;
        ctx.projectTimeSamples=Steinberg::int64(first);
        ProcessData data{};data.processMode=mode;data.symbolicSampleSize=kSample32;
        data.numSamples=int32(n);data.numInputs=data.numOutputs=1;data.inputs=&from;data.outputs=&to;
        data.processContext=&ctx;
        if(lane>=0){
            q.points.clear();
            for(unsigned i=0;i<n;++i){
                const bool odd=(first+i)%2!=0;
                q.points.push_back({int32(i),lane==2?double(odd?alternate:setting):lane==3?(odd?.91:.9):(odd?.51:.5)});
            }
            data.inputParameterChanges=&changes;
        }
        require(host.audio->process(data)==kResultOk,"SA05/06 public render");
        first+=n;
    }
    for(const auto& channel:output)for(float sample:channel)require(std::isfinite(sample),"SA05/06 unwritten or nonfinite PCM");
    if(lane>=0){
        auto expected=config;
        const float end=lane==2?alternate:lane==3?.91f:.51f;
        const auto bits=std::bit_cast<std::uint32_t>(end);
        for(unsigned j=0;j<4;++j)expected.data[26+4*unsigned(lane)+j]=std::uint8_t(bits>>(8*j));
        expected.data.resize(expected.data.size()-4);encode32(expected,crc32(expected.data));
        require(host.state().data==expected.data,"SA06 final automated value preserved in project");
    }
    host.close();return output;
}


void auditCombo(const char* module,unsigned rate){
    constexpr unsigned frames=8192;
    for(int speaker=0;speaker<7;++speaker)for(float drive:{.25f,.75f})for(float stereo:{.25f,.75f}){
        const std::array<float,7> params{(float(speaker)+.5f)/6.9f,drive,.5f,.5f,stereo,.3f,.5f};
        Stream config;
        for(auto v:{magic,920u,0x3f800000u,0u,1u,1u})encode32(config,v);
        config.data.push_back(22);config.data.push_back(0);
        for(unsigned i=0;i<14;++i)encodeFloat(config,i<params.size()?params[i]:0.f);
        encode32(config,crc32(config.data));
        Stereo signal{std::vector<float>(frames),std::vector<float>(frames)};
        signal[0][0]=.5f;signal[1][0]=.25f;
        signal[0][1003]=-.2f;signal[1][1003]=.1f;
        ComboStereoOracle reference{float(rate)};
        for(unsigned k=0;k<params.size();++k)reference.setParameter(int(k),params[k]);
        Stereo expected{std::vector<float>(frames),std::vector<float>(frames)};
        const float* in[]{signal[0].data(),signal[1].data()};
        float* out[]{expected[0].data(),expected[1].data()};
        reference.processReplacing(in,out,int(frames));
        require(peak(expected)>.0001,"SA07/08 reference engaged");
        auto runCombo=[&](unsigned block,int32 mode){
            Host host(module);
            auto result=render(host,Effect::Ambience,0.f,rate,{block},mode,signal,&config);
            host.close();return result;
        };
        auto actual=runCombo(64,kRealtime),offline=runCombo(512,kOffline);
        require(actual==offline&&actual==runCombo(2048,kRealtime),"SA08 Combo partition and render mode");
        const auto e=compare(expected,actual);
        require(e.peak<=2.e-6+2.e-6*peak(expected),"SA07/08 Combo independent reference");
        std::printf("SA07_08_NATIVE rate=%u speaker=%d drive=%.2f stereo=%.2f error=%.9g exact partition PASS\n",rate,speaker,drive,stereo,e.peak);
    }
}


void auditTrackerVocoder(const char* module,unsigned rate){
    auto configFor=[](unsigned fx,const std::array<float,8>& params){
        Stream config;
        for(auto v:{magic,920u,0x3f800000u,0u,1u,1u})encode32(config,v);
        config.data.push_back(static_cast<std::uint8_t>(fx));config.data.push_back(0);
        for(unsigned i=0;i<14;++i)encodeFloat(config,i<params.size()?params[i]:0.f);
        encode32(config,crc32(config.data));return config;
    };
    for(unsigned edge:{64u,512u})for(float level:{.25f,.5f}){
        constexpr unsigned frames=4096;
        const std::array<float,8> p{1.f,1.f,1.f,.97f,.5f,.8f,.5f,.5f};
        auto config=configFor(20,p);
        batch6_dsp::Tracker ref{float(rate)};
        for(unsigned k=0;k<p.size();++k)ref.setParameter(int(k),p[k]);
        Stereo signal{std::vector<float>(frames),std::vector<float>(frames)},expected=signal;
        signal[0][edge-2]=level;signal[0][edge-1]=-ref.fo*level;
        const float* in[]{signal[0].data(),signal[1].data()};float* out[]{expected[0].data(),expected[1].data()};
        ref.processReplacing(in,out,int(frames));
        double energy=0;
        for(unsigned i=edge;i<frames;++i)energy+=double(expected[1][i])*expected[1][i];
        require(energy>1.e-10,"SA09 reference tail exists");
        auto runTracker=[&](unsigned block,int32 mode){Host host(module);auto result=render(host,Effect::Ambience,0.f,rate,{block},mode,signal,&config);host.close();return result;};
        auto actual=runTracker(64,kRealtime),offline=runTracker(512,kOffline);
        require(actual==offline&&actual==runTracker(2048,kRealtime),"SA09 partition");
        require(compare(expected,actual).peak<=1.e-8,"SA09 original uninterrupted tail");
        std::printf("SA09_NATIVE rate=%u edge=%u level=%.2f error=%.9g PASS\n",rate,edge,level,compare(expected,actual).peak);
    }
    for(float bands:{.25f,.75f})for(float swap:{.25f,.75f}){
        constexpr unsigned frames=8192,edge=4096;
        const std::array<float,8> p{swap,.5f,0.f,0.f,.3f,.55f,.6667f,bands};
        auto config=configFor(21,p);
        batch6_dsp::Vocoder ref{float(rate)};
        for(unsigned k=0;k<p.size();++k)ref.setParameter(int(k),p[k]);
        Stereo signal{std::vector<float>(frames),std::vector<float>(frames)},expected=signal;
        auto& mod=signal[swap>.5f?1:0];auto& carrier=signal[swap>.5f?0:1];
        for(unsigned i=0;i<edge-2;++i)mod[i]=.25f*std::sin(float(i)*.07f);
        for(unsigned i=edge;i<frames;++i)carrier[i]=.15f*std::sin(float(i-edge)*.11f);
        const float* in[]{signal[0].data(),signal[1].data()};float* out[]{expected[0].data(),expected[1].data()};
        ref.processReplacing(in,out,int(frames));
        double energy=0;
        for(unsigned i=edge;i<frames;++i)energy+=double(expected[0][i])*expected[0][i];
        require(energy>1.e-10,"SA10 reference history engaged");
        auto runVocoder=[&](unsigned block,int32 mode){Host host(module);auto result=render(host,Effect::Ambience,0.f,rate,{block},mode,signal,&config);host.close();return result;};
        auto actual=runVocoder(64,kRealtime),offline=runVocoder(512,kOffline);
        require(actual==offline&&actual==runVocoder(2048,kRealtime),"SA10 partition");
        require(compare(expected,actual).peak<=2.e-6,"SA10 original uninterrupted history");
        std::printf("SA10_NATIVE rate=%u bands=%.2f swap=%.2f error=%.9g PASS\n",rate,bands,swap,compare(expected,actual).peak);
    }
}


void auditSplitter(const char* module,unsigned rate){
    constexpr unsigned frames=8192;
    auto verify=[&](const std::array<float,7>& p,const Stereo& signal,const char* label){
        Stream config;
        for(auto v:{magic,920u,0x3f800000u,0u,1u,1u})encode32(config,v);
        config.data.push_back(12);config.data.push_back(0);
        for(unsigned i=0;i<14;++i)encodeFloat(config,i<p.size()?p[i]:0.f);
        encode32(config,crc32(config.data));
        batch3_dsp::Splitter ref{float(rate)};
        for(unsigned k=0;k<p.size();++k)ref.setParameter(int(k),p[k]);
        ref.resume(); // authoritative full coefficient/mode mapping
        Stereo expected{std::vector<float>(frames),std::vector<float>(frames)};
        const float* in[]{signal[0].data(),signal[1].data()};
        float* out[]{expected[0].data(),expected[1].data()};
        ref.processReplacing(in,out,int(frames));
        auto run=[&](unsigned block,int32 mode){Host host(module);auto result=render(host,Effect::Ambience,0.f,rate,{block},mode,signal,&config);host.close();return result;};
        auto actual=run(64,kRealtime),offline=run(512,kOffline);
        require(actual==offline&&actual==run(2048,kRealtime),"SA11/12 Splitter partition");
        require(compare(expected,actual).peak<=1.e-6+1.e-6*peak(expected),"SA11/12 original full mapping and retained history");
        std::printf("SA11_12_NATIVE rate=%u case=%s freq_mode=%.2f level_mode=%.2f peak_error=%.9g PASS\n",rate,label,p[2],p[4],compare(expected,actual).peak);
    };
    for(float frequency:{.25f,.75f})for(unsigned edge:{64u,512u}){
        Stereo signal{std::vector<float>(frames),std::vector<float>(frames)};
        signal[1][edge-1]=.5f;
        verify({.1f,frequency,.25f,.5f,.5f,.5f,.5f},signal,"right_tail");
    }
    for(float frequencyMode:{.15f,.5f,.85f})for(float levelMode:{.15f,.5f,.85f}){
        Stereo signal{std::vector<float>(frames),std::vector<float>(frames)};
        for(unsigned i=0;i<frames;++i){signal[0][i]=float(int(i%17)-8)/16.f;signal[1][i]=float(int(i%23)-11)/32.f;}
        verify({.1f,.5f,frequencyMode,.5f,levelMode,.5f,.5f},signal,"mode_mapping");
    }
}

void auditTailAndDecimator(const char* module,unsigned rate){
    // Genuine rate and mode changes, not merely unrelated gain/cutoff edits.
    for(auto pair:{std::array<float,2>{.25f,.35f},std::array<float,2>{.65f,.75f},std::array<float,2>{.25f,.75f}}){
        const auto first=auditRender(module,Effect::Degrade,pair[0],rate,128,kRealtime,2,pair[1]);
        const auto second=auditRender(module,Effect::Degrade,pair[0],rate,512,kOffline,2,pair[1]);
        require(peak(first)>.05&&first==second,"SA06 genuine rate automation starves audio or changes partition");
        std::printf("SA06_RATE_NATIVE rate=%u first=%.2f second=%.2f peak=%.9g identical realtime/offline PASS\n",rate,pair[0],pair[1],peak(first));
    }
    for(float damp:{.7f,1.f}){
        const auto reference=auditRender(module,Effect::Ambience,damp,rate,8192,kRealtime);
        require(peak(reference)>.01,"SA05 uninterrupted wet tail exists");
        for(unsigned n:{1u,64u,128u,512u,8192u}){
            const auto realtime=auditRender(module,Effect::Ambience,damp,rate,n,kRealtime);
            const auto offline=auditRender(module,Effect::Ambience,damp,rate,n,kOffline);
            require(reference==realtime&&reference==offline,"SA05 hall tail depends on host partition or render mode");
            std::printf("SA05_NATIVE rate=%u damp=%.1f block=%u peak=%.9g identical realtime/offline PASS\n",rate,damp,n,peak(realtime));
        }
    }
    for(float setting:{.25f,.35f,.65f,.75f})for(int lane:{3,5}){
        const auto control=auditRender(module,Effect::Degrade,setting,rate,512,kRealtime);
        require(peak(control)>.05,"SA06 nonautomated reference active");
        const auto first=auditRender(module,Effect::Degrade,setting,rate,128,kRealtime,lane);
        const auto second=auditRender(module,Effect::Degrade,setting,rate,512,kOffline,lane);
        require(peak(first)>.05&&first==second,"SA06 dense unrelated automation starves audio or changes partition");
        std::printf("SA06_NATIVE rate=%u setting=%.2f lane=%d peak=%.9g control=%.9g identical realtime/offline PASS\n",rate,setting,lane,peak(first),peak(control));
    }
}
}

inline int run(int argc, char** argv)
{
    if (argc!=2) return 2;
    try {
        for (unsigned rate : {44100u,48000u,88200u,96000u}) {
            auditTailAndDecimator(argv[1],rate);
            auditCombo(argv[1],rate);
            auditTrackerVocoder(argv[1],rate);
            auditSplitter(argv[1],rate);
            for (float setting : {.1f,.9f}) {
                const auto small=run(argv[1],Effect::Degrade,setting,rate,{512},kRealtime);
                const auto large=run(argv[1],Effect::Degrade,setting,rate,{2048},kOffline);
                require(small==run(argv[1],Effect::Degrade,setting,rate,{512},kOffline),"Degrade same partition mode control");
                require(large==run(argv[1],Effect::Degrade,setting,rate,{2048},kRealtime),"Degrade reverse mode control");
                const auto fast=run(argv[1],Effect::Degrade,.5f,rate,{512},kRealtime);
                require(small==large && peak(small)>.005 && peak(fast)>.1,"Degrade corrected partition and audible controls");
                std::printf("DEGRADE %u control=%.3f peak 512/2048/fast=%.9g/%.9g/%.9g\n",rate,setting,peak(small),peak(large),peak(fast));
            }
            for (float setting : {0.f,1.f}) {
                const auto across=run(argv[1],Effect::RePsycho,setting,rate,{512},kRealtime);
                const auto boundary=run(argv[1],Effect::RePsycho,setting,rate,{512,256},kOffline);
                require(across==run(argv[1],Effect::RePsycho,setting,rate,{512},kOffline),"RePsycho same partition mode control");
                require(run(argv[1],Effect::RePsycho,setting,rate,{512},kRealtime,false)
                    ==run(argv[1],Effect::RePsycho,setting,rate,{512,256},kOffline,false),"RePsycho no-retrigger control");
                const auto e=compare(across,boundary);
                require(e.unequal==0&&across[0][768]==(setting?-.2f:-.15f),"RePsycho corrected retrigger");
                std::printf("REPSYCHO %u quality=%g unequal=%zu peak=%.9g first=%.9g/%.9g\n",rate,setting,e.unequal,e.peak,across[0][768],boundary[0][768]);
            }
            for (auto effect : {Effect::Leslie,Effect::DubDelay}) {
                const auto large=run(argv[1],effect,0.f,rate,{512},kRealtime);
                const auto small=run(argv[1],effect,0.f,rate,{128},kOffline);
                require(large==run(argv[1],effect,0.f,rate,{512},kOffline),"same partition mode control");
                const auto e=compare(large,small);
                require(e.unequal==0&&e.referenceRms>.001,"modulation partition regression");
                std::printf("%s %u unequal=%zu peak=%.9g rms=%.9g reference=%.9g\n",effect==Effect::Leslie?"LESLIE":"DUBDELAY",rate,e.unequal,e.peak,e.rms,e.referenceRms);
            }
        }
        return 0;
    } catch (const std::exception& e) {
        std::fprintf(stderr,"FAILED %s\n",e.what());
        return 1;
    }
}

}
namespace codex_state {
static Stream saveUnderHeldQueue(Host& host, bool lanesActuallyChange, tresult& result) {
    Queue queue;
    queue.id=host.lane;
    queue.points={{0, lanesActuallyChange ? .75 : .5}};
    Changes edits;
    if (lanesActuallyChange) edits.queues.push_back(&queue);
    std::barrier enter(2),leave(2);
    bool paused=false;
    const auto pause=[&](int32) {
        if (paused) return;
        paused=true;
        enter.arrive_and_wait();
        leave.arrive_and_wait();
    };
    if (lanesActuallyChange) queue.onPoint=pause;
    else {
        // Submit the current valid value, with no pending state change.
        edits.queues.push_back(&queue);
        edits.onData=pause;
    }
    std::exception_ptr audioError;
    auto audio=std::thread([&] {
        try { const auto pcm = host.run(&edits); expect(pcm, lanesActuallyChange ? std::sqrt(10.f) : 1.f); }
        catch (...) { audioError=std::current_exception(); }
    });
    enter.arrive_and_wait();
    Stream save;
    result=host.component->getState(&save);
    leave.arrive_and_wait();
    audio.join();
    if (audioError) std::rethrow_exception(audioError);
    return save;
}

static bool checkConcurrentSave(const char* module) {
    Host host(module);
    host.start();
    unsigned refused=0;
    for (bool change : {false,true}) {
        const auto initial=project(.5f,.5f);
        require(host.recall(initial),"initial neutral rack");
        expect(host.run(),1.f);
        require(host.state().data==initial.data,"quiescent before save control");
        tresult status{};
        const auto observed=saveUnderHeldQueue(host,change,status);
        const auto after=host.state();
        const auto final=project(change ? .75f : .5f,.5f);
        require(after.data==final.data,"complete endpoint control");
        const bool coherent=observed.data==initial.data || observed.data==final.data;
        const bool accepted=status==kResultOk && coherent;
        refused+=!accepted;
        std::printf("VST3_SAVE_CONCURRENT changed=%d status=%d bytes=%zu coherent=%d before=%zu after=%zu\n",
                    change,int(status),observed.data.size(),coherent,initial.data.size(),after.data.size());
    }
    host.close();
    return refused==0;
}

static float snare(unsigned channel,unsigned frame) {
    return channel ? -.125f + float(frame%61)*.0004f : .0875f - float(frame%39)*.00035f;
}
static int16_t loopWord(unsigned channel,unsigned frame) {
    return channel ? int16_t(3456-int(frame%43)*89) : int16_t(-6789+int(frame%67)*123);
}
constexpr unsigned snareFrames=640,loopFrames=509;
constexpr float masterMix=.75f,trimNormal=.85f;

static Stream authoredMixedProject(unsigned rate,float mix=masterMix) {
    Stream config;
    for (auto v : {0x7552444du,920u,std::bit_cast<uint32_t>(mix),0u,(1u<<3)|(1u<<7)|(1u<<9),3u}) encode32(config,v);
    const auto row=[&](uint8_t type,uint8_t bank,std::array<float,14> controls) {
        config.data.push_back(type); config.data.push_back(bank);
        for (auto value : controls) encodeFloat(config,value);
    };
    row(30,9,{.3f,.45f,0.f,.46f,.15f,0.f,.5f,.7f,.5f,0.f,0.f,0.f});
    row(32,3,{0.f,0.f,0.f,1.f,.5f,1.f,1.f});
    row(5,7,{.60f,.60f,.50f,.15f,.40f,1.f,0.f,0.f,0.f,0.f,0.f,0.f,0.f,1.f});
    encodeFloat(config,trimNormal);
    encode32(config,crc32(config.data));
    Stream shell;
    for (auto v : {0x3352444du,uint32_t(config.data.size()),2u}) encode32(shell,v);
    shell.data.insert(shell.data.end(),config.data.begin(),config.data.end());
    for (auto v : {9u,24u+4u*(5000+14000+2*snareFrames),0x314b4242u,
                   std::bit_cast<uint32_t>(float(rate)),4u,5000u,14000u,snareFrames}) encode32(shell,v);
    for (unsigned i=0;i<19000;++i) encodeFloat(shell,0.f);
    for (unsigned channel=0;channel<2;++channel)
        for (unsigned i=0;i<snareFrames;++i) encodeFloat(shell,snare(channel,i));
    for (auto v : {3u,12u+4u*loopFrames,rate,10u,loopFrames}) encode32(shell,v);
    for (unsigned i=0;i<loopFrames;++i) {
        const uint32_t l=std::bit_cast<uint16_t>(loopWord(0,i));
        const uint32_t r=std::bit_cast<uint16_t>(loopWord(1,i));
        encode32(shell,(r<<16)|l);
    }
    encode32(shell,crc32(shell.data));
    return shell;
}

static void checkMixedAssets(const char* module) {
    for (unsigned rate : {44100u,48000u,88200u,96000u}) {
        Host host(module);
        auto project=authoredMixedProject(rate);
        require(host.recall(project),"cold mixed recall incl setter history and trim");
        require(host.state().data==project.data,"cold serialization exact");
        host.start(rate);
        double maxError=0.;
        for (unsigned block=0;block<5;++block) {
            if (block==2) {
                auto malformed=project;
                constexpr size_t offset=12+24+3*58+4+4;
                malformed.data[offset]=3; // Duplicate bank, with correct outer checksum.
                malformed.data.resize(malformed.data.size()-4);
                encode32(malformed,crc32(malformed.data));
                require(!host.recall(malformed),"mixed invalid bank rejection");
                require(host.state().data==project.data,"mixed invalid recall exact rollback bytes");
            }
            const auto pcm=host.run(nullptr,0.f,0.f);
            for (unsigned i=0;i<128;++i)for (unsigned channel=0;channel<2;++channel) {
                const unsigned timeline=block*128+i;
                const auto clip=timeline+1<snareFrames ? (1.+.0001)*snare(channel,timeline+1) : 0.;
                const auto loop=double(loopWord(channel,timeline%loopFrames))/32768.;
                const auto expected=(clip+loop)*double(masterMix)*std::pow(10.,4.*(double(trimNormal)-1.));
                require(std::isfinite(pcm[2*i+channel]),"mixed playback finite");
                maxError=std::max(maxError,std::abs(double(pcm[2*i+channel])-expected));
            }
        }
        require(maxError<2.e-7,"mixed playback independent stereo analytical oracle");
        require(host.state().data==project.data,"active mixed serialization exact");
        host.close();
        std::printf("VST3_MIXED_ASSETS rate=%u payload=%zu checked_stereo_frames=640 max_error=%.9g bad_bank_rejected=1\n",rate,project.data.size(),maxError);
    }
}

// Separate control thread saves coherent parameter endpoints while the
// actual audio callback renders a mixed recorded rack. Both independently
// authored possible images include the complete captured PCM and CRCs.
static void checkConcurrentMixedAssets(const char* module){
    unsigned saves=0,replayed=0;
    for(unsigned rate:{44100u,48000u,88200u,96000u}){
        const auto high=authoredMixedProject(rate,.75f),low=authoredMixedProject(rate,.5f);
        std::array<Stream,8> snapshots;
        unsigned callbacks=0;
        {
            Host h(module);require(h.recall(high),"concurrent recorded fixture recall");h.start(rate);
            std::atomic<bool> good=true;std::atomic<unsigned> calls=0;
            std::jthread worker([&](std::stop_token stop){
                try{
                    Queue q;q.id=h.master;Changes changes;changes.queues.push_back(&q);
                    unsigned block=0;
                    while(!stop.stop_requested()){
                        q.points={{0,block++%2?.5:.75}};
                        const auto pcm=h.run(&changes,0.f,0.f);
                        for(float word:pcm)require(std::isfinite(word),"concurrent mixed output");
                        ++calls;std::this_thread::sleep_for(std::chrono::milliseconds(1));
                    }
                }catch(...){good=false;}
            });
            const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(2);
            while(calls.load()<2&&good.load()&&std::chrono::steady_clock::now()<deadline)std::this_thread::yield();
            require(calls.load()>=2&&good.load(),"mixed automation worker start");
            for(auto& saved:snapshots){
                const unsigned before=calls.load();
                require(h.component->getState(&saved)==kResultOk,"recorded project concurrent save failed");
                require(saved.data==high.data||saved.data==low.data,"recorded save mixed endpoints or changed PCM");
                // Ensure the worker progresses across every save interval.
                const auto until=std::chrono::steady_clock::now()+std::chrono::seconds(2);
                while(calls.load()==before&&good.load()&&std::chrono::steady_clock::now()<until)std::this_thread::yield();
                require(calls.load()>before&&good.load(),"worker stopped during save");
                ++saves;
            }
            worker.request_stop();worker.join();require(good.load(),"mixed automation worker error");
            callbacks=calls.load();h.close();
        }
        // Every returned state must independently restore the same recording
        // and its own committed mix endpoint, not merely match a header.
        for(auto& saved:snapshots){
            const double mix=saved.data==high.data?.75:.5;
            Host fresh(module);require(fresh.recall(saved),"cold concurrent recorded state");
            require(fresh.state().data==saved.data,"cold concurrent recorded bytes");
            fresh.start(rate);
            for(unsigned block=0;block<5;++block){
                const auto pcm=fresh.run(nullptr,0.f,0.f);
                for(unsigned i=0;i<128;++i)for(unsigned ch=0;ch<2;++ch){
                    const unsigned timeline=block*128+i;
                    const double clip=timeline+1<snareFrames?(1.+.0001)*snare(ch,timeline+1):0.;
                    const double loop=double(loopWord(ch,timeline%loopFrames))/32768.;
                    const double want=(clip+loop)*mix*std::pow(10.,4.*(double(trimNormal)-1.));
                    require(std::isfinite(pcm[2*i+ch])&&std::abs(double(pcm[2*i+ch])-want)<2.e-7,"cold concurrent recorded PCM");
                }
                replayed+=128;
            }
            fresh.close();
        }
        std::printf("CODEX_CONCURRENT_RECORDED rate=%u saves=%zu callbacks=%u exact_bytes=1 cold_pcm=1\n",rate,snapshots.size(),callbacks);
    }
    require(saves==32&&replayed==20480,"recorded concurrency coverage");
}

inline int run(const char* module){
    checkConcurrentMixedAssets(module);
    require(checkConcurrentSave(module),"concurrent save declined");
    checkMixedAssets(module);
    for(double rate:{44100.,48000.,88200.,96000.}){
        Host h(module);require(h.recall(project(.5f,.5f)),"EOF baseline");
        h.start(rate);auto desired=project(.75f,.5f);desired.terminalEof=true;
        require(h.recall(desired)&&h.state().data==desired.data,"final bytes with false EOF");
        expect(h.run(),std::sqrt(10.f));auto corrupt=desired;corrupt.data.back()^=1;
        require(!h.recall(corrupt)&&h.state().data==desired.data,"EOF CRC rollback");
        h.close();
    }
    return 0;
}

}
