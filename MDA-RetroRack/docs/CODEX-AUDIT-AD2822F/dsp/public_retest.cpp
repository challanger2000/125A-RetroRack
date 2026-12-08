#include "mda-host-loader-audit.hpp"
#include <algorithm>
#include <numbers>

namespace {
enum class Effect : std::uint8_t { DubDelay=15, RePsycho=18, Leslie=23, Degrade=29 };

std::array<float, 13> parameters(Effect effect, float setting)
{
    switch (effect) {
        case Effect::DubDelay: return {.5f,.7f,.4f,0.f,.5f,.33f,.5f};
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
              int32 mode, const Stereo& signal)
{
    require(host.recall(configuration(effect, setting)), "public configuration rejected");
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
}

int main(int argc, char** argv)
{
    if (argc!=2) return 2;
    try {
        for (unsigned rate : {44100u,48000u,88200u,96000u}) {
            for (float setting : {.1f,.9f}) {
                const auto small=run(argv[1],Effect::Degrade,setting,rate,{512},kRealtime);
                const auto large=run(argv[1],Effect::Degrade,setting,rate,{2048},kOffline);
                require(small==run(argv[1],Effect::Degrade,setting,rate,{512},kOffline),"Degrade same partition mode control");
                require(large==run(argv[1],Effect::Degrade,setting,rate,{2048},kRealtime),"Degrade reverse mode control");
                const auto fast=run(argv[1],Effect::Degrade,.5f,rate,{512},kRealtime);
                const auto irregular=run(argv[1],Effect::Degrade,setting,rate,{127,513,31,17,2048,42},kOffline);
                require(peak(small)>.005 && peak(fast)>.1 && small==large && large==irregular,
                    "Degrade audible rate and partition equality");
                std::printf("DEGRADE %u control=%.3f peak 512/2048/fast=%.9g/%.9g/%.9g\n",rate,setting,peak(small),peak(large),peak(fast));
            }
            for (float setting : {0.f,1.f}) {
                const auto across=run(argv[1],Effect::RePsycho,setting,rate,{512},kRealtime);
                const auto boundary=run(argv[1],Effect::RePsycho,setting,rate,{512,256},kOffline);
                require(across==run(argv[1],Effect::RePsycho,setting,rate,{512},kOffline),"RePsycho same partition mode control");
                require(run(argv[1],Effect::RePsycho,setting,rate,{512},kRealtime,false)
                    ==run(argv[1],Effect::RePsycho,setting,rate,{512,256},kOffline,false),"RePsycho no-retrigger control");
                const auto e=compare(across,boundary);
                require(e.unequal==0&&boundary[0][768]==(setting?-.2f:-.15f),
                    "RePsycho crossfade source must survive callback boundary");
                std::printf("REPSYCHO %u quality=%g unequal=%zu peak=%.9g first=%.9g/%.9g\n",rate,setting,e.unequal,e.peak,across[0][768],boundary[0][768]);
            }
            for (auto effect : {Effect::Leslie,Effect::DubDelay}) {
                const auto large=run(argv[1],effect,0.f,rate,{512},kRealtime);
                const auto small=run(argv[1],effect,0.f,rate,{128},kOffline);
                require(large==run(argv[1],effect,0.f,rate,{512},kOffline),"same partition mode control");
                const auto e=compare(large,small);
                const auto irregular=run(argv[1],effect,0.f,rate,{127,513,31,17,2048,42},kOffline);
                require(e.unequal==0&&large==irregular&&large!=fixture(effect,rate,true),
                    "wet output and block-partition equality");
                std::printf("%s %u unequal=%zu peak=%.9g rms=%.9g reference=%.9g\n",effect==Effect::Leslie?"LESLIE":"DUBDELAY",rate,e.unequal,e.peak,e.rms,e.referenceRms);
            }
        }
        return 0;
    } catch (const std::exception& e) {
        std::fprintf(stderr,"FAILED %s\n",e.what());
        return 1;
    }
}
