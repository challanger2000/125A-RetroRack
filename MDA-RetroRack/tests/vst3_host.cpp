
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#endif
#include "pluginterfaces/base/ibstream.h"
#include "pluginterfaces/base/ipluginbase.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "pluginterfaces/vst/ivstprocesscontext.h"
#include "pluginterfaces/vst/ivstmessage.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include "pluginterfaces/gui/iplugview.h"
#if defined(_WIN32)
#include <windows.h>
#include <filesystem>
#else
#include <dlfcn.h>
#include <X11/Xlib.h>
#undef Status
#endif
#include "LooplexHostOracle.hpp"
#include "BeatBoxHostOracle.hpp"
#include "../src/CallbackTiming.hpp"
#include <string_view>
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
struct ProcessRejected : std::runtime_error { using std::runtime_error::runtime_error; };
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
    bool terminalEof{};
    bool rejectSeek{};
    std::function<void()> onRead,onSeek,onQuery;
    tresult PLUGIN_API queryInterface(const TUID id,void** obj)override {
        if(onQuery){auto callback=std::move(onQuery);callback();}
        if(same(id,INLINE_UID_OF(IBStream))){*obj=static_cast<IBStream*>(this);return kResultOk;}
        return Borrowed::queryInterface(id,obj);
    }
    tresult PLUGIN_API read(void* target,int32 size,int32* got)override {
        if(onRead){auto callback=std::move(onRead);callback();}
        if(size<0||pos>data.size())return kResultFalse;
        if(failRead&&pos>=17)return kInternalError;
        const auto n=std::min({data.size()-pos,static_cast<std::size_t>(size),static_cast<std::size_t>(maxRead)});
        if(n)std::memcpy(target,data.data()+pos,n);
        pos+=n;if(got)*got=static_cast<int32>(n);return (!n&&falseEof)||(terminalEof&&pos==data.size())?kResultFalse:kResultOk;
    }
    tresult PLUGIN_API write(void* from,int32 size,int32* written)override {
        if(size<0)return kResultFalse;
        const auto n=static_cast<std::size_t>(shortWrite&&size>0?size-1:size);
        if(pos+n>data.size())data.resize(pos+n);
        if(n)std::memcpy(data.data()+pos,from,n);
        pos+=n;if(written)*written=static_cast<int32>(n);return kResultOk;
    }
    tresult PLUGIN_API seek(int64 offset,int32 mode,int64* where)override {
        if(onSeek){auto callback=std::move(onSeek);callback();}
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
    std::function<void(int32)> onPoint;

    ParamID PLUGIN_API getParameterId()override{return id;}
    int32 PLUGIN_API getPointCount()override{return static_cast<int32>(points.size());}
    tresult PLUGIN_API getPoint(int32 index,int32& offset,ParamValue& value)override {
        if(index<0||static_cast<std::size_t>(index)>=points.size())return kResultFalse;
        if(onPoint)onPoint(index);
        const auto p=points.at(static_cast<std::size_t>(index));offset=p.offset;value=p.value;return kResultOk;
    }
    tresult PLUGIN_API addPoint(int32,ParamValue,int32&)override{return kNotImplemented;}
};

struct Changes final : Borrowed<IParameterChanges> {
    std::vector<Queue*> queues;
    std::optional<int32> reported;
    int queried=0;
    std::function<void(int32)> onData;
    int32 PLUGIN_API getParameterCount()override{return reported.value_or(static_cast<int32>(queues.size()));}
    IParamValueQueue* PLUGIN_API getParameterData(int32 i)override{++queried;if(onData)onData(i);return static_cast<std::size_t>(i)<queues.size()?queues[static_cast<std::size_t>(i)]:nullptr;}
    IParamValueQueue* PLUGIN_API addParameterData(const ParamID&,int32&)override{return nullptr;}
};

template<class T>
static T* query(FUnknown* source,const TUID id){
    void* raw=nullptr;require(source->queryInterface(id,&raw)==kResultOk&&raw,"query interface");return static_cast<T*>(raw);
}

struct Host {
#if defined(_WIN32)
    HMODULE library{};
#else
    void* library{};
#endif
    bool (*moduleExit)(){};
    IPluginFactory* factory{};
    IComponent* component{};
    IAudioProcessor* audio{};
    IEditController* controller{};
    IConnectionPoint* componentConnection{};
    IConnectionPoint* controllerConnection{};
    ParamID lane{}, master{}, bypass{}, second{}, trim{};
    std::vector<ParamID> allLanes;
    bool active=false;
    std::vector<ParameterInfo> metadata;

