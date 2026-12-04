
#include "pluginterfaces/base/ibstream.h"
#include "pluginterfaces/base/ipluginbase.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "pluginterfaces/vst/ivstprocesscontext.h"
#include "pluginterfaces/vst/ivstmessage.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include "pluginterfaces/gui/iplugview.h"
#include <dlfcn.h>
#include <array>
#include <bit>
#include <bitset>
#include <cmath>
#include <optional>
#include <vector>

#include <atomic>
#include <barrier>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <limits>
#include <chrono>
#include <random>
#include <numeric>
#include <ctime>
#include <stdexcept>
#include <string>
#include <thread>


using namespace Steinberg;
using namespace Steinberg::Vst;
static void require(bool b,const char* message) {
    if(!b)throw std::runtime_error(message);
}
static bool same(const TUID a,const TUID b){return std::memcmp(a,b,sizeof(TUID))==0;}
template<class Base>
struct Borrowed : Base {
    tresult PLUGIN_API queryInterface(const TUID id,void** obj) override {
        if(same(id,INLINE_UID_OF(FUnknown))){*obj=static_cast<FUnknown*>(this);return kResultOk;}
        *obj=nullptr;return kNoInterface;
    }
    uint32 PLUGIN_API addRef() override{return 1;}
    uint32 PLUGIN_API release() override{return 1;}
};

struct Stream final : Borrowed<IBStream> {
    std::vector<std::uint8_t> data;
    std::size_t pos{};
    bool shortWrite{};
    int maxRead=4096;
    bool failRead{};
    bool falseEof{};
    bool rejectSeek{};
    tresult PLUGIN_API queryInterface(const TUID id,void** obj)override {
        if(same(id,INLINE_UID_OF(IBStream))){*obj=static_cast<IBStream*>(this);return kResultOk;}
        return Borrowed::queryInterface(id,obj);
    }
    tresult PLUGIN_API read(void* target,int32 size,int32* got)override {
        if(size<0||pos>data.size())return kResultFalse;
        if(failRead&&pos>=17)return kInternalError;
        const auto n=std::min({data.size()-pos,static_cast<std::size_t>(size),static_cast<std::size_t>(maxRead)});
        if(n)std::memcpy(target,data.data()+pos,n);
        pos+=n;if(got)*got=static_cast<int32>(n);return !n&&falseEof?kResultFalse:kResultOk;
    }
    tresult PLUGIN_API write(void* from,int32 size,int32* written)override {
        if(size<0)return kResultFalse;
        const auto n=static_cast<std::size_t>(shortWrite&&size>0?size-1:size);
        if(pos+n>data.size())data.resize(pos+n);
        if(n)std::memcpy(data.data()+pos,from,n);
        pos+=n;if(written)*written=static_cast<int32>(n);return kResultOk;
    }
    tresult PLUGIN_API seek(int64 offset,int32 mode,int64* where)override {
        if(rejectSeek)return kResultFalse;
        if(mode==kIBSeekCur)offset+=static_cast<int64>(pos);
        else if(mode==kIBSeekEnd)offset+=static_cast<int64>(data.size());
        else if(mode!=kIBSeekSet)return kResultFalse;
        if(offset<0||offset>static_cast<int64>(data.size()))return kResultFalse;
        pos=static_cast<std::size_t>(offset);if(where)*where=offset;return kResultOk;
    }
    tresult PLUGIN_API tell(int64* where)override {
        *where=static_cast<int64>(pos);return kResultOk;
    }
};

struct Point {int32 offset; ParamValue value;};
struct Queue final : Borrowed<IParamValueQueue> {
    ParamID id{};
    std::vector<Point> points;

    ParamID PLUGIN_API getParameterId()override{return id;}
    int32 PLUGIN_API getPointCount()override{return static_cast<int32>(points.size());}
    tresult PLUGIN_API getPoint(int32 index,int32& offset,ParamValue& value)override {
        if(index<0||static_cast<std::size_t>(index)>=points.size())return kResultFalse;
        const auto p=points.at(static_cast<std::size_t>(index));offset=p.offset;value=p.value;return kResultOk;
    }
    tresult PLUGIN_API addPoint(int32,ParamValue,int32&)override{return kNotImplemented;}
};

struct Changes final : Borrowed<IParameterChanges> {
    std::vector<Queue*> queues;
    std::optional<int32> reported;
    int queried=0;
    int32 PLUGIN_API getParameterCount()override{return reported.value_or(static_cast<int32>(queues.size()));}
    IParamValueQueue* PLUGIN_API getParameterData(int32 i)override{++queried;return static_cast<std::size_t>(i)<queues.size()?queues[static_cast<std::size_t>(i)]:nullptr;}
    IParamValueQueue* PLUGIN_API addParameterData(const ParamID&,int32&)override{return nullptr;}
};

