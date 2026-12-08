#include "mda-host-loader-audit.hpp"
#include <algorithm>
#include <numbers>

namespace {
struct Spec {const char* name; std::uint8_t index; std::array<float,13> parameters;};
constexpr Spec cases[] = {
#include "mda-sdk-original-cases.inc"
};

Stream project(const Spec& spec) {
    Stream stream;
    for (auto value : {magic, 920u, 0x3f800000u, 0u, 1u, 1u}) encode32(stream, value);
    stream.data.push_back(spec.index);
    stream.data.push_back(0);
    for (float parameter : spec.parameters) encodeFloat(stream,parameter);
    encodeFloat(stream,0.f);
    encode32(stream,crc32(stream.data));
    stream.maxRead=7;
    return stream;
}

struct Original {
    void* library{};
    bool (*moduleExit)(){};
    IPluginFactory* factory{};
    explicit Original(const char* path) {
        library=dlopen(path,RTLD_NOW|RTLD_LOCAL);
        if (!library) throw std::runtime_error(dlerror());
        const auto enter=reinterpret_cast<bool(*)(void*)>(dlsym(library,"ModuleEntry"));
        moduleExit=reinterpret_cast<bool(*)()>(dlsym(library,"ModuleExit"));
        const auto get=reinterpret_cast<IPluginFactory*(*)()>(dlsym(library,"GetPluginFactory"));
        require(enter&&moduleExit&&get&&enter(library),"original platform entry");
        factory=get();
        require(factory!=nullptr,"original factory");
    }
    ~Original() {
        factory->release();
        moduleExit();
        dlclose(library);
    }
    IComponent* create(const char* name) {
        for (int32 i=0;i<factory->countClasses();++i) {
            PClassInfo info{};
            require(factory->getClassInfo(i,&info)==kResultOk,"original factory metadata");
            if (std::string_view(info.category)!=kVstAudioEffectClass || std::string_view(info.name)!=name)
                continue;
            void* raw=nullptr;
            require(factory->createInstance(info.cid,INLINE_UID_OF(IComponent),&raw)==kResultOk,"original component");
            return static_cast<IComponent*>(raw);
        }
        throw std::runtime_error(std::string("original factory missing ")+name);
    }
};
using Stereo=std::array<std::vector<float>,2>;

Stereo fixture(float rate)
{
    constexpr auto frames=24576;
    Stereo signal{std::vector<float>(frames),std::vector<float>(frames)};
    for (unsigned i=0;i<signal[0].size()*3/4;++i) {
        const double t=double(i)/rate, twoPi=2*std::numbers::pi_v<double>;
        signal[0][i]=float(.21*std::sin(twoPi*55*t)+.07*std::sin(twoPi*439*t));
        signal[1][i]=float(.15*std::sin(twoPi*67*t+.2)+.04*std::cos(twoPi*677*t));
        if (i%4096==64) { signal[0][i]+=.35f; signal[1][i]+=.26f; }
    }
    return signal;
}
Stereo render(IAudioProcessor& audio,float rate,const Stereo& fixture)
{
    auto input=fixture;
    Stereo pcm{std::vector<float>(input[0].size(),NAN),std::vector<float>(input[0].size(),NAN)};
    constexpr int lengths[]{128,63,512,31};
    unsigned blocks=0;
    for (std::size_t first=0;first<input[0].size();) {
        const auto n=std::min<std::size_t>(lengths[blocks++%4],input[0].size()-first);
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
        data.processMode=kRealtime;
        data.symbolicSampleSize=kSample32;
        data.numSamples=int32(n);
        data.numInputs=data.numOutputs=1;
        data.inputs=&from;
        data.outputs=&to;
        data.processContext=&context;
        require(audio.process(data)==kResultOk,"compare PCM callback");
        first+=n;
    }
    return pcm;
}
Stereo reference(Original& original,const Spec& spec,float rate,const Stereo& stimulus)
{
    auto* component=original.create(spec.name);
    require(component->initialize(nullptr)==kResultOk,"original initialize");
    auto* audio=query<IAudioProcessor>(component,INLINE_UID_OF(IAudioProcessor));
    SpeakerArrangement stereo=SpeakerArr::kStereo;
    require(audio->setBusArrangements(&stereo,1,&stereo,1)==kResultOk,"original stereo");
    require(component->activateBus(kAudio,kInput,0,true)==kResultOk
         && component->activateBus(kAudio,kOutput,0,true)==kResultOk,"original activate bus");
    ProcessSetup setup{kRealtime,kSample32,512,rate};
    require(audio->setupProcessing(setup)==kResultOk,"original setup");
    require(component->setActive(true)==kResultOk,"original activation");
    const auto start=audio->setProcessing(true);
    require(start==kResultOk||start==kNotImplemented,"original process start");
    Stream state;
    require(component->getState(&state)==kResultOk&&state.data.size()>4,"capture original defaults");
    state.pos=0;
    require(component->setState(&state)==kResultOk,"reapply reference defaults at current rate");
    auto pcm=render(*audio,rate,stimulus);
    const auto stop=audio->setProcessing(false);
    require(stop==kResultOk||stop==kNotImplemented,"original process stop");
    require(component->setActive(false)==kResultOk,"original deactivate");
    require(component->terminate()==kResultOk,"original terminate");
    audio->release();
    component->release();
    return pcm;
}
Stereo product(const char* module,const Spec& spec,float rate,const Stereo& stimulus)
{
    Host host(module);
    require(host.recall(project(spec)),"product original-style default values recall");
    host.start(rate);
    auto pcm=render(*host.audio,rate,stimulus);
    host.close();
    return pcm;
}
}
int main(int argc,char** argv)
{
    if (argc!=3) return 2;
    try {
        Original original(argv[1]);
        unsigned compared=0,exact=0,minor=0,bad=0;
        for (float rate:{44100.f,48000.f,88200.f,96000.f}) {
            const auto stimulus=fixture(rate);
            for (const Spec& spec:cases) {
                try {
                    const auto baseline=reference(original,spec,rate,stimulus);
                    const auto got=product(argv[2],spec,rate,stimulus);
                    double sum=0.,rms=0.,max=0.,refEnergy=0.;
                    unsigned different=0,nonfiniteReference=0,nonfiniteProduct=0;
                    for (unsigned ch=0;ch<2;++ch)
                        for (unsigned i=0;i<got[ch].size();++i) {
                            const double a=baseline[ch][i], b=got[ch][i];
                            if (!std::isfinite(a)) {++nonfiniteReference;continue;}
                            if (!std::isfinite(b)) {++nonfiniteProduct;continue;}
                            const double diff=a-b;
                            different+=diff!=0;
                            sum+=diff*diff;
                            max=std::max(max,std::abs(diff));
                            refEnergy+=a*a;
                        }
                    rms=std::sqrt(sum/(2*got[0].size()));
                    compared++;
                    const bool well=!(nonfiniteReference||nonfiniteProduct);
                    exact+=well&&different==0;
                    minor+=well&&different!=0&&max<=1.e-6;
                    bad+=!well;
                    std::printf("SDK %s rate=%.0f unequal=%u max=%.9g rms=%.9g ref_rms=%.9g invalid_ref=%u invalid_product=%u\n",
                        spec.name,rate,different,max,rms,std::sqrt(refEnergy/(2*got[0].size())),
                        nonfiniteReference,nonfiniteProduct);
                } catch (const std::exception& e) {
                    ++bad;
                    std::fprintf(stderr,"SDK %s at %.0f: %s\n",spec.name,rate,e.what());
                }
            }
        }
        std::printf("SDK_RESULT completed=%u exact=%u minor_nonzero=%u material=%u invalid=%u DIAGNOSTIC_DEFAULT_PCM\n",
            compared,exact,minor,compared-exact-minor,bad);
        return bad!=0 || compared!=120;
    } catch (const std::exception& e) {
        std::fprintf(stderr,"%s\n",e.what());
        return 1;
    }
}