    explicit Host(const char* path) {
#if defined(_WIN32)
        library=LoadLibraryW(std::filesystem::path(path).c_str());
        require(library!=nullptr,"LoadLibraryW");
        auto moduleEntry=reinterpret_cast<bool(*)()>(GetProcAddress(library,"InitDll"));
        moduleExit=reinterpret_cast<bool(*)()>(GetProcAddress(library,"ExitDll"));
        const auto getFactory=reinterpret_cast<IPluginFactory*(PLUGIN_API*)()>(GetProcAddress(library,"GetPluginFactory"));
        require(moduleEntry&&moduleExit&&getFactory&&moduleEntry(),"VST3 InitDll");
#else
        library=dlopen(path,RTLD_NOW|RTLD_LOCAL);
        if(!library)throw std::runtime_error(dlerror());
        auto moduleEntry=reinterpret_cast<bool(*)(void*)>(dlsym(library,"ModuleEntry"));
        moduleExit=reinterpret_cast<bool(*)()>(dlsym(library,"ModuleExit"));
        const auto getFactory=reinterpret_cast<IPluginFactory*(*)()>(dlsym(library,"GetPluginFactory"));
        require(moduleEntry&&moduleExit&&getFactory&&moduleEntry(library),"VST3 module entry");
#endif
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
            // Independent calculation from the stable public ID contract:
            // JUCE's uint32 polynomial hash, Studio One 31-bit mask.
            const auto stableKey="mda.v1."+std::to_string(i);
            std::uint32_t expectedId=0;
            for(unsigned char c:stableKey)expectedId=expectedId*31u+c;
            expectedId&=0x7fffffffu;
            require(info.id==expectedId,"stable VST3 parameter identity");
            for(const auto& previous:metadata)
                require(previous.id!=info.id,"unique VST3 parameter identity");
            metadata.push_back(info);
            const std::u16string_view title(info.title);
            if(title.starts_with(u"Automation "))allLanes.push_back(info.id);
            if(title==u"Slot 1 P3"){lane=info.id;++found;}
            if(title==u"Slot 4 P3"){second=info.id;++found;}
            if(title==u"Master Mix"){master=info.id;++found;}
            if(title==u"Host Bypass"){bypass=info.id;++found;}
            if(title==u"Output Trim"){trim=info.id;++found;}
        }
        require(found==5&&metadata.size()==451,"discover 451 independent parameters");
        SpeakerArrangement stereo=SpeakerArr::kStereo;
        require(audio->setBusArrangements(&stereo,1,&stereo,1)==kResultOk,"negotiate stereo");
        require(component->activateBus(kAudio,kInput,0,true)==kResultOk&&component->activateBus(kAudio,kOutput,0,true)==kResultOk,"activate audio buses");
    }
    void start(double rate=48000.,int32 mode=kRealtime) {
        ProcessSetup setup{mode,kSample32,512,rate};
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
#if defined(_WIN32)
        require(FreeLibrary(library)!=0,"FreeLibrary");
#else
        dlclose(library);
#endif
    }
    Stream state() {
        Stream s;
        require(component->getState(&s)==kResultOk,"state read");
        return s;
    }
    bool recall(Stream s) {
        return component->setState(&s)==kResultOk;
    }
    std::array<float,256> run(IParameterChanges* edits=nullptr,float left=.25f,float right=-.5f) {
        std::array<float,256> out{};
        std::array<float,128> l{},r{},a{},b{};
        l.fill(left);r.fill(right);
        a.fill(std::numeric_limits<float>::quiet_NaN());
        b.fill(std::numeric_limits<float>::quiet_NaN());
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
        if(audio->process(d)!=kResultOk)throw ProcessRejected("audio render");
        for(unsigned i=0;i<128;++i){
            require(std::isfinite(a[i])&&std::isfinite(b[i]),"audio render unwritten or nonfinite PCM");
            out[2*i]=a[i];out[2*i+1]=b[i];
        }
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
#if !defined(_WIN32)
unsigned childCount(Display* display,Window parent) {
    Window root{}, actualParent{}, *children=nullptr;
    unsigned count{};
    require(XQueryTree(display,parent,&root,&actualParent,&children,&count)!=0,"editor child count");
    if(children)XFree(children);
    return count;
}

void editorTest(const char* module) {
    auto* display=XOpenDisplay(nullptr);
    require(display,"X11 host requires a display");
    for(const char* name:{"WM_PROTOCOLS","WM_TAKE_FOCUS","WM_DELETE_WINDOW","WM_CHANGE_STATE","WM_STATE",
                         "_NET_WM_PING","_NET_WM_WINDOW_TYPE","_NET_WM_STATE","_NET_WM_STATE_HIDDEN",
                         "_NET_WM_STATE_MAXIMIZED_HORZ","_NET_WM_STATE_MAXIMIZED_VERT","_NET_FRAME_EXTENTS",
                         "_NET_WORKAREA","_MOTIF_WM_HINTS","_WIN_HINTS","KWM_WIN_DECORATION",
                         "_KDE_NET_WM_WINDOW_TYPE_OVERRIDE","_NET_WM_ALLOWED_ACTIONS",
                         "_NET_WM_WINDOW_TYPE_NORMAL","_NET_WM_WINDOW_TYPE_COMBO"})
        XInternAtom(display,name,False);
    const auto parent=XCreateSimpleWindow(display,DefaultRootWindow(display),10,10,1200,800,0,0,0);
    XMapWindow(display,parent);
    XSync(display,False);
    Host h(module);
    require(h.recall(project(.75f,.5f)),"editor host initial state");
    h.start();
    std::atomic<bool> audioGood=true;
    std::atomic<unsigned> calls=0;
    std::jthread audio([&](std::stop_token stop) {
        try {
            while(!stop.stop_requested()) {
                expect(h.run(),std::sqrt(10.f));
                ++calls;
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        } catch(...) { audioGood=false; }
    });
    for(int i=0;i<20;++i) {
        auto* view=h.controller->createView(ViewType::kEditor);
        require(view,"construct editor");
        ViewRect before{};
        require(view->getSize(&before)==kResultOk&&before.getWidth()>0,"editor size");
        require(view->attached(reinterpret_cast<void*>(parent),kPlatformTypeX11EmbedWindowID)==kResultOk,"editor attach");
        XSync(display,False);
        require(childCount(display,parent)==1,"one embedded child");
        const auto w=i%2==0?1012:920;
        ViewRect resized{0,0,w,w*600/920};
        require(view->onSize(&resized)==kResultOk,"editor onSize");
        ViewRect after{};
        require(view->getSize(&after)==kResultOk&&after.getWidth()==w,"resized width");
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
        require(view->removed()==kResultOk,"editor remove");
        view->release();
        XSync(display,False);
        require(childCount(display,parent)==0,"parent child must be removed");
    }
    audio.request_stop();
    audio.join();
    require(audioGood&&calls>20,"audio alongside editor");
    require(h.state().data==project(.75f,.5f).data,"A/B resize returns initial width and intact project");
    h.close();
    XDestroyWindow(display,parent);
    XCloseDisplay(display);
    std::printf("20 X11 lifecycle and resize cycles alongside %u full stereo callbacks\n",calls.load());
}


#endif

#if defined(_WIN32)
// Actual native HWND attachment and resize on the message thread, alongside
// a separately owned audio processing thread. No physical ASIO claim.
static void nativeEditorTest(const char* module){
    const auto parent=CreateWindowExW(0,L"STATIC",L"MDA editor fixture",
        WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,20,20,1200,850,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    require(parent!=nullptr,"create native parent");
    ShowWindow(parent,SW_SHOWNOACTIVATE);
    auto pump=[](unsigned milliseconds){
        const auto until=std::chrono::steady_clock::now()+std::chrono::milliseconds(milliseconds);
        do{
            MSG msg{};
            while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageW(&msg);}
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }while(std::chrono::steady_clock::now()<until);
    };
    Host h(module);require(h.recall(project(.75f,.5f)),"editor host initial state");h.start();
    std::atomic<bool> good=true;std::atomic<unsigned> calls=0;
    std::jthread audio([&](std::stop_token stop){
        try{while(!stop.stop_requested()){expect(h.run(),std::sqrt(10.f));++calls;std::this_thread::sleep_for(std::chrono::milliseconds(1));}}
        catch(...){good=false;}
    });
    for(int i=0;i<10;++i){
        auto* view=h.controller->createView(ViewType::kEditor);
        require(view!=nullptr,"create native editor");
        require(view->isPlatformTypeSupported(kPlatformTypeHWND)==kResultOk,"HWND supported");
        ViewRect before{};require(view->getSize(&before)==kResultOk&&before.getWidth()>0,"native editor initial size");
        require(view->attached(parent,kPlatformTypeHWND)==kResultOk,"HWND attach");
        pump(50);
        require(GetWindow(parent,GW_CHILD)!=nullptr,"editor child exists");
        int width=i%2==0?1012:920;ViewRect resized{0,0,width,width*600/920};
        require(view->onSize(&resized)==kResultOk,"native editor resize");
        pump(70);
        ViewRect after{};require(view->getSize(&after)==kResultOk&&after.getWidth()==width,"native resized width");
        require(view->removed()==kResultOk,"native editor detach");view->release();pump(30);
        require(GetWindow(parent,GW_CHILD)==nullptr,"native editor detached child");
    }
    audio.request_stop();audio.join();
    require(good&&calls>20,"native editor concurrent audio");
    require(h.state().data==project(.75f,.5f).data,"native editor resize and state intact");
    h.close();DestroyWindow(parent);
    std::printf("NATIVE_EDITOR cycles=10 stereo_callbacks=%u PASS\n",calls.load());
}
#endif

static Stream looplexProject(){
    Stream loop;
    encode32(loop,magic);encode32(loop,920);
    encodeFloat(loop,1.f);encodeFloat(loop,0.f);
    encode32(loop,1);encode32(loop,1);
    loop.data.push_back(32);loop.data.push_back(0);
    for(unsigned k=0;k<14;++k)
        encodeFloat(loop,k==3||k==5||k==6?1.f:k==4?.5f:0.f);
    encode32(loop,crc32(loop.data));return loop;
}

// Independent fixture transformation for the added trim field. Keep the
// existing recorded payload and its identity exactly; rebuild both CRCs.
static Stream trimmedFixture(const Stream& original,float trim){
    const auto word=[](const std::uint8_t* p){
        return std::uint32_t(p[0])|(std::uint32_t(p[1])<<8)|(std::uint32_t(p[2])<<16)|(std::uint32_t(p[3])<<24);
    };
    require(original.data.size()>=28,"trim fixture length");
    const auto version=word(original.data.data());
    const bool envelope=version==0x3252444du||version==0x3352444du;
    const auto configSize=envelope?word(original.data.data()+4):std::uint32_t(original.data.size());
    const auto start=envelope?12u:0u;
    require(configSize>=28&&start+configSize<=original.data.size(),"trim fixture configuration");
    Stream config;
    config.data.assign(original.data.begin()+start,original.data.begin()+start+configSize-4);
    require(config.data[3]==0x31||config.data[3]==0x34,"trim fixture legacy configuration");
    config.data[3]=config.data[3]==0x34?0x36:0x35;
    encodeFloat(config,trim);encode32(config,crc32(config.data));
    if(!envelope)return config;
    Stream s;encode32(s,version);encode32(s,std::uint32_t(config.data.size()));
    encode32(s,word(original.data.data()+8));
    s.data.insert(s.data.end(),config.data.begin(),config.data.end());
    s.data.insert(s.data.end(),original.data.begin()+start+configSize,original.data.end()-4);
    encode32(s,crc32(s.data));s.maxRead=13;return s;
}
static void untrimForOracle(std::array<float,256>& pcm,float gain){
    for(auto& word:pcm)word/=gain;
}
static void looplexRecallTest(const char* module){
    namespace oracle=looplex_host_oracle;
    auto config=looplexProject();Stream saved;
    {
        Host h(module);require(h.recall(config),"recording project");h.start(oracle::rate);
        Queue q;q.id=h.lane;q.points={{0,1.}};
        Changes change;change.queues.push_back(&q);
        for(unsigned block=0;block<oracle::blocks;++block){
            auto pcm=h.run(block==0?&change:nullptr,oracle::left(block),oracle::right(block));
            for(unsigned i=0;i<oracle::blockFrames;++i)
                require(pcm[2*i]==oracle::left(block)&&pcm[2*i+1]==oracle::right(block),"record monitoring mismatch");
        }
        q.points={{0,0.}};const auto first=h.run(&change,0,0);
        // Active component, no callbacks during getState.
        saved=h.state();require(oracle::valid(saved.data,config.data),"active idle state: invalid recorded PCM");
        require(oracle::playback(saved.data,first,0),"first recorded playback block");
        std::atomic<bool> good=true;std::atomic<unsigned> calls=0;
        std::jthread audio([&](std::stop_token stop){
            try{
                unsigned block=1;
                while(!stop.stop_requested()){
                    require(oracle::playback(saved.data,h.run(nullptr,0,0),block++),"concurrent playback");
                    ++calls;std::this_thread::sleep_for(std::chrono::milliseconds(1));
                }
            }catch(...){good=false;}
        });
        const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(2);
        while(!calls.load()&&good.load()&&std::chrono::steady_clock::now()<deadline)std::this_thread::yield();
        require(calls.load()>0&&good.load(),"audio worker did not start");
        auto live=h.state();audio.request_stop();audio.join();
        require(good.load()&&live.data==saved.data,"live save changed PCM");
        Stream shortWrite;shortWrite.shortWrite=true;
        require(h.component->getState(&shortWrite)!=kResultOk,"short write accepted");
        require(h.audio->setProcessing(false)==kResultOk,"stop processing");
        require(h.state().data==saved.data,"stopped but active save");
        require(h.component->setActive(false)==kResultOk,"deactivate");h.active=false;
        require(h.state().data==saved.data,"inactive save");
        h.close();
    }
    {
        Host fresh(module);saved.maxRead=13;
        require(fresh.recall(saved),"cold fragmented recall");
        require(fresh.state().data==saved.data,"cold save converted original rate");
        fresh.start(oracle::rate);
        for(unsigned block=0;block<2*oracle::blocks;++block)
            require(oracle::playback(saved.data,fresh.run(nullptr,0,0),block),"cold recall playback mismatch");
        // Recall the exact same recorded PCM with an independent MDR5
        // configuration and verify the actual attenuated output.
        const auto trimmed=trimmedFixture(saved,.75f);
        require(fresh.recall(trimmed)&&fresh.state().data==trimmed.data,"trimmed Looplex recorded state");
        for(unsigned block=0;block<2*oracle::blocks;++block){
            auto pcm=fresh.run(nullptr,0,0);
            const auto base=2*(block%oracle::blocks)*oracle::blockFrames;
            for(unsigned i=0;i<pcm.size();++i)
                require(std::abs(pcm[i]-.1f*float(oracle::sample(saved.data,base+i))/32768.f)<1e-7f,
                        "trimmed Looplex actual PCM");
        }
        require(fresh.recall(saved)&&fresh.state().data==saved.data,"restore legacy Looplex unity");
        auto corrupt=saved;corrupt.data.back()^=1;
        require(!fresh.recall(corrupt),"bad CRC accepted");
        auto truncated=saved;truncated.data.pop_back();
        require(!fresh.recall(truncated),"truncated PCM accepted");
        require(fresh.state().data==saved.data,"failed load changed valid recording");
        require(oracle::playback(saved.data,fresh.run(nullptr,0,0),0),"failed load changed audio");
        require(fresh.audio->setProcessing(false)==kResultOk&&fresh.component->setActive(false)==kResultOk,"deactivate restored recording");
        fresh.active=false;fresh.start(oracle::rate);
        require(oracle::playback(saved.data,fresh.run(nullptr,0,0),0),"reactivated playback mismatch");
        require(fresh.recall(config),"fresh legacy project");
        require(fresh.run(nullptr,0,0)==std::array<float,256>{},"legacy recall retained old recording");
        fresh.close();
    }
    std::printf("Public Looplex: %zu bytes, active/idle/inactive saves, cold reopen, %u replayed frames, rollback and restart PASS\n",saved.data.size(),2*oracle::frames);
}

static Stream beatBoxProject(){
    Stream s;encode32(s,magic);encode32(s,920);encodeFloat(s,1.f);encodeFloat(s,0.f);
    encode32(s,1);encode32(s,1);s.data.push_back(30);s.data.push_back(0);
    for(unsigned k=0;k<14;++k)encodeFloat(s,k==2||k==5||k==8?.5f:0.f);
    encode32(s,crc32(s.data));return s;
}
static void beatBoxRecallTest(const char* module){
    namespace oracle=beatbox_host_oracle;
    const auto config=beatBoxProject();Stream recorded,migrated;
    auto play=[&](Host& host,const Stream& state,float rate){
        oracle::Kit kit;require(oracle::inspect(state.data,config.data,rate,kit),"invalid recorded BeatBox state");
        for(unsigned first=0;first<kit.length+256;first+=128)
            require(oracle::playback(kit,host.run(nullptr,0,0),first),"BeatBox playback mismatch");
    };
    {
        Host h(module);require(h.recall(config),"BeatBox legacy project");h.start(48000);
        Queue q;bool found=false;
        for(const auto& info:h.metadata)if(std::u16string_view(info.title)==u"Slot 1 P11"){q.id=info.id;found=true;}
        require(found,"BeatBox record parameter identity");
        Changes changes;changes.queues.push_back(&q);
        for(unsigned voice=0;voice<3;++voice){
            q.points={{0,voice==0?.5:voice==1?.7:1.}};
            for(unsigned block=0;block<oracle::blocks;++block){
                const auto l=oracle::left(voice,block),r=oracle::right(voice,block);
                auto pcm=h.run(block==0?&changes:nullptr,l,r);
                for(float value:pcm)require(value==.5f*(l+r),"BeatBox record monitor");
            }
        }
        q.points={{0,0.}};auto first=h.run(&changes,0,0);
        recorded=h.state();oracle::Kit kit;
        require(oracle::inspect(recorded.data,config.data,48000,kit),"BeatBox active idle recorded state");
        require(oracle::playback(kit,first,0),"BeatBox first playback");
        for(unsigned i=128;i<kit.length+256;i+=128)
            require(oracle::playback(kit,h.run(nullptr,0,0),i),"BeatBox remaining playback");
        std::atomic<bool> good=true;std::atomic<unsigned> calls=0;
        std::jthread worker([&](std::stop_token stop){
            try{
                while(!stop.stop_requested()){
                    require(h.run(nullptr,0,0)==std::array<float,256>{},"BeatBox finished kit must be silent");
                    ++calls;std::this_thread::sleep_for(std::chrono::milliseconds(1));
                }
            }catch(...){good=false;}
        });
        auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(2);
        while(!calls.load()&&good.load()&&std::chrono::steady_clock::now()<deadline)std::this_thread::yield();
        require(calls.load()>0&&good.load(),"BeatBox worker startup");
        auto live=h.state();worker.request_stop();worker.join();
        require(good.load()&&live.data==recorded.data,"BeatBox concurrent save");
        auto stop=[&]{
            require(h.audio->setProcessing(false)==kResultOk&&h.component->setActive(false)==kResultOk,"BeatBox deactivate");
            h.active=false;
        };
        stop();require(h.state().data==recorded.data,"BeatBox inactive save");
        h.start(48000);require(h.state().data==recorded.data,"BeatBox same-rate retention");play(h,recorded,48000);
        stop();h.start(96000);migrated=h.state();play(h,migrated,96000);
        h.close();
    }
    {
        Host h(module);recorded.maxRead=13;
        require(h.recall(recorded)&&h.state().data==recorded.data,"BeatBox fragmented cold recall");
        h.start(48000);play(h,recorded,48000);
        const auto trimmed=trimmedFixture(recorded,.75f);
        require(h.recall(trimmed)&&h.state().data==trimmed.data,"trimmed BeatBox recorded kit");
        oracle::Kit kit;
        require(oracle::inspect(recorded.data,config.data,48000,kit),"independent BeatBox kit");
        for(unsigned first=0;first<kit.length+256;first+=128){
            auto pcm=h.run(nullptr,0,0);
            untrimForOracle(pcm,.1f);
            require(oracle::playback(kit,pcm,first),"trimmed BeatBox playback");
        }
        require(h.recall(recorded),"restore legacy BeatBox unity");play(h,recorded,48000);
        auto invalid=recorded;invalid.data.back()^=1;
        require(!h.recall(invalid)&&h.state().data==recorded.data,"BeatBox invalid CRC rollback");
        invalid=recorded;invalid.data.resize(invalid.data.size()-4);
        constexpr unsigned at=12+86+8+24;
        invalid.data[at]=0;invalid.data[at+1]=0;invalid.data[at+2]=0xc0;invalid.data[at+3]=0x7f;
        encode32(invalid,crc32(invalid.data));
        require(!h.recall(invalid)&&h.state().data==recorded.data,"BeatBox NaN with repaired CRC rollback");
        require(h.run(nullptr,0,0)==std::array<float,256>{},"BeatBox rollback changed playback");
        require(h.audio->setProcessing(false)==kResultOk&&h.component->setActive(false)==kResultOk,"BeatBox cold deactivate");
        h.active=false;h.start(96000);require(h.state().data==migrated.data,"BeatBox cold rate migration");play(h,migrated,96000);
        require(h.recall(recorded)&&h.state().data==migrated.data,"BeatBox active different-rate recall");play(h,migrated,96000);
        require(h.recall(config),"BeatBox legacy factory reset");
        auto factory=h.state();require(factory.data.size()>134&&oracle::word(factory.data.data()+114)==0,"BeatBox legacy reset must clear recorded mask");
        h.close();
    }
    std::printf("Public BeatBox: %zu/%zu byte states, recorded kit, idle/live/inactive saves, cold/same-rate/different-rate recall, PCM and rollback PASS\n",recorded.data.size(),migrated.data.size());
}

// Actual VST3 API timing; no host buffer preparation, allocation or
// statistic sorting inside the measured interval. Unpaced measurements
// are diagnostic, NOT an ASIO/realtime or complete sound-fidelity pass.
// Public VST3 all-effect integration, not an independent original DSP oracle.
// The parameter fixture uses the rack's explicit defaults only; no DSP kernel
// is used for expected audio. Repeat the same saved configuration and stimulus
// in the actual binary, and check dry bypass independently.
static void outputTrimTest(const char* module){
    auto configured=[](float trim){
        auto s=project(.75f,.5f);
        if(trim!=1.f){
            s.data.resize(s.data.size()-4);
            s.data[0]=0x4d;s.data[1]=0x44;s.data[2]=0x52;s.data[3]=0x35;
            encodeFloat(s,trim);encode32(s,crc32(s.data));
        }
        return s;
    };
    unsigned cases=0;
    for(double rate:{44100.,48000.,96000.}){
        Host h(module);require(h.recall(configured(1.f)),"legacy trim default");h.start(rate);
        expect(h.run(),std::sqrt(10.f));
        for(bool queued:{false,true})for(float v:{.75f,.5f,.25f,0.f,1.f}){
            const auto state=configured(v);
            require(h.recall(state),"trim recall");Changes empty;
            const double g=v==0.f?0.:std::pow(10.,4.*(double(v)-1.));
            expect(h.run(queued?&empty:nullptr),float(std::sqrt(10.)*g));
            require(h.state().data==state.data,"trim state round trip");
            ++cases;
        }
        require(h.recall(configured(.75f)),"trim bypass baseline");
        Queue q;q.id=h.bypass;q.points={{0,1.}};Changes changes;changes.queues={&q};
        expect(h.run(&changes),1.f);
        q.points={{0,0.}};expect(h.run(&changes),std::sqrt(10.f)*.1f);
        auto invalid=configured(.5f);invalid.data.resize(invalid.data.size()-8);
        encodeFloat(invalid,std::numeric_limits<float>::quiet_NaN());encode32(invalid,crc32(invalid.data));
        require(!h.recall(invalid),"invalid trim accepted");
        require(h.state().data==configured(.75f).data,"invalid trim rollback");
        // Offset-59 step, exact unchanged prefix, independent linear
        // amplitude slew and endpoint serialization. No trim at earlier
        // samples and no gain changes in the effect kernels themselves.
        require(h.recall(configured(1.f)),"trim automation baseline");
        q.id=h.trim;q.points={{58,1.},{59,.75}};
        const auto moving=h.run(&changes);
        const unsigned steps=unsigned(rate*.005);
        for(unsigned i=0;i<128;++i){
            const auto gain=i<59?1.:1.-.9*double(i-58)/steps;
            require(std::abs(moving[2*i]-.25*std::sqrt(10.)*gain)<3e-6&&
                    std::abs(moving[2*i+1]+.5*std::sqrt(10.)*gain)<3e-6,"trim automation offset/slew stereo PCM");
        }
        require(h.state().data==configured(.75f).data,"trim automation endpoint");
        for(unsigned i=0;i<5;++i)h.run();
        expect(h.run(),std::sqrt(10.f)*.1f);
        q.points={{0,.5}};
        ProcessData flush{};flush.inputParameterChanges=&changes;
        require(h.audio->process(flush)==kResultOk&&h.state().data==configured(.5f).data,"trim flush endpoint");
        const auto next=h.run();
        require(next[0]>.25f*std::sqrt(10.f)*.01f&&next[0]<.25f*std::sqrt(10.f)*.1f,"trim flush slew");
        h.close();
    }
    std::printf("OUTPUT_TRIM cases=%u unity mute attenuation bypass rollback PASS\n",cases);
}

static void masterRecallTest(const char* module){
    auto mixed=[](float mix){
        auto s=project(.75f,.5f);
        const auto bits=std::bit_cast<std::uint32_t>(mix);
        for(unsigned i=0;i<4;++i)s.data[8+i]=std::uint8_t(bits>>(8*i));
        s.data.resize(s.data.size()-4);encode32(s,crc32(s.data));
        return s;
    };
    const double wetGain=std::sqrt(10.);
    auto verify=[&](const std::array<float,256>& pcm,double mix){
        const double gain=1.+mix*(wetGain-1.);
        for(unsigned i=0;i<128;++i)
            require(std::abs(pcm[2*i]-.25*gain)<2e-6&&std::abs(pcm[2*i+1]+.5*gain)<2e-6,
                    "master recall first callback stereo PCM");
    };
    unsigned transitions=0,frames=0;
    for(double rate:{44100.,48000.,96000.}){
        Host h(module);require(h.recall(mixed(1.f)),"master initial recall");h.start(rate);
        verify(h.run(),1.);
        for(bool queued:{false,true})for(float target:{0.f,1.f,.25f,.75f,0.f,1.f}){
            require(h.recall(mixed(target)),"master project recall");
            Changes empty;
            verify(h.run(queued?&empty:nullptr),target);
            require(h.state().data==mixed(target).data,"master saved recall value");
            ++transitions;frames+=128;
        }
        // Live control must still slew, unlike a project recall.
        require(h.recall(mixed(0.f)),"master live initial");verify(h.run(),0.);
        require(h.controller->setParamNormalized(h.master,1.)==kResultOk,"live master edit");
        const auto moving=h.run();
        require(moving[0]>.25f&&moving[0]<.25f*wetGain,"master live smoothing first sample");
        const auto steps=unsigned(rate*.005);
        for(unsigned i=0;i<128;++i){
            const double mix=std::min(1.,double(i+1)/steps);
            require(std::abs(moving[2*i]-.25*(1.+mix*(wetGain-1.)))<3e-6,"master live smoothing trajectory");
        }
        for(unsigned i=0;i<5;++i)h.run();
        verify(h.run(),1.);
        h.close();
        // An edit between recall and first activation must win.
        Host cold(module);require(cold.recall(mixed(1.f)),"cold master recall");
        require(cold.controller->setParamNormalized(cold.master,.25)==kResultOk,"cold master edit");
        cold.start(rate);verify(cold.run(),.25);cold.close();++transitions;frames+=128;
    }
    std::printf("MASTER_RECALL transitions=%u frames=%u live_smoothing=PASS\n",transitions,frames);
}

static void callbackOwnershipTest(const char* module){
    using namespace std::chrono;
    unsigned cases=0;
    for(double rate:{44100.,48000.,96000.})for(bool queued:{false,true}){
        Host h(module);require(h.recall(project(.75f,.5f)),"ownership state");h.start(rate);
        Queue owner;owner.id=h.lane;owner.points={{0,.75}};Changes held;held.queues={&owner};
        std::atomic<bool> entered{},release{},done{},ownerOk{};
        owner.onPoint=[&](int32){
            entered.store(true);
            while(!release.load())std::this_thread::sleep_for(milliseconds(1));
        };
        std::thread primary([&]{
            try{expect(h.run(&held),std::sqrt(10.f));ownerOk.store(true);}catch(...){}
        });
        auto deadline=steady_clock::now()+seconds(5);
        while(!entered.load()&&steady_clock::now()<deadline)std::this_thread::sleep_for(milliseconds(1));
        if(!entered.load()){release.store(true);primary.join();h.close();throw std::runtime_error("owner queue entry missing");}
        std::array<float,128> l{},r{},a{},b{};
        l.fill(.25f);r.fill(-.5f);a.fill(123.f);b.fill(-321.f);
        float* in[]{l.data(),r.data()};float* out[]{a.data(),b.data()};
        AudioBusBuffers from{},to{};
        from.numChannels=to.numChannels=2;from.channelBuffers32=in;to.channelBuffers32=out;
        Queue q;q.id=h.lane;q.points={{0,.5}};Changes changes;changes.queues={&q};
        tresult result=kResultOk;
        std::thread contender([&]{
            ProcessData data{};data.processMode=kRealtime;data.symbolicSampleSize=kSample32;
            data.numSamples=128;data.numInputs=data.numOutputs=1;data.inputs=&from;data.outputs=&to;
            data.inputParameterChanges=queued?&changes:nullptr;
            result=h.audio->process(data);done.store(true);
        });
        deadline=steady_clock::now()+seconds(2);
        while(!done.load()&&steady_clock::now()<deadline)std::this_thread::sleep_for(milliseconds(1));
        const bool returnedWhileHeld=done.load();
        release.store(true);primary.join();contender.join();
        require(returnedWhileHeld,"competing callback waited for owner");
        require(result!=kResultOk&&changes.queried==0,"competing callback consumed automation");
        for(unsigned i=0;i<128;++i)require(a[i]==123.f&&b[i]==-321.f,"competing callback modified host buffers");
        require(ownerOk.load(),"owning callback audio changed");
        require(h.state().data==project(.75f,.5f).data,"competing callback changed state");
        expect(h.run(),std::sqrt(10.f));h.close();++cases;
    }
    std::printf("CALLBACK_OWNERSHIP cases=%u competing_callback_rejected_before_queue_or_buffer PASS\n",cases);
}

static void activationGuardTest(const char* module){
    unsigned rejected=0,flushes=0,valid=0;
    for(double rate:{44100.,48000.,96000.}){
        Host h(module);require(h.recall(project(.75f,.5f)),"activation fixture");
        ProcessSetup setup{kRealtime,kSample32,512,rate};
        require(h.audio->setupProcessing(setup)==kResultOk,"activation setup");
        for(int variant=0;variant<2;++variant){
            auto bad=setup;
            if(variant==0)bad.maxSamplesPerBlock=-1;else bad.processMode=-1;
            require(h.audio->setupProcessing(bad)!=kResultOk,"invalid setup accepted");++rejected;
        }
        auto inactive=[&]{
            std::array<float,128> l{},r{},a{},b{};
            l.fill(.25f);r.fill(-.5f);a.fill(123.f);b.fill(-321.f);
            float* in[]{l.data(),r.data()};float* out[]{a.data(),b.data()};
            AudioBusBuffers from{},to{};
            from.numChannels=to.numChannels=2;from.channelBuffers32=in;to.channelBuffers32=out;
            Queue q;q.id=h.lane;q.points={{0,.5}};Changes changes;changes.queues={&q};
            for(bool queued:{false,true}){
                const auto before=h.state();
                ProcessData data{};data.processMode=kRealtime;data.symbolicSampleSize=kSample32;
                data.numSamples=128;data.numInputs=data.numOutputs=1;data.inputs=&from;data.outputs=&to;
                data.inputParameterChanges=queued?&changes:nullptr;
                require(h.audio->process(data)!=kResultOk,"inactive audio accepted");
                require(h.state().data==before.data,"inactive process changed state");
                for(unsigned i=0;i<128;++i)require(a[i]==123.f&&b[i]==-321.f,"inactive process changed output");
                ++rejected;
            }
            ProcessData flush{};flush.inputParameterChanges=&changes;
            require(h.audio->process(flush)==kResultOk,"inactive parameter flush rejected");
            require(h.state().data==project(.5f,.5f).data,"inactive flush endpoint");
            ++flushes;
            require(h.recall(project(.75f,.5f)),"restore activation fixture");
        };
        inactive();
        h.start(rate);expect(h.run(),std::sqrt(10.f));++valid;
        require(h.audio->setProcessing(false)==kResultOk&&h.component->setActive(false)==kResultOk,"activation guard stop");h.active=false;
        inactive();
        h.start(rate);expect(h.run(),std::sqrt(10.f));++valid;h.close();
    }
    std::printf("ACTIVATION_GUARD rejected=%u inactive_flushes=%u valid_audio=%u PASS\n",rejected,flushes,valid);
}

static void moduleBypassLifecycleTest(const char* module){
    auto bypassed=[](bool skip){
        auto s=project(.75f,.5f);
        const auto bits=std::bit_cast<std::uint32_t>(skip?1.f:0.f);
        for(unsigned i=0;i<4;++i)s.data[24+2+13*4+i]=std::uint8_t(bits>>(8*i));
        s.data.resize(s.data.size()-4);encode32(s,crc32(s.data));
        return s;
    };
    auto lane=[](Host& h){
        for(const auto& info:h.metadata)if(std::u16string_view(info.title)==u"Slot 1 Bypass")return info.id;
        throw std::runtime_error("missing module bypass lane");
    };
    auto stop=[](Host& h){
        require(h.audio->setProcessing(false)==kResultOk&&h.component->setActive(false)==kResultOk,"module deactivate");
        h.active=false;
    };
    unsigned cases=0;
    for(double rate:{44100.,48000.,96000.})for(bool queued:{false,true}){
        Host h(module);Changes empty;
        auto render=[&]{return h.run(queued?&empty:nullptr);};
        require(h.recall(bypassed(true)),"cold module bypass");
        h.start(rate);expect(render(),1.f);++cases;
        require(h.state().data==bypassed(true).data,"cold module bypass saved");
        stop(h);h.start(rate);expect(render(),1.f);++cases;
        stop(h);require(h.controller->setParamNormalized(lane(h),0.)==kResultOk,"stopped module enable");
        h.start(rate);expect(render(),std::sqrt(10.f));++cases;
        stop(h);require(h.controller->setParamNormalized(lane(h),1.)==kResultOk,"stopped module bypass");
        h.start(rate==96000.?44100.:96000.);expect(render(),1.f);++cases;
        require(h.recall(bypassed(false)),"active module enabled recall");expect(render(),std::sqrt(10.f));++cases;
        require(h.recall(bypassed(true)),"active module bypass recall");expect(render(),1.f);++cases;
        h.close();
    }
    for(bool queued:{false,true}){
        Host h(module);require(h.recall(looplexProject()),"Looplex initial module state");h.start(48000);
        Queue q;q.id=h.lane;q.points={{0,1.}};Changes changes;changes.queues={&q};
        h.run(&changes,.125f,-.25f);q.points={{0,0.}};h.run(&changes,0,0);
        const auto recorded=h.state();stop(h);
        require(h.controller->setParamNormalized(lane(h),1.)==kResultOk,"stopped Looplex bypass");
        h.start(48000);Changes empty;
        require(h.run(queued?&empty:nullptr,0,0)==std::array<float,256>{},"retained Looplex leaked wet audio at activation");++cases;
        stop(h);require(h.controller->setParamNormalized(lane(h),0.)==kResultOk,"stopped Looplex enable");
        h.start(48000);
        auto pcm=h.run(queued?&empty:nullptr,0,0);
        for(unsigned i=0;i<128;++i)require(std::abs(pcm[2*i]-.125f)<.0001f&&std::abs(pcm[2*i+1]+.25f)<.0001f,"retained Looplex lost recording");
        require(h.state().data==recorded.data,"retained Looplex state after enable");++cases;
        h.close();
    }
    std::printf("MODULE_BYPASS_LIFECYCLE cases=%u first_callback_pcm PASS\n",cases);
}

static void allEffectsTest(const char* module){
    struct Row {const char* name;std::array<float,13> p;};
    const std::array<Row,35> rows{{
        {"Overdrive",{0.f,0.f,.5f}},
        {"RingMod",{.0625f,0.f,0.f}},
        {"Envelope",{0.f,.25f,.40f,.50f}},
        {"Transient",{.5f,.5f,.5f,.49f,.35f,.35f}},
        {"Image",{.6f,.75f,.5f,.75f,.5f,.5f}},
        {"Limiter",{.60f,.60f,.50f,.15f,.40f}},
        {"DeEsser",{.5f,.6f,.5f}},
        {"RoundPan",{.5f,.8f}},
        {"Bandisto",{1.f,.4f,.5f,.5f,.5f,.5f,.5f,.5f,.5f,.4f}},
        {"Loudness",{.7f,.5f,.35f}},
        {"SubSynth",{0.f,.3f,.6f,1.f,.6f,.65f}},
        {"Stereo",{.78f,.43f,.5f,0.f,.5f}},
        {"Splitter",{.1f,.5f,.25f,.5f,.5f,.5f,.5f}},
        {"Delay",{.5f,.27f,.7f,.5f,.33f,.5f}},
        {"Thru-Zero",{.3f,.43f,.47f,.3f,1.f}},
        {"DubDelay",{.5f,.7f,.4f,0.f,.5f,.33f,.5f}},
        {"MultiBand",{1.f,.103f,.878f,.54f,0.f,.60f,.45f,.50f,.50f,.22f,.602f,.55f,.40f}},
        {"Ambience",{.7f,.7f,.9f,.5f}},
        {"RePsycho",{1.f,1.f,.5f,0.f,.45f,1.f,.4f}},
        {"Detune",{.2f,.9f,.5f,.5f}},
        {"Tracker",{0.f,1.f,1.f,.97f,.5f,.8f,.5f,.5f}},
        {"Vocoder",{.33f,.5f,.4f,.4f,.16f,.55f,.6667f,.33f}},
        {"Combo",{0.f,.5f,.5f,.5f,.4f,0.f,.5f}},
        {"Leslie",{.66f,.5f,.6f,.7f,.6f,.7f,.48f,.5f,.5f}},
        {"Shepard",{.2f,.7f,.5f}},
        {"Dither",{.5f,.88f,.5f,.5f,0.f}},
        {"VocInput",{.25f,.5f,.2f,.5f,.35f}},
        {"TalkBox",{.5f,.7f,0.f,1.f}},
        {"TestTone",{0.f,.4f,.5f,.57f,.5f,.3f,0.f,1.f}},
        {"Degrade",{.8f,.5f,.65f,.9f,.58f,.5f}},
        {"BeatBox",{.30f,.45f,.50f,.46f,.15f,.50f,.50f,.70f,.50f,0.f,0.f,0.f}},
        {"SpecMeter",{}},
        {"Looplex",{0.f,0.f,0.f,1.f,.50f,1.f,1.f}},
        {"Dynamics",{.60f,.40f,.10f,.18f,.55f,1.f,0.f,.10f,.50f,1.f}},
        {"RezFilter",{.33f,.70f,.50f,.85f,0.f,.50f,.70f,.40f,0.f,.75f}}
    }};
    constexpr std::array<int,6> sizes{1,31,64,127,256,512};
    constexpr unsigned repetitions=12;
    unsigned cases=0;std::size_t totalWords=0;unsigned failures=0;
    for(double rate:{44100.,48000.,96000.})for(unsigned type=0;type<rows.size();++type){
        const auto& row=rows[type];
        try{
            auto config=[&](bool bypass){
                Stream s;encode32(s,magic);encode32(s,920);encodeFloat(s,1);encodeFloat(s,bypass?1.f:0.f);
                encode32(s,1);encode32(s,1);s.data.push_back(std::uint8_t(type));s.data.push_back(0);
                for(float value:row.p)encodeFloat(s,value);encodeFloat(s,0);encode32(s,crc32(s.data));
                s.maxRead=7;return s;
            };
            Host h(module);h.start(rate);
            require(h.recall(config(false)),"all-effect configuration recall");
            const auto stable=h.state();
            auto render=[&](Host& target,bool bypass,int32 mode){
                std::vector<float> result;result.reserve(2*repetitions*991);
                std::array<float,512> l{},r{},a{},b{};
                float* inputs[]{l.data(),r.data()};float* outputs[]{a.data(),b.data()};
                AudioBusBuffers from{},to{};from.numChannels=to.numChannels=2;
                from.channelBuffers32=inputs;to.channelBuffers32=outputs;
                std::uint64_t cursor=0;
                for(unsigned pass=0;pass<repetitions;++pass)for(int n:sizes){
                    for(int i=0;i<n;++i){
                        double t=double(cursor+unsigned(i))/rate;
                        l[i]=pass%4==3?0.f:float(.12*std::sin(6.283185307179586*437*t)+.03*std::cos(6.283185307179586*233*t));
                        r[i]=pass%4==3?0.f:float(.08*std::sin(6.283185307179586*683*t)-.02*std::cos(6.283185307179586*179*t));
                        a[i]=b[i]=std::numeric_limits<float>::quiet_NaN();
                    }
                    ProcessContext context{};context.sampleRate=rate;context.state=ProcessContext::kPlaying;context.projectTimeSamples=Steinberg::int64(cursor);
                    ProcessData data{};data.processMode=mode;data.symbolicSampleSize=kSample32;data.numSamples=n;data.numInputs=data.numOutputs=1;data.inputs=&from;data.outputs=&to;data.processContext=&context;
                    require(target.audio->process(data)==kResultOk,"all-effect process");
                    for(int i=0;i<n;++i){
                        require(std::isfinite(a[i])&&std::isfinite(b[i]),"all-effect incomplete or invalid output");
                        if(bypass)require(a[i]==l[i]&&b[i]==r[i],"all-effect dry bypass PCM");
                        result.push_back(a[i]);result.push_back(b[i]);
                    }
                    cursor+=unsigned(n);
                }
                return result;
            };
            const auto first=render(h,false,kRealtime);
            require(h.recall(stable),"all-effect saved state recall");
            const auto second=render(h,false,kRealtime);
            require(first.size()==second.size(),"all-effect capture size");
            // A cold configuration recall must reset unrecorded DSP state.
            // Compare numeric zero signs equivalently; report the actual first
            // mismatch instead of tolerating unexplained drift.
            for(std::size_t i=0;i<first.size();++i)if(first[i]!=second[i]){
                std::fprintf(stderr,"ALL_EFFECT_RECALL_MISMATCH name=%s rate=%.0f word=%zu first=%a second=%a\n",row.name,rate,i,double(first[i]),double(second[i]));
                require(false,"all-effect repeat render mismatch");
            }
            require(h.recall(config(true)),"all-effect bypass recall");
            const auto dry=render(h,true,kRealtime);
            require(dry.size()==first.size(),"all-effect bypass length");
            double peak=0;std::size_t nonzero=0;
            for(float v:first){peak=std::max(peak,std::abs(double(v)));nonzero+=v!=0;}
            require(nonzero>0,"all-effect active fixture was silent");
            if(type==28){
                // Sine at 24/60 level steps: 10^(0.05*24-3) FS.
                require(std::abs(peak-std::pow(10.,-1.8))<1e-5,"TestTone sine peak");
                for(std::size_t i=0;i<first.size();i+=2)require(first[i]==first[i+1],"TestTone stereo sine");
            }
            if(type==18)require(peak>.001,"RePsycho triggered signal missing");
            h.close();
            Host offline(module);require(offline.recall(stable),"offline cold recall");offline.start(rate,kOffline);
            const auto bounced=render(offline,false,kOffline);
            require(bounced==first,"all-effect realtime/offline PCM mismatch");
            require(offline.state().data==stable.data,"offline render changed configuration");
            offline.close();++cases;totalWords+=first.size()*4;
            std::printf("ALL_EFFECT name=%s rate=%.0f words=%zu peak_fs=%.8g nonzero=%zu recall=PASS bypass=PASS offline=PASS\n",row.name,rate,first.size(),peak,nonzero);
        }catch(const std::exception& e){++failures;std::fprintf(stderr,"ALL_EFFECT_FAIL name=%s rate=%.0f reason=%s\n",row.name,rate,e.what());}
    }
    std::printf("ALL_EFFECT_RESULT passed=%u failed=%u compared_words=%zu\n",cases,failures,totalWords);
    require(cases==105&&failures==0,"all-effect integration gate");
}

static void callbackTimingTest(const char* module){
    using Clock=std::chrono::steady_clock;
    namespace timing=mda_rack::callback_timing;
    struct Row {unsigned type;std::array<float,13> p;unsigned lane;};
    const Row gain{0,{0.f,0.f,.5f},2};
    const Row delay{13,{.5f,.27f,.7f,.5f,.33f,.5f},4};
    const Row combo{22,{0.f,.5f,.5f,.5f,.4f,0.f,.5f},4};
    const Row leslie{23,{.66f,.5f,.6f,.7f,.6f,.7f,.48f,.5f,.5f},5};
    const Row talk{27,{.5f,0.f,0.f,1.f},0};
    const Row talkLive{27,{.5f,.7f,0.f,1.f},0};
    struct Profile {const char* name;std::vector<Row> rows;};
    const std::array<Profile,8> profiles{{
        {"empty",{}},{"four",{gain,delay,leslie,combo}},
        {"delay12",std::vector<Row>(12,delay)},
        {"combo12",std::vector<Row>(12,combo)},
        {"leslie12",std::vector<Row>(12,leslie)},
        {"talkbox12",std::vector<Row>(12,talk)},
        {"talkbox-live1",{talkLive}},
        {"talkbox-live12",std::vector<Row>(12,talkLive)}
    }};
    constexpr unsigned measured=500,warmup=64;
    std::array<double,measured> samples{};
    for(auto& us:samples){
        const auto start=Clock::now(),end=Clock::now();
        us=std::chrono::duration<double,std::micro>(end-start).count();
    }
    timing::Summary clock;require(timing::summarize(samples,1.,clock),"clock summary");
    std::printf("TIMING_CLOCK p50_us=%.6f p99_us=%.6f max_us=%.6f\n",clock.p50,clock.p99,clock.maximum);
    unsigned cases=0,total=0,totalMiss=0,practicalCases=0,practicalMiss=0;
    for(double rate:{44100.,48000.,96000.})for(int frames:{64,128,512})
        for(const auto& profile:profiles)for(bool automated:{false,true}){
            // Dense ramps at 96k/64 and 128 samples isolate the remaining
            // expensive per-segment paths; avoid duplicative huge sweeps.
            if(automated&&(profile.rows.empty()||rate!=96000.||frames==512))continue;
            Stream config;encode32(config,magic);encode32(config,920);
            encodeFloat(config,1);encodeFloat(config,0);
            encode32(config,(std::uint32_t(1)<<profile.rows.size())-1);
            encode32(config,std::uint32_t(profile.rows.size()));
            for(unsigned bank=0;bank<profile.rows.size();++bank){
                const auto& row=profile.rows[bank];
                config.data.push_back(std::uint8_t(row.type));config.data.push_back(std::uint8_t(bank));
                for(float value:row.p)encodeFloat(config,value);
                encodeFloat(config,0);
            }
            encode32(config,crc32(config.data));
            Host h(module);require(h.recall(config),"timing rack recall");h.start(rate);
            std::vector<Queue> queues(profile.rows.size());Changes changes;
            changes.queues.reserve(queues.size());
            if(automated)for(unsigned bank=0;bank<queues.size();++bank){
                const auto name="Slot "+std::to_string(bank+1)+" P"+std::to_string(profile.rows[bank].lane+1);
                const std::u16string title(name.begin(),name.end());bool found=false;
                for(const auto& info:h.metadata)if(std::u16string_view(info.title)==title){queues[bank].id=info.id;found=true;}
                require(found,"timing lane identity");queues[bank].points.resize(1);
                changes.queues.push_back(&queues[bank]);
            }
            std::array<float,512> l{},r{},a{},b{};
            float* inputs[]{l.data(),r.data()};float* outputs[]{a.data(),b.data()};
            AudioBusBuffers from{},to{};
            from.numChannels=to.numChannels=2;from.channelBuffers32=inputs;to.channelBuffers32=outputs;
            ProcessContext context{};context.sampleRate=rate;context.state=ProcessContext::kPlaying;
            ProcessData data{};data.numSamples=frames;data.numInputs=data.numOutputs=1;data.inputs=&from;data.outputs=&to;
            data.processContext=&context;data.inputParameterChanges=automated?&changes:nullptr;
            const double budget=1.e6*frames/rate;
            double peak=0;
            for(unsigned block=0;block<warmup+measured;++block){
                context.projectTimeSamples=Steinberg::int64(block)*frames;
                for(int i=0;i<frames;++i){
                    const double t=double(context.projectTimeSamples+i)/rate;
                    l[i]=float(.1*std::sin(6.283185307179586*437*t));
                    r[i]=float(.08*std::sin(6.283185307179586*683*t));
                    a[i]=b[i]=std::numeric_limits<float>::quiet_NaN();
                }
                if(automated)for(unsigned bank=0;bank<queues.size();++bank){
                    const auto& row=profile.rows[bank];
                    queues[bank].points[0]={frames-1,double(row.p[row.lane])+(block%2?.02:-.02)};
                }
                const auto start=Clock::now();
                const auto result=h.audio->process(data);
                const auto end=Clock::now();
                require(result==kResultOk,"timing process return");
                if(block>=warmup)samples[block-warmup]=std::chrono::duration<double,std::micro>(end-start).count();
                for(int i=0;i<frames;++i){
                    require(std::isfinite(a[i])&&std::isfinite(b[i]),"timing output incomplete or nonfinite");
                    peak=std::max({peak,std::abs(double(a[i])),std::abs(double(b[i]))});
                }
            }
            if(std::string_view(profile.name).starts_with("talkbox-live"))require(peak>0.,"TalkBox live timing profile unexpectedly silent");
            timing::Summary stats;require(timing::summarize(samples,budget,stats),"callback timing summary");
            std::printf("TIMING_PROFILE name=%s rate=%.0f frames=%d automation=%d n=%u budget_us=%.3f p50_us=%.3f p95_us=%.3f p99_us=%.3f max_us=%.3f misses=%zu peak_fs=%.7g\n",
                        profile.name,rate,frames,int(automated),measured,budget,stats.p50,stats.p95,stats.p99,stats.maximum,stats.overruns,peak);
            const std::string_view kind(profile.name);
            if(kind=="empty"||kind=="four"||kind=="talkbox-live1"){
                ++practicalCases;practicalMiss+=unsigned(stats.overruns);
            }
            ++cases;total+=measured;totalMiss+=unsigned(stats.overruns);h.close();
        }
    std::printf("TIMING_DIAGNOSTIC profiles=%u callbacks=%u elapsed_deadline_misses=%u native_ASIO=NOT_RUN\n",cases,total,totalMiss);
    std::printf("TIMING_PRACTICAL_GATE profiles=%u callbacks=%u misses=%u\n",practicalCases,practicalCases*measured,practicalMiss);
    require(cases==86&&total==43000&&practicalCases==31&&practicalMiss==0,"practical callback deadline gate; cloud scheduling/ASIO not established");
}

#include "AuditKnownFindings.hpp"
#include "AuditHostText.hpp"
#include "AuditOriginalEngagement.hpp"
#include "CodexRegressions.hpp"

static int auditLoop882(const char* module){
    namespace oracle=looplex_host_oracle;
    constexpr unsigned rate=88200;
    auto config=looplexProject();Stream saved;
    {
        Host h(module);require(h.recall(config),"88.2 loop configuration");h.start(rate);
        Queue q;q.id=h.lane;q.points={{0,1.}};
        Changes change;change.queues.push_back(&q);
        for(unsigned block=0;block<oracle::blocks;++block){
            auto pcm=h.run(block==0?&change:nullptr,oracle::left(block),oracle::right(block));
            for(unsigned i=0;i<oracle::blockFrames;++i)
                require(pcm[2*i]==oracle::left(block)&&pcm[2*i+1]==oracle::right(block),"88.2 loop monitoring");
        }
        q.points={{0,0.}};const auto first=h.run(&change,0,0);
        saved=h.state();require(oracle::valid(saved.data,config.data,rate),"88.2 recorded state oracle");
        require(!oracle::valid(saved.data,config.data,96000),"wrong rate negative control");
        require(oracle::playback(saved.data,first,0),"88.2 first playback block");
        auto wrong=first;wrong[0]+=.01f;
        require(!oracle::playback(saved.data,wrong,0),"wrong PCM negative control");
        h.close();
    }
    {
        Host h(module);require(h.recall(saved),"88.2 cold restore");
        h.start(rate);require(h.state().data==saved.data,"88.2 exact state");
        for(unsigned block=0;block<2*oracle::blocks;++block)
            require(oracle::playback(saved.data,h.run(nullptr,0,0),block),"88.2 exact loop replay");
        auto corrupt=saved;corrupt.data.back()^=1;
        require(!h.recall(corrupt)&&h.state().data==saved.data,"88.2 CRC rollback");
        require(oracle::playback(saved.data,h.run(nullptr,0,0),0),"88.2 rollback audio");
        h.close();
    }
    std::printf("LOOP_882_RESULT recorded_frames=%u replayed_frames=%u negative_controls=3\n",oracle::frames,2*oracle::frames);
    return 0;
}


// Public ABI: save while the recorder is still writing, not merely playing.
// Independent fixed-format oracle; never include production parser/DSP.
static void activeRecordingSaveTest(const char* module){
    namespace loop=looplex_host_oracle;
    namespace box=beatbox_host_oracle;
    constexpr unsigned B=128, initialBoxBlocks=8, saves=4, maxBlocks=200;
    using Bytes=std::span<const std::uint8_t>;
    auto word=[](Bytes p,std::size_t offset){
        require(offset+4<=p.size(),"active recording word bounds");
        return loop::le32(p.data()+offset);
    };
    auto recordedConfig=[](Stream config,unsigned lane,float value){
        const auto bits=std::bit_cast<std::uint32_t>(value);
        for(unsigned j=0;j<4;++j)config.data[26+4*lane+j]=std::uint8_t(bits>>(8*j));
        config.data.resize(config.data.size()-4);encode32(config,crc32(config.data));
        return config;
    };
    struct Saved {Stream state; unsigned frames{};};
    unsigned checked=0;std::uint64_t replayed=0;
    for(unsigned rate:{44100u,48000u,88200u,96000u})for(bool beat:{false,true}){
        const auto base=beat?beatBoxProject():looplexProject();
        const auto active=recordedConfig(base,beat?10:2,1.f);
        std::vector<Saved> captures;
        auto inspect=[&](const Stream& state,const Stream& config){
            const Bytes p(state.data);
            constexpr unsigned start=12+86;
            require(p.size()>=start+8+24+4,"active recording envelope length");
            require(word(p,0)==(beat?0x3352444du:0x3252444du)&&word(p,4)==86&&word(p,8)==1,
                    "active recording envelope header");
            require(std::equal(config.data.begin(),config.data.end(),p.begin()+12),
                    "active recording parameter state");
            require(word(p,start)==0&&word(p,start+4)==p.size()-start-12&&
                    loop::crc(p.first(p.size()-4))==word(p,p.size()-4),"active recording envelope CRC/length");
            const auto payload=p.subspan(start+8,p.size()-start-12);
            unsigned frames=0;
            if(!beat){
                frames=word(payload,8);
                require(word(payload,0)==rate&&word(payload,4)==10&&frames&&frames%B==0&&
                        frames<=maxBlocks*B&&payload.size()==12+4*frames,"active Looplex shape");
                for(unsigned i=0;i<frames;++i){
                    require(std::abs(int(loop::sample(p,2*i))-int(32768*loop::left(i/B)))<=2&&
                            std::abs(int(loop::sample(p,2*i+1))-int(32768*loop::right(i/B)))<=2,
                            "active Looplex input prefix");
                }
            }else{
                frames=word(payload,20);
                constexpr unsigned n=initialBoxBlocks*B;
                require(word(payload,0)==0x314b4242u&&word(payload,4)==std::bit_cast<std::uint32_t>(float(rate))&&
                        word(payload,8)==7&&word(payload,12)==n&&word(payload,16)==n&&frames&&frames%B==0&&
                        frames<=maxBlocks*B&&payload.size()==24+4*(2*n+2*frames),"active BeatBox shape");
                unsigned off=24;
                for(unsigned ch=0;ch<4;++ch){
                    const unsigned length=ch<2?n:frames;
                    for(unsigned i=0;i<length;++i,off+=4)
                        require(std::bit_cast<float>(word(payload,off))==box::sample(ch,i/B),"active BeatBox input prefix");
                }
            }
            return frames;
        };
        Stream finalState;
        unsigned total=0;
        {
            Host h(module);require(h.recall(base),"active recording base");h.start(rate);
            Queue q;q.id=h.lane;
            if(beat){
                bool found=false;
                for(const auto& info:h.metadata)if(std::u16string_view(info.title)==u"Slot 1 P11"){q.id=info.id;found=true;}
                require(found,"active BeatBox record parameter");
            }
            Changes edits;edits.queues={&q};
            if(beat)for(unsigned voice=0;voice<2;++voice){
                q.points={{0,voice==0?.5:.7}};
                for(unsigned b=0;b<initialBoxBlocks;++b)
                    h.run(b?nullptr:&edits,box::left(voice,b),box::right(voice,b));
            }
            auto record=[&](unsigned b,IParameterChanges* change){
                const float left=beat?box::left(2,b):loop::left(b);
                const float right=beat?box::right(2,b):loop::right(b);
                auto pcm=h.run(change,left,right);
                for(unsigned i=0;i<B;++i)
                    require(pcm[2*i]==(beat?.5f*(left+right):left)&&
                            pcm[2*i+1]==(beat?.5f*(left+right):right),"active record monitor");
            };
            q.points={{0,1.}};record(0,&edits);
            std::atomic<unsigned> calls=1;std::atomic<bool> good=true;
            std::jthread worker([&](std::stop_token stop){
                try{
                    for(unsigned b=1;b<maxBlocks&&!stop.stop_requested();++b){
                        record(b,nullptr);calls.store(b+1);
                        std::this_thread::sleep_for(std::chrono::milliseconds(2));
                    }
                }catch(...){good=false;}
            });
            unsigned previous=0;
            for(unsigned s=0;s<saves;++s){
                const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(2);
                while(calls.load()<=previous&&good.load()&&std::chrono::steady_clock::now()<deadline)
                    std::this_thread::yield();
                const auto before=calls.load();
                require(good.load()&&before>previous&&before<maxBlocks,"active audio worker progress");
                auto saved=h.state();
                const auto after=calls.load();
                const auto frames=inspect(saved,active);
                require(frames/B>=before&&frames/B<=after+1&&after<maxBlocks,"snapshot not from active callback interval");
                require(frames/B>previous,"snapshot did not advance");
                previous=frames/B;captures.push_back({std::move(saved),frames});
            }
            worker.request_stop();worker.join();
            total=calls.load()*B;
            require(good.load()&&total<maxBlocks*B,"active recording worker completion");
            q.points={{0,0.}};h.run(&edits,0,0);
            finalState=h.state();
            require(inspect(finalState,base)==total,"recording continued after saves");
            h.close();
        }
        for(const auto& saved:captures){
            // Exact prefix of the subsequently completed capture; cold recall
            // must play that prefix, not resume recording from a saved edge.
            if(!beat)for(unsigned i=0;i<2*saved.frames;++i)
                require(loop::sample(saved.state.data,i)==loop::sample(finalState.data,i),"Looplex saved prefix changed");
            Host h(module);require(h.recall(saved.state),"active recording cold recall");
            h.start(rate);require(h.state().data==saved.state.data,"active recording cold state");
            for(unsigned first=0;first<saved.frames;first+=B){
                auto pcm=h.run(nullptr,0,0);
                for(unsigned i=0;i<B;++i){
                    const unsigned j=first+i;
                    if(!beat){
                        require(pcm[2*i]==float(loop::sample(saved.state.data,2*j))/32768.f&&
                                pcm[2*i+1]==float(loop::sample(saved.state.data,2*j+1))/32768.f,"cold active Looplex playback");
                    }else{
                        const unsigned k=j+1;
                        const float drums=k<initialBoxBlocks*B?1.0001f*box::sample(0,k/B)+1.0001f*box::sample(1,k/B):0.f;
                        const float left=drums+(k<saved.frames?1.0001f*box::sample(2,k/B):0.f);
                        const float right=drums+(k<saved.frames?1.0001f*box::sample(3,k/B):0.f);
                        require(std::abs(pcm[2*i]-left)<1.e-6f&&std::abs(pcm[2*i+1]-right)<1.e-6f,"cold active BeatBox playback");
                    }
                }
            }
            require(h.state().data==saved.state.data,"cold playback unexpectedly recorded");
            replayed+=saved.frames;++checked;h.close();
        }
        std::printf("ACTIVE_RECORD_SAVE effect=%s rate=%u saves=%u final_frames=%u PASS\n",
                    beat?"BeatBox":"Looplex",rate,saves,total);
    }
    require(checked==32,"active recording coverage");
    std::printf("ACTIVE_RECORD_SAVE_TOTAL saves=%u cold_frames=%llu PASS\n",checked,static_cast<unsigned long long>(replayed));
}

// Audit-only same-thread reentry challenge. The old competing-thread
// test cannot distinguish a reentrant critical section from exclusive audio
// ownership. Compare a genuinely recorded two-block loop, not return codes alone.
static int auditCallbackReentry(const char* module){
    namespace oracle=looplex_host_oracle;
    unsigned scenes=0,failures=0;
    for(unsigned rate:{44100u,48000u,88200u,96000u})for(unsigned mode=0;mode<3;++mode){
        Host h(module);
        require(h.recall(looplexProject()),"reentry loop fixture");h.start(rate);
        Queue q;q.id=h.lane;q.points={{0,1.}};
        Changes outer;outer.queues={&q};
        h.run(&outer,.125f,-.25f);h.run(nullptr,.375f,-.125f);
        q.points={{0,0.}};
        auto first=h.run(&outer,0,0);
        const auto saved=h.state();
        require(saved.data.size()==12+86+20+4*256+4&&oracle::le32(saved.data.data()+114)==256,
                "reentry fixture recorded length");
        const auto sample=[&](unsigned block,unsigned index){return float(oracle::sample(saved.data,256*block+index))/32768.f;};
        auto matches=[&](const std::array<float,256>& pcm,unsigned block){
            for(unsigned i=0;i<pcm.size();++i)if(pcm[i]!=sample(block,i))return false;
            return true;
        };
        for(unsigned block=0;block<2;++block)for(unsigned i=0;i<128;++i){
            const auto left=block?.375f:.125f,right=block?-.125f:-.25f;
            require(std::abs(sample(block,2*i)-left)<=2.f/32768&&std::abs(sample(block,2*i+1)-right)<=2.f/32768,
                    "reentry independent recording input");
        }
        require(matches(first,0)&&!matches(first,1),"reentry fixture distinct block controls");
        std::array<float,128> l{},r{},a{},b{};
        a.fill(123.f);b.fill(-321.f);
        float* in[]{l.data(),r.data()};float* out[]{a.data(),b.data()};
        AudioBusBuffers from{},to{};
        from.numChannels=to.numChannels=2;from.channelBuffers32=in;to.channelBuffers32=out;
        Changes empty;
        tresult nested=kResultFalse;bool fired=false;
        q.onPoint=[&](int32){
            if(fired)return;
            fired=true;if(mode==0)return;
            ProcessData data{};data.processMode=kRealtime;data.symbolicSampleSize=kSample32;
            data.numSamples=128;data.numInputs=data.numOutputs=1;data.inputs=&from;data.outputs=&to;
            data.inputParameterChanges=mode==1?&empty:nullptr;
            nested=h.audio->process(data);
        };
        const auto pcm=h.run(&outer,0,0);
        q.onPoint={};
        require(fired,"reentry callback not reached");
        const auto next=h.run(nullptr,0,0);
        const bool untouched=std::all_of(a.begin(),a.end(),[](float v){return v==123.f;})&&
            std::all_of(b.begin(),b.end(),[](float v){return v==-321.f;});
        const bool state=h.state().data==saved.data;
        const bool secondOk=matches(pcm,1),firstOk=matches(next,0);
        const bool passed=nested!=kResultOk&&untouched&&state&&secondOk&&firstOk&&empty.queried==0;
        std::printf("AUDIT_REENTRY rate=%u mode=%s nested_result=%d untouched=%d outer_expected_second=%d next_expected_first=%d state_same=%d %s\n",
            rate,mode==0?"baseline":mode==1?"queued":"plain",int(nested),int(untouched),int(secondOk),int(firstOk),int(state),passed?"PASS":"FAIL");
        if(!passed)++failures;
        h.close();++scenes;
    }
    std::printf("AUDIT_REENTRY_TOTAL scenes=%u failures=%u\n",scenes,failures);
    return failures?1:0;
}

static void factoryBoundaryTest(IPluginFactory& factory){
    auto* f2=query<IPluginFactory2>(&factory,INLINE_UID_OF(IPluginFactory2));
    auto* f3=query<IPluginFactory3>(&factory,INLINE_UID_OF(IPluginFactory3));
    struct Release {IPluginFactory2* a;IPluginFactory3* b;~Release(){b->release();a->release();}} release{f2,f3};
    const auto count=factory.countClasses();
    require(count==2,"exact component/controller factory count");
    unsigned positives=0,rejected=0;
    for(int32 i=0;i<count;++i){
        PClassInfo a{};PClassInfo2 b{};PClassInfoW c{};
        require(factory.getClassInfo(i,&a)==kResultOk&&f2->getClassInfo2(i,&b)==kResultOk&&f3->getClassInfoUnicode(i,&c)==kResultOk,
                "three factory metadata interfaces");
        require(same(a.cid,b.cid)&&same(a.cid,c.cid),"same class identity across metadata interfaces");
        positives+=3;
    }
    auto invalid=[&]<class Info>(auto call){
        for(int32 i:{int32(-1),count,count+1,std::numeric_limits<int32>::min(),std::numeric_limits<int32>::max()}){
            Info out{};
            std::array<unsigned char,sizeof(Info)> previous{};
            std::memcpy(previous.data(),&out,sizeof(out));
            require(call(i,&out)==kInvalidArgument&&std::memcmp(previous.data(),&out,sizeof(out))==0,
                    "invalid factory metadata request preserves output");
            ++rejected;
        }
        require(call(0,static_cast<Info*>(nullptr))==kInvalidArgument,"missing metadata output rejected");
        ++rejected;
    };
    invalid.template operator()<PClassInfo>([&](int32 i,PClassInfo* p){return factory.getClassInfo(i,p);});
    invalid.template operator()<PClassInfo2>([&](int32 i,PClassInfo2* p){return f2->getClassInfo2(i,p);});
    invalid.template operator()<PClassInfoW>([&](int32 i,PClassInfoW* p){return f3->getClassInfoUnicode(i,p);});
    PClassInfo cls{};require(factory.getClassInfo(0,&cls)==kResultOk,"valid factory class for argument checks");
    void* out=&factory;
    require(factory.createInstance(nullptr,INLINE_UID_OF(IComponent),&out)==kInvalidArgument&&out==nullptr,"missing class identifier rejected");
    ++rejected;out=&factory;
    require(factory.createInstance(cls.cid,nullptr,&out)==kInvalidArgument&&out==nullptr,"missing interface identifier rejected");
    ++rejected;
    require(factory.createInstance(cls.cid,INLINE_UID_OF(IComponent),nullptr)==kInvalidArgument,"missing instance output rejected");
    ++rejected;
    require(positives==6&&rejected==21,"factory regression completeness");
    std::printf("FACTORY_BOUNDARY valid=%u rejected=%u unchanged_metadata=1 PASS\n",positives,rejected);
}

int main(int argc,char** argv) {
    try {
        require(argc==2||argc==3,"pass shared VST3 module path");
        if(argc==3&&std::string_view(argv[2])=="codex-corrections"){
            char* args[]{argv[0],argv[1]};
            const int a=codex_transport::run(2,args),b=codex_bypass::run(2,args),c=codex_dsp::run(2,args),d=codex_state::run(argv[1]);
            return a||b||c||d?1:0;
        }
        if(argc==3&&std::string_view(argv[2])=="audit-known-findings")return auditKnownFindings(argv[1]);
        if(argc==3&&std::string_view(argv[2])=="audit-host-text")return auditHostText(argv[1]);
        if(argc==3&&std::string_view(argv[2])=="audit-original-engagement")return audit_original::run(argv[1]);
        if(argc==3&&std::string_view(argv[2])=="audit-vocinput-tracking")return audit_original::runVocInputTracking(argv[1]);
        if(argc==3&&std::string_view(argv[2])=="audit-dsp-batch")return audit_original::runBatchedDsp(argv[1]);
        if(argc==3&&std::string_view(argv[2])=="audit-subsynth-bass")return audit_original::runBass(argv[1]);
        if(argc==3&&std::string_view(argv[2])=="audit-882")return audit_original::run(argv[1],true);
        if(argc==3&&std::string_view(argv[2])=="audit-loop-882")return auditLoop882(argv[1]);
#if defined(_WIN32)
        if(argc==3&&std::string_view(argv[2])=="native-editor"){nativeEditorTest(argv[1]);return 0;}
#endif
        if(argc==3&&std::string_view(argv[2])=="output-trim"){outputTrimTest(argv[1]);return 0;}
        if(argc==3&&std::string_view(argv[2])=="master-recall"){masterRecallTest(argv[1]);return 0;}
        if(argc==3&&std::string_view(argv[2])=="audit-callback-reentry")return auditCallbackReentry(argv[1]);
        if(argc==3&&std::string_view(argv[2])=="callback-ownership"){callbackOwnershipTest(argv[1]);return 0;}
        if(argc==3&&std::string_view(argv[2])=="activation-guard"){activationGuardTest(argv[1]);return 0;}
        if(argc==3&&std::string_view(argv[2])=="module-bypass-lifecycle"){moduleBypassLifecycleTest(argv[1]);return 0;}
        if(argc==3&&std::string_view(argv[2])=="all-effects"){allEffectsTest(argv[1]);return 0;}
        if(argc==3&&std::string_view(argv[2])=="callback-timing"){callbackTimingTest(argv[1]);return 0;}
#if !defined(_WIN32)
        if(argc==3&&std::string_view(argv[2])=="editor"){editorTest(argv[1]);return 0;}
#endif
        if(argc==3&&std::string_view(argv[2])=="vocinput-recall"){
            auto vocProject=[](bool seeded,float mode,float pitch,float seed){
                Stream s;encode32(s,seeded?0x3452444du:magic);encode32(s,920);
                encodeFloat(s,1);encodeFloat(s,0);encode32(s,1);encode32(s,1);
                s.data.push_back(26);s.data.push_back(0);
                const std::array<float,5> params{mode,pitch,.2f,.5f,.35f};
                for(unsigned k=0;k<14;++k)encodeFloat(s,k<5?params[k]:k==5&&seeded?seed:0.f);
                encode32(s,crc32(s.data));return s;
            };
            auto checkCold=[](Host& h,float rate,float seed){
                const float step=seed<0?0.f:110.f*float(std::pow(1.0594631f,std::floor(48.f*seed-24.f)))*(1.f/rate);
                std::uint32_t rng=1;float phase=0;
                for(unsigned block=0;block<4;++block){
                    const auto pcm=h.run(nullptr,0,0);
                    for(unsigned i=0;i<128;++i){
                        rng=rng*214013u+2531011u;
                        const float expected=.00001f*float(int((rng>>16)&32767u)-16384)+phase;
                        require(pcm[2*i]==0&&std::abs(pcm[2*i+1]-expected)<2e-6f,"VocInput historical pitch cold PCM");
                        phase+=step;if(phase>.5f)phase-=1.f;
                    }
                }
            };
            unsigned scenes=0;
            for(float rate:{44100.f,48000.f,96000.f})for(float pitch:{.25f,.75f}){
                const auto expected=vocProject(true,.5f,.5f,pitch);
                Stream saved;
                {
                    Host h(argv[1]);require(h.recall(vocProject(false,.25f,pitch,0)),"VocInput legacy fixed");
                    h.start(rate);h.run(nullptr,0,0);
                    Queue mode,tune;bool foundMode=false,foundPitch=false;
                    for(const auto& info:h.metadata){
                        const auto title=std::u16string_view(info.title);
                        if(title==u"Slot 1 P1"){mode.id=info.id;foundMode=true;}
                        if(title==u"Slot 1 P2"){tune.id=info.id;foundPitch=true;}
                    }
                    require(foundMode&&foundPitch,"VocInput parameter identity");
                    mode.points={{0,.5}};tune.points={{0,.5}};
                    Changes edits;edits.queues={&mode,&tune};h.run(&edits,0,0);
                    saved=h.state();require(saved.data==expected.data,"VocInput applied history saved");
                    h.close();
                }
                {
                    Host h(argv[1]);require(h.recall(saved)&&h.state().data==saved.data,"VocInput cold recall");
                    h.start(rate);checkCold(h,rate,pitch);
                    require(h.state().data==saved.data,"VocInput cold configuration retained");
                    require(h.recall(saved),"VocInput repeat unity state");
                    const auto baseline=h.run(nullptr,0,0);
                    const auto trimmed=trimmedFixture(saved,.75f);
                    require(h.recall(trimmed)&&h.state().data==trimmed.data,"trimmed seeded VocInput state");
                    const auto attenuated=h.run(nullptr,0,0);
                    for(unsigned i=0;i<baseline.size();++i)
                        require(std::abs(attenuated[i]-.1f*baseline[i])<1e-7f,"trimmed seeded VocInput actual PCM");
                    require(h.recall(saved),"restore seeded unity state");
                    auto invalid=vocProject(true,.5f,.5f,std::numeric_limits<float>::quiet_NaN());
                    require(!h.recall(invalid)&&h.state().data==saved.data,"VocInput invalid seed rollback");
                    require(h.audio->setProcessing(false)==kResultOk&&h.component->setActive(false)==kResultOk,"VocInput deactivate");
                    h.active=false;const auto other=rate==96000.f?44100.f:96000.f;
                    h.start(other);checkCold(h,other,pitch);
                    require(h.state().data==saved.data,"VocInput rate change seed retained");h.close();
                }
                ++scenes;
            }
            std::printf("Public VocInput: %u historical pitch scenes, cold and rate recall, 6144 stereo frames and invalid seed rollback PASS\n",scenes);
            return 0;
        }
        if(argc==3&&std::string_view(argv[2])=="active-record-save"){activeRecordingSaveTest(argv[1]);return 0;}
        if(argc==3&&std::string_view(argv[2])=="beatbox-recall"){beatBoxRecallTest(argv[1]);return 0;}
        if(argc==3&&std::string_view(argv[2])=="looplex-recall"){looplexRecallTest(argv[1]);return 0;}
        if(argc==3&&std::string_view(argv[2])=="recall-order"){
            Host target(argv[1]);
            auto a=project(.5f,.5f),b=project(.75f,.5f);
            require(target.recall(a),"ordinary A");target.start();expect(target.run(),1.f);
            require(target.recall(b),"ordinary B");expect(target.run(),std::sqrt(10.f));
            require(target.recall(a),"ordinary B then A");expect(target.run(),1.f);
            for(auto member:{&Stream::onRead,&Stream::onSeek,&Stream::onQuery}){
                auto outer=a;bool nested=false;
                outer.*member=[&]{nested=true;require(target.recall(b),"nested B accepted");require(target.state().data==b.data,"nested saved B");};
                require(!target.recall(outer)&&nested,"older recall not superseded");
                require(target.state().data==b.data,"older recall replaced B state");expect(target.run(),std::sqrt(10.f));
                auto invalid=b;invalid.data.back()^=1;
                outer=a;nested=false;
                outer.*member=[&]{nested=true;require(!target.recall(invalid),"nested malformed state accepted");};
                require(!target.recall(outer)&&nested,"older recall not superseded by newer invalid invocation");
                require(target.state().data==b.data,"invalid nested invocation changed committed state");expect(target.run(),std::sqrt(10.f));
            }
            target.close();std::puts("Public recall ordering, read/seek/query reentry, failed newer load and stereo PCM controls PASS");return 0;
        }
        if(argc==3&&std::string_view(argv[2])=="looplex-lifecycle"){
            Host target(argv[1]);
            Stream loop;
            encode32(loop,magic);encode32(loop,920);
            encodeFloat(loop,1.f);encodeFloat(loop,0.f);
            encode32(loop,1);encode32(loop,1);
            loop.data.push_back(32);loop.data.push_back(0);
            for(unsigned k=0;k<14;++k)
                encodeFloat(loop,k==3||k==5||k==6?1.f:k==4?.5f:0.f);
            encode32(loop,crc32(loop.data));
            require(target.recall(loop),"initial Looplex project");
            target.start();
            Queue q;q.id=target.lane;q.points={{0,1.}};
            Changes record;record.queues.push_back(&q);
            const auto monitored=target.run(&record,.125f,-.25f);
            for(unsigned i=0;i<128;++i)
                require(monitored[2*i]==.125f&&monitored[2*i+1]==-.25f,"record monitor");
            require(target.audio->setProcessing(false)==kResultOk&&target.component->setActive(false)==kResultOk,"deactivate recorded loop");
            target.active=false;
            target.start();
            const auto first=target.run(nullptr,0.f,0.f);
            for(unsigned i=0;i<128;++i)
                require(std::abs(first[2*i]-.125f)<.0001f&&std::abs(first[2*i+1]+.25f)<.0001f,"same-rate activation lost recorded loop");
            require(target.run(nullptr,0.f,0.f)==first,"record control retriggered after reactivation");
            require(target.recall(loop),"explicit fresh project");
            const auto cleared=target.run(nullptr,0.f,0.f);
            require(cleared==std::array<float,256>{},"new project must not retain old audio");
            target.close();
            std::puts("Public same-rate Looplex deactivate/reactivate and new-project controls PASS");
            return 0;
        }
        if(argc==3&&std::string_view(argv[2])=="rates"){
            // Public ABI: unsupported rates must fail before replacing a valid setup.
            // Verify valid wet PCM, not merely acceptance of setupProcessing.
            for(const auto rate:{44100.,48000.,96000.}){
                Host target(argv[1]);
                require(target.recall(project(.75f,.5f)),"rate fixture initial state");
                ProcessSetup setup{kRealtime,kSample32,512,rate};
                require(target.audio->setupProcessing(setup)==kResultOk,"supported rate rejected");
                for(const auto bad:{0.,32000.,192000.,std::nextafter(44100.,0.),
                                     std::nextafter(96000.,std::numeric_limits<double>::infinity()),
                                     std::numeric_limits<double>::quiet_NaN(),
                                     std::numeric_limits<double>::infinity(),
                                     -std::numeric_limits<double>::infinity()}){
                    auto invalid=setup;invalid.sampleRate=bad;
                    require(target.audio->setupProcessing(invalid)!=kResultOk,"unsupported rate accepted");
                }
                require(target.component->setActive(true)==kResultOk&&target.audio->setProcessing(true)==kResultOk,"activate prior valid setup");
                target.active=true;
                expect(target.run(),std::sqrt(10.f));
                require(target.state().data==project(.75f,.5f).data,"rate rejection changed state");
                target.close();
            }
            std::puts("Three supported rates, 24 rejected setup calls, preserved stereo PCM and state");
            return 0;
        }
        if(argc==3&&std::string_view(argv[2])=="automation-isolation"){
            auto rack=[](bool downstream,float output){
                Stream s;encode32(s,magic);encode32(s,920);encodeFloat(s,1);encodeFloat(s,0);
                encode32(s,downstream?9:1);encode32(s,downstream?2:1);
                const std::array<float,9> leslie{.66f,.5f,.6f,.7f,.6f,.7f,.48f,.5f,.5f};
                s.data.push_back(23);s.data.push_back(0);
                for(unsigned k=0;k<14;++k)encodeFloat(s,k<leslie.size()?leslie[k]:0.f);
                if(downstream){
                    s.data.push_back(0);s.data.push_back(3);
                    for(unsigned k=0;k<14;++k)encodeFloat(s,k==2?output:0.f);
                }
                encode32(s,crc32(s.data));return s;
            };
            constexpr unsigned blocks=128;
            auto left=[](unsigned block){return .2f*float(int(block%7)-3)/3.f;};
            auto right=[](unsigned block){return .15f*float(int(block%5)-2)/2.f;};
            unsigned frames=0;
            for(double rate:{44100.,48000.,96000.}){
                std::vector<std::array<float,256>> reference;
                {
                    Host h(argv[1]);require(h.recall(rack(false,.5f)),"unautomated Leslie reference");h.start(rate);
                    for(unsigned block=0;block<blocks;++block)reference.push_back(h.run(nullptr,left(block),right(block)));
                    h.close();
                }
                {
                    Host h(argv[1]);require(h.recall(rack(true,.5f)),"Leslie + downstream Overdrive");h.start(rate);
                    Queue gain,unused;gain.id=h.second;bool found=false;
                    for(const auto& info:h.metadata)if(std::u16string_view(info.title)==u"Slot 1 P13"){unused.id=info.id;found=true;}
                    require(found,"unused Leslie lane identity");Changes change;change.queues={&gain,&unused};
                    float previous=.5f;
                    for(unsigned block=0;block<blocks;++block){
                        const float target=(block%2==0?.75f:.5f);
                        gain.points={{127,target}};unused.points={{127,block%2==0?.75:.25}};
                        const auto pcm=h.run(&change,left(block),right(block));
                        for(unsigned i=0;i<128;++i){
                            const float v=float(double(previous)+(double(target)-previous)*double(i+1)/128.);
                            const float g=std::pow(10.f,2.f*v-1.f);
                            for(unsigned channel=0;channel<2;++channel)
                                require(std::abs(pcm[2*i+channel]-reference[block][2*i+channel]*g)<2e-6f,"unrelated ramp changed Leslie phase/state");
                            ++frames;
                        }
                        previous=target;
                    }
                    require(h.state().data==rack(true,previous).data,"isolated automation final config");h.close();
                }
            }
            std::printf("Public automation isolation: %u stereo frames at 3 rates; unchanged Leslie + downstream ramp and unused lane PASS\n",frames);
            return 0;
        }
        if(argc==3&&std::string_view(argv[2])=="automation-publication"){
            unsigned frames=0;
            for(double rate:{44100.,48000.,96000.}){
                Host h(argv[1]);require(h.recall(project(.5f,.5f)),"publication initial state");h.start(rate);
                auto set=[&](ParamID id,double value){require(h.controller->setParamNormalized(id,value)==kResultOk,"explicit controller write");};
                for(unsigned iteration=0;iteration<20;++iteration){
                    set(h.lane,.5);set(h.second,.5);
                    require(h.state().data==project(.5f,.5f).data,"publication baseline");
                    Queue ramp;ramp.id=h.lane;ramp.points={{0,.5},{127,.75}};
                    unsigned reads=0,edits=0;
                    ramp.onPoint=[&](int32 i){
                        if(i!=1||++reads!=2)return;
                        // The second read of point one happens after complete
                        // preflight and atomic endpoint publication.
                        set(h.lane,.25);set(h.second,.75);
                        Stream partial;require(h.component->getState(&partial)!=kResultOk&&partial.data.empty(),"published group saved during DSP");
                        ++edits;
                    };
                    Changes changes;changes.queues={&ramp};
                    const auto pcm=h.run(&changes);
                    require(edits==1,"postpublication controller edit reached");
                    for(unsigned i=0;i<128;++i){
                        const double gain=std::pow(10.,.5*double(i)/127.);
                        require(std::abs(pcm[2*i]-.25*gain)<2e-6&&std::abs(pcm[2*i+1]+.5*gain)<2e-6,"private timeline changed after publication");
                        ++frames;
                    }
                    require(h.state().data==project(.25f,.75f).data,"later scalar edit overwritten by old group");
                    expect(h.run(),1.f);frames+=128;
                    require(h.controller->setParamNormalized(h.lane,std::numeric_limits<double>::quiet_NaN())!=kResultOk,"invalid controller write accepted");
                    require(h.state().data==project(.25f,.75f).data,"invalid controller write changed bank");
                }
                h.close();
            }
            std::printf("Public parameter publication: 60 postpublication controller edits, %u stereo frames, explicit invalid write rollback PASS\n",frames);
            return 0;
        }
        if(argc==3&&std::string_view(argv[2])=="automation-endpoints"){
            unsigned groups=0,renderedFrames=0;
            for(double rate:{44100.,48000.,96000.}){
                Host h(argv[1]);require(h.recall(project(.5f,.5f)),"endpoint initial project");h.start(rate);
                auto set=[&](ParamID id,double value){
                    require(h.controller->setParamNormalized(id,value)==kResultOk,"independent controller edit");
                };
                // Establish that the actual connected controller changes
                // the component while the process context is not playing.
                set(h.lane,.75);set(h.second,.75);
                require(h.state().data==project(.75f,.75f).data,"controller preflight state");
                expect(h.run(),10.f);
                Queue explicitValue,empty;explicitValue.id=h.lane;empty.id=h.second;
                Changes changes;changes.queues={&explicitValue,&empty};
                for(unsigned n=0;n<20;++n){
                    // Force a cache change on both lanes, including after a
                    // previous host commit that may not update the UI cache.
                    set(h.lane,.25);set(h.second,.25);
                    set(h.lane,.5);set(h.second,.5);
                    require(h.state().data==project(.5f,.5f).data,"endpoint baseline");
                    const bool flush=n%2!=0;
                    explicitValue.points={{flush?0:127,.5}};
                    unsigned edits=0;
                    changes.onData=[&](int32 i){
                        if(i!=1)return;
                        set(h.lane,.75);set(h.second,.75);
                        Stream partial;
                        require(h.component->getState(&partial)!=kResultOk&&partial.data.empty(),"mid-group state accepted");
                        ++edits;
                    };
                    if(flush){
                        ProcessData data{};data.inputParameterChanges=&changes;
                        require(h.audio->process(data)==kResultOk,"constant endpoint flush");
                    }else{
                        expect(h.run(&changes),1.f);renderedFrames+=128;
                    }
                    require(edits==1,"controller conflict executed");
                    require(h.state().data==project(.5f,.75f).data,"constant endpoint or empty lane lost");
                    expect(h.run(),std::sqrt(10.f));renderedFrames+=128;++groups;
                }
                h.close();
            }
            std::printf("Public constant endpoints: %u reentrant controller edit groups, %u stereo frames, flush and save rejection PASS\n",groups,renderedFrames);
            return 0;
        }
        if(argc==3&&std::string_view(argv[2])=="automation-ramp"){
            Host target(argv[1]);require(target.recall(project(.5f,.5f)),"initial ramp");target.start();
            Queue first,second;first.id=target.lane;second.id=target.second;
            Changes changes;changes.queues={&first,&second};
            first.points={{127,.75}};second.points={{127,.25}};
            expect(target.run(&changes),1.f);
            require(target.state().data==project(.75f,.25f).data,"two-lane ramp final state");
            require(target.recall(project(.5f,.5f)),"ramp reset");
            first.points={{127,.75}};second.points.clear();
            const auto pcm=target.run(&changes);
            for(unsigned i=0;i<128;++i){
                const double gain=std::pow(10.,.5*double(i+1)/128.);
                require(std::abs(pcm[2*i]-.25*gain)<2e-6&&std::abs(pcm[2*i+1]+.5*gain)<2e-6,"affine ramp stereo PCM");
            }
            require(target.state().data==project(.75f,.5f).data,"one-lane ramp final state");
            first.points={{0,.5},{128,.75}};
            bool rejected=false;try{target.run(&changes);}catch(const ProcessRejected&){rejected=true;}
            require(rejected&&target.state().data==project(.75f,.5f).data,"invalid late point accepted");
            expect(target.run(),std::sqrt(10.f));
            first.points={{0,.25}};second.points={{0,.75}};
            changes.onData=[&](int32 i){if(i==1)require(target.recall(project(.5f,.5f)),"reentrant project recall");};
            rejected=false;try{target.run(&changes);}catch(const ProcessRejected&){rejected=true;}
            require(rejected&&target.state().data==project(.5f,.5f).data,"stale queue changed recalled project");
            expect(target.run(),1.f);
            target.close();std::puts("Public automation: two-lane and single-lane ramps, malformed point rollback and reentrant recall PASS");return 0;
        }
        if(argc==3&&std::string_view(argv[2])=="atomic-save"){
            Host target(argv[1]);require(target.recall(project(.5f,.5f)),"initial group");target.start();
            Queue first,second;first.id=target.lane;second.id=target.second;
            Changes changes;changes.queues={&first,&second};
            unsigned rejected=0;
            changes.onData=[&](int32 i){
                if(i!=1)return;
                Stream partial;
                require(target.component->getState(&partial)!=kResultOk&&partial.data.empty(),"partial group serialized");
                ++rejected;
            };
            for(unsigned iteration=0;iteration<20;++iteration){
                first.points={{0,.75}};second.points={{0,.25}};
                expect(target.run(&changes),1.f);
                require(target.state().data==project(.75f,.25f).data,"completed group saved");
                first.points={{0,.5}};second.points={{0,.5}};
                ProcessData flush{};flush.inputParameterChanges=&changes;
                require(target.audio->process(flush)==kResultOk,"zero-frame group flush");
                require(target.state().data==project(.5f,.5f).data,"completed flush saved");
                expect(target.run(),1.f);
            }
            require(rejected==40,"all partial group saves exercised");
            target.close();std::puts("Public automation: 40 partial-group saves rejected, completed process/flush state and PCM PASS");return 0;
        }
        if(argc==3&&std::string_view(argv[2])=="offsets"){
            Host target(argv[1]);
            require(target.recall(project(.5f,.5f)),"initial timing state");
            target.start();
            expect(target.run(),1.f);
            Queue q;q.id=target.lane;q.points={{58,.5},{59,.75}};
            Changes change;change.queues.push_back(&q);
            const auto rendered=target.run(&change);
            for(unsigned i=0;i<128;++i){
                const float gain=i<59?1.f:std::sqrt(10.f);
                require(std::abs(rendered[2*i]-.25f*gain)<2e-6f&&std::abs(rendered[2*i+1]+.5f*gain)<2e-6f,"offset 59 complete stereo PCM");
            }
            require(target.state().data==project(.75f,.5f).data,"offset state");
            target.close();std::puts("Public automation: step at offset 59, all 128 stereo frames and final state PASS");return 0;
        }
#if !defined(_WIN32)
        if(argc==3&&std::string_view(argv[2])=="lock"){
            Host target(argv[1]);
            require(target.recall(project(.5f,.5f)),"initial trace state");
            target.start();
            const auto begin=reinterpret_cast<void(*)()>(dlsym(RTLD_DEFAULT,"rr_audit_lock_begin"));
            const auto end=reinterpret_cast<void(*)()>(dlsym(RTLD_DEFAULT,"rr_audit_lock_end"));
            require(begin&&end,"preloaded trace");
            expect(target.run(),1.f);
            begin();
            const auto rendered=target.run();
            end();
            expect(rendered,1.f);
            target.close();
            return 0;
        }
#endif
        if(argc==3&&std::string_view(argv[2])=="reject"){
            Host target(argv[1]);
            auto invalid=project(.75f,.5f);
            invalid.data.back()^=1;
            invalid.maxRead=8192;
            const auto code=target.component->setState(&invalid);
            std::printf("return from setState(CRC failure)=%d\n",code);
            target.close();
            return code==kResultFalse?0:1;
        }
        if(argc==3&&std::string_view(argv[2])=="factory-classes"){
            Host target(argv[1]);
            require(target.factory->countClasses()==2,"exact factory class count");
            for(int32 i=0;i<2;++i){
                PClassInfo info{};
                require(target.factory->getClassInfo(i,&info)==kResultOk,"factory manifest class");
                // Match SDK UID string format, including COM-compatible GUID fields.
               #if COM_COMPATIBLE
                constexpr std::array<unsigned,16> order{3,2,1,0,5,4,7,6,8,9,10,11,12,13,14,15};
               #else
                constexpr std::array<unsigned,16> order{0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15};
               #endif
                std::printf("FACTORY_CLASS=%s|",info.category);
                for(auto n:order)std::printf("%02X",static_cast<unsigned>(static_cast<unsigned char>(info.cid[n])));
                std::puts("");
            }
            target.close();return 0;
        }
        require(argc==2,"unknown host test mode");
        Host a(argv[1]);
        factoryBoundaryTest(*a.factory);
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