template<class T>
static T* query(FUnknown* source,const TUID id){
    void* raw=nullptr;require(source->queryInterface(id,&raw)==kResultOk&&raw,"query interface");return static_cast<T*>(raw);
}

struct Host {
    void* library{};
    bool (*moduleExit)(){};
    IPluginFactory* factory{};
    IComponent* component{};
    IAudioProcessor* audio{};
    IEditController* controller{};
    IConnectionPoint* componentConnection{};
    IConnectionPoint* controllerConnection{};
    ParamID lane{}, master{}, bypass{}, second{};
    std::vector<ParamID> allLanes;
    bool active=false;
    std::vector<ParameterInfo> metadata;

    explicit Host(const char* path) {
        library=dlopen(path,RTLD_NOW|RTLD_LOCAL);
        if(!library)throw std::runtime_error(dlerror());
        auto moduleEntry=reinterpret_cast<bool(*)(void*)>(dlsym(library,"ModuleEntry"));
        moduleExit=reinterpret_cast<bool(*)()>(dlsym(library,"ModuleExit"));
        const auto getFactory=reinterpret_cast<IPluginFactory*(*)()>(dlsym(library,"GetPluginFactory"));
        require(moduleEntry&&moduleExit&&getFactory&&moduleEntry(library),"VST3 module entry");
        factory=getFactory();require(factory,"factory");
        for(int32 i=0;i<factory->countClasses();++i){
            PClassInfo info{};
            require(factory->getClassInfo(i,&info)==kResultOk,"class info");
            if(std::string_view(info.category)==kVstAudioEffectClass){
                void* raw=nullptr;
                require(factory->createInstance(info.cid,INLINE_UID_OF(IComponent),&raw)==kResultOk,"component factory");
                component=static_cast<IComponent*>(raw);break;
            }
        }
        require(component&&component->initialize(nullptr)==kResultOk,"initialize component");
        audio=query<IAudioProcessor>(component,INLINE_UID_OF(IAudioProcessor));
        TUID ccid{};
        void* raw=nullptr;
        require(component->getControllerClassId(ccid)==kResultOk&&factory->createInstance(ccid,INLINE_UID_OF(IEditController),&raw)==kResultOk,"controller factory");
        controller=static_cast<IEditController*>(raw);
        require(controller->initialize(nullptr)==kResultOk,"initialize controller");
        componentConnection=query<IConnectionPoint>(component,INLINE_UID_OF(IConnectionPoint));
        controllerConnection=query<IConnectionPoint>(controller,INLINE_UID_OF(IConnectionPoint));
        require(componentConnection->connect(controllerConnection)==kResultOk&&controllerConnection->connect(componentConnection)==kResultOk,"connect");
        unsigned found=0;
        for(int32 i=0;i<controller->getParameterCount();++i){
            ParameterInfo info{};
            require(controller->getParameterInfo(i,info)==kResultOk,"parameter info");
            metadata.push_back(info);
            const std::u16string_view title(info.title);
            if(title.starts_with(u"Automation "))allLanes.push_back(info.id);
            if(title==u"Slot 1 P3"){lane=info.id;++found;}
            if(title==u"Slot 4 P3"){second=info.id;++found;}
            if(title==u"Master Mix"){master=info.id;++found;}
            if(title==u"Host Bypass"){bypass=info.id;++found;}
        }
        require(found==4&&metadata.size()==450,"discover 450 independent parameters");
        SpeakerArrangement stereo=SpeakerArr::kStereo;
        require(audio->setBusArrangements(&stereo,1,&stereo,1)==kResultOk,"negotiate stereo");
        require(component->activateBus(kAudio,kInput,0,true)==kResultOk&&component->activateBus(kAudio,kOutput,0,true)==kResultOk,"activate audio buses");
    }
    void start() {
        ProcessSetup setup{kRealtime,kSample32,512,48000.};
        require(audio->setupProcessing(setup)==kResultOk,"setup");
        require(component->setActive(true)==kResultOk&&audio->setProcessing(true)==kResultOk,"activate");
        active=true;
        require(audio->getLatencySamples()==0,"no hidden fixed buffering");
    }
    void close() {
        if(active) {
            require(audio->setProcessing(false)==kResultOk,"stop");
            require(component->setActive(false)==kResultOk,"deactivate");
        }
        componentConnection->disconnect(controllerConnection);
        controllerConnection->disconnect(componentConnection);
        componentConnection->release();
        controllerConnection->release();
        require(controller->terminate()==kResultOk&&component->terminate()==kResultOk,"terminate");
        controller->release();
        audio->release();
        component->release();
        factory->release();
        require(moduleExit(),"module exit");
        dlclose(library);
    }
    Stream state() {
        Stream s;
        require(component->getState(&s)==kResultOk,"state read");
        return s;
    }
    bool recall(Stream s) {
        return component->setState(&s)==kResultOk;
    }
    std::array<float,256> run(IParameterChanges* edits=nullptr) {
        std::array<float,256> out{};
        std::array<float,128> l{},r{},a{},b{};
        l.fill(.25f);r.fill(-.5f);
        float* inputs[]={l.data(),r.data()};
        float* outputs[]={a.data(),b.data()};
        AudioBusBuffers from{},to{};
        from.numChannels=to.numChannels=2;
        from.channelBuffers32=inputs;
        to.channelBuffers32=outputs;
        ProcessData d;
        d.numSamples=128;
        d.numInputs=d.numOutputs=1;
        d.inputs=&from;d.outputs=&to;
        d.inputParameterChanges=edits;
        require(audio->process(d)==kResultOk,"audio render");
        for(unsigned i=0;i<128;++i){out[2*i]=a[i];out[2*i+1]=b[i];}
        return out;
    }
};

