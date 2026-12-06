#define main unchanged_repository_host_main
#include "vst3_host.cpp"
#undef main
#include "public.sdk/source/vst/vstpresetfile.h"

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

static bool checkStandardFileStream(const char* module,const char* path) {
    Host host(module);
    const auto before=project(.50f,.50f), requested=project(.75f,.5f);
    require(host.recall(before),"baseline native state");
    host.start();
    expect(host.run(),1.f);
    auto* out=std::fopen(path,"wbx");
    require(out!=nullptr,"create unique direct-file fixture");
    require(std::fwrite(requested.data.data(),1,requested.data.size(),out)==requested.data.size() && std::fclose(out)==0,"write direct-file fixture");
    auto* stream=FileStream::open(path,"rb");
    require(stream!=nullptr,"open actual pinned Steinberg FileStream");
    const bool direct=host.component->setState(stream)==kResultOk;
    const auto directBytes=host.state().data;
    const auto directPcm=host.run();
    expect(directPcm,direct?std::sqrt(10.f):1.f);
    require(directBytes==(direct?requested.data:before.data),"direct outcome bytes");
    bool boundedAccepted=false;
    {
        ReadOnlyBStream bounded(stream,0,static_cast<Steinberg::TSize>(requested.data.size()));
        boundedAccepted=host.component->setState(&bounded)==kResultOk;
        require(boundedAccepted && host.state().data==requested.data,"official bounded control");
        expect(host.run(),std::sqrt(10.f));
    }
    stream->release();
    host.close();
    std::printf("VST3_FILE_STREAM requested_bytes=%zu direct_accepted=%d direct_left=%.9g bounded_accepted=%d\n",
                requested.data.size(),direct,directPcm[0],boundedAccepted);
    return direct;
}

static float snare(unsigned channel,unsigned frame) {
    return channel ? -.125f + float(frame%61)*.0004f : .0875f - float(frame%39)*.00035f;
}
static int16_t loopWord(unsigned channel,unsigned frame) {
    return channel ? int16_t(3456-int(frame%43)*89) : int16_t(-6789+int(frame%67)*123);
}
constexpr unsigned snareFrames=640,loopFrames=509;
constexpr float masterMix=.75f,trimNormal=.85f;

static Stream authoredMixedProject(unsigned rate) {
    Stream config;
    for (auto v : {0x7552444du,920u,std::bit_cast<uint32_t>(masterMix),0u,(1u<<3)|(1u<<7)|(1u<<9),3u}) encode32(config,v);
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

int main(int argc,char** argv) {
    try {
        require(argc==3,"arguments: module scratch-path");
        const bool direct=checkStandardFileStream(argv[1],argv[2]);
        const bool concurrent=checkConcurrentSave(argv[1]);
        checkMixedAssets(argv[1]);
        return direct && concurrent ? 0 : 1;
    } catch (const std::exception& e) {
        std::fprintf(stderr,"HARNESS ERROR: %s\n",e.what());
        return 2;
    }
}