static constexpr std::uint32_t magic=0x3152444d;
void encode32(Stream& stream,std::uint32_t value) {
    for(unsigned i=0;i<4;++i)
        stream.data.push_back(static_cast<std::uint8_t>(value>>(i*8)));
}
void encodeFloat(Stream& stream,float value) {
    encode32(stream,std::bit_cast<std::uint32_t>(value));
}
std::uint32_t crc32(const std::vector<std::uint8_t>& data) {
    const auto polynomial=std::bitset<32>(0xedb88320u);
    std::bitset<32> reg(0xffffffffu);
    for(auto byte:data) {
        for(unsigned bit=0;bit<8;++bit) {
            bool feedback=reg[0]!=((byte>>bit)&1);
            reg>>=1;
            if(feedback)reg^=polynomial;
        }
    }
    return static_cast<std::uint32_t>(~reg.to_ulong());
}
Stream project(float first,float second,bool reverse=false) {
    Stream s;
    encode32(s,magic);
    encode32(s,920);
    encodeFloat(s,1.f);
    encodeFloat(s,0.f);
    encode32(s,9);
    encode32(s,2);
    const auto row=[&](unsigned bank,float gain) {
        s.data.push_back(0); // Overdrive
        s.data.push_back(static_cast<std::uint8_t>(bank));
        for(unsigned k=0;k<14;++k)encodeFloat(s,k==2?gain:0.f);
    };
    if(reverse){row(3,second);row(0,first);}else{row(0,first);row(3,second);}
    encode32(s,crc32(s.data));
    s.maxRead=7;
    return s;
}
void expect(const std::array<float,256>& pcm,float gain) {
    for(unsigned i=0;i<128;++i)
        require(std::abs(pcm[2*i]-.25f*gain)<2.e-6f&&std::abs(pcm[2*i+1]+.5f*gain)<2.e-6f,
                "complete stereo PCM mismatch");
}
int main(int argc,char** argv) {
    try {
        require(argc==2,"pass shared VST3 module path");
        Host a(argv[1]);
        auto dry=project(.5f,.5f);
        require(a.recall(dry),"7-byte fragmented project restore");
        a.start();
        expect(a.run(),1.f);
        Queue q;
        q.id=a.lane;
        q.points={{0,.75}};
        Changes edits;
        edits.queues.push_back(&q);
        expect(a.run(&edits),std::sqrt(10.f));
        require(a.state().data==project(.75f,.5f).data,"host setter serialized only intended slot");
        require(a.recall(project(.75f,.5f,true)),"project reorder recall");
        expect(a.run(),std::sqrt(10.f));
        q.id=a.second;
        q.points={{0,.25}};
        expect(a.run(&edits),1.f);
        const auto stable=a.state().data;
        require(stable==project(.75f,.25f,true).data,"slot identities survive reorder");
        auto invalid=project(.5f,.5f);
        invalid.data.back()^=1;
        require(!a.recall(invalid),"CRC failure must be public VST3 rejection");
        require(a.state().data==stable,"rejected recall must retain state");
        expect(a.run(),1.f);
        Stream brokenWrite;
        brokenWrite.shortWrite=true;
        require(a.component->getState(&brokenWrite)!=kResultOk,"short-success write must be rejected");
        auto unknown=project(.5f,.5f);
        unknown.data.resize(unknown.data.size()-4);
        unknown.data[24]=0xff;
        encode32(unknown,crc32(unknown.data));
        require(!a.recall(unknown)&&a.state().data==stable,"valid format with unknown module rejected atomically");
        a.close();
        Host fresh(argv[1]);
        Stream valid;
        valid.data=stable;
        require(fresh.recall(valid),"restore saved project on independent component");
        fresh.start();
        expect(fresh.run(),1.f);
        fresh.close();
        std::puts("Public state/PCM, automation slot identity, short-write, invalid CRC and invalid module verified");
        return 0;
    } catch (const std::exception& e) {
        std::fprintf(stderr,"%s\n",e.what());
        return 1;
    }
}
