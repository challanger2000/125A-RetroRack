#pragma once
// Audit-only diagnostics against the real public VST3 interfaces.
// Included by vst3_host.cpp after Host, Stream and fixture helpers.
struct AuditCounts {
    unsigned reproduced{}, corrected{}, inconclusive{};
    void record(const char* id, const char* scene, double rate, bool defect, bool good) {
        const char* result=defect&&!good?"REPRODUCED":good&&!defect?"NO_DEFECT_IN_SCENE":"INCONCLUSIVE";
        if(defect&&!good)++reproduced;else if(good&&!defect)++corrected;else ++inconclusive;
        std::printf("AUDIT_CASE id=%s scene=%s rate=%.0f result=%s\n",id,scene,rate,result);
    }
};
static Stream auditConfig(unsigned type,std::span<const float> p){
    require(p.size()<=13,"audit config count");
    Stream s;encode32(s,magic);encode32(s,920);encodeFloat(s,1.f);encodeFloat(s,0.f);encode32(s,1);encode32(s,1);
    s.data.push_back(std::uint8_t(type));s.data.push_back(0);
    for(unsigned k=0;k<14;++k)encodeFloat(s,k<p.size()?p[k]:0.f);
    encode32(s,crc32(s.data));return s;
}
static ParamID auditLane(Host& h,unsigned lane){
    const std::string name="Slot 1 P"+std::to_string(lane+1);
    const std::u16string title(name.begin(),name.end());
    for(const auto& info:h.metadata)if(std::u16string_view(info.title)==title)return info.id;
    throw std::runtime_error("audit lane identity");
}
static void auditRender(Host& h,double rate,int n,std::uint64_t cursor,bool playing,int32 mode,
                        float* l,float* r,float* a,float* b,IParameterChanges* edits=nullptr){
    std::fill_n(a,n,std::numeric_limits<float>::quiet_NaN());std::fill_n(b,n,std::numeric_limits<float>::quiet_NaN());
    float* in[]{l,r};float* out[]{a,b};AudioBusBuffers from{},to{};
    from.numChannels=to.numChannels=2;from.channelBuffers32=in;to.channelBuffers32=out;
    ProcessContext context{};context.sampleRate=rate;context.state=playing?ProcessContext::kPlaying:0;
    context.projectTimeSamples=Steinberg::int64(cursor);
    ProcessData data{};data.processMode=mode;data.symbolicSampleSize=kSample32;data.numSamples=n;
    data.numInputs=data.numOutputs=1;data.inputs=&from;data.outputs=&to;data.processContext=&context;data.inputParameterChanges=edits;
    require(h.audio->process(data)==kResultOk,"audit render rejected");
    for(int i=0;i<n;++i)require(std::isfinite(a[i])&&std::isfinite(b[i]),"audit render incomplete/nonfinite");
}
static void auditStoppedController(const char* module,AuditCounts& counts){
    for(double rate:{44100.,48000.,88200.,96000.})for(bool deactivate:{false,true})for(bool playing:{false,true}){
        Host h(module);auto old=project(.5f,.5f),desired=project(.75f,.5f);
        require(h.recall(old),"audit stopped baseline");h.start(rate);
        std::array<float,128> l{},r{},a{},b{};l.fill(.25f);r.fill(-.5f);
        auditRender(h,rate,128,0,playing,kRealtime,l.data(),r.data(),a.data(),b.data());
        require(a==l&&b==r,"audit stopped baseline PCM");
        require(h.audio->setProcessing(false)==kResultOk,"audit stop");
        if(deactivate){require(h.component->setActive(false)==kResultOk,"audit deactivate");h.active=false;}
        require(h.controller->setParamNormalized(h.lane,.75)==kResultOk,"audit stopped write return");
        const auto saved=h.state().data;
        if(deactivate)h.start(rate);else require(h.audio->setProcessing(true)==kResultOk,"audit restart");
        const auto pcm=h.run();h.close();
        auto matches=[&](double gain){for(unsigned i=0;i<128;++i)if(!std::isfinite(pcm[2*i])||!std::isfinite(pcm[2*i+1])||std::abs(pcm[2*i]-.25*gain)>2e-6||std::abs(pcm[2*i+1]+.5*gain)>2e-6)return false;return true;};
        const bool defect=saved==old.data&&matches(1.),good=saved==desired.data&&matches(std::sqrt(10.));
        if(!playing)require(good&&!defect,"nonplaying positive control failed");
        else counts.record("A-MDA-03",deactivate?"play-stop-deactivate-edit":"play-stop-edit",rate,defect,good);
    }
}
static void auditLimiter(const char* module,AuditCounts& counts){
    constexpr std::array<float,5> defaults{.60f,.60f,.50f,.15f,.40f};
    const auto config=auditConfig(5,defaults);
    for(double rate:{44100.,48000.,88200.,96000.})for(unsigned lane=0;lane<defaults.size();++lane){
        Stream saved;
        auto render=[&](bool touch,bool reopen=false,bool reactivate=false){
            Host h(module);require(h.recall(reopen?saved:config),"audit Limiter recall");h.start(rate);
            if(touch){Queue q;q.id=auditLane(h,lane);Changes changes;changes.queues={&q};
                q.points={{0,defaults[lane]>.5f?.25:.75}};require(h.run(&changes,0,0)==std::array<float,256>{},"audit limiter silent edit");
                q.points={{0,double(defaults[lane])}};require(h.run(&changes,0,0)==std::array<float,256>{},"audit limiter silent reset");}
            auto state=h.state();
            if(touch)saved=state;
            else require(state.data==(reopen?saved.data:config.data),"audit Limiter configuration changed");
            if(reactivate){
                require(h.audio->setProcessing(false)==kResultOk&&h.component->setActive(false)==kResultOk,"Limiter history deactivate");
                h.active=false;h.start(rate);
                require(h.state().data==state.data,"Limiter history retained on activation");
            }
            auto pcm=h.run(nullptr,.7f,.63f);h.close();for(float x:pcm)require(std::isfinite(x),"audit Limiter invalid PCM");return pcm;
        };
        const auto cold=render(false),live=render(true),same=render(true),recalled=render(false,true);
        require(live==same,"audit Limiter repeat control");
        require(live==render(true,false,true),"Limiter reactivation preserves setter PCM");
        const float threshold=float(std::pow(10.,2.*defaults[0]-2.));const float output=float(std::pow(10.,2.*defaults[1]-1.));
        const float detector=.5f*(.7f+.63f);
        const float gCold=1.f-float(std::pow(10.,-.01-2.*defaults[3]))*(detector-threshold);
        const float gLive=1.f-float(std::pow(10.,-2.*defaults[3]))*(detector-threshold);
        const bool matchesCold=std::abs(cold[0]-.7f*output*gCold)<2e-6f;
        const bool matchesLive=std::abs(live[0]-.7f*output*gLive)<2e-6f;
        const auto scene="lane-"+std::to_string(lane);
        // Both original laws must remain; the corrected project remembers
        // which one was active, rather than forcing all defaults to one law.
        const bool originalLaws=cold!=live&&matchesCold&&matchesLive;
        counts.record("A-MDA-05",scene.c_str(),rate,originalLaws&&recalled!=live,
                      originalLaws&&recalled==live&&saved.data!=config.data);
    }
}
static void auditThruZero(const char* module,AuditCounts& counts){
    constexpr std::array<float,5> defaults{.3f,.43f,.47f,.3f,1.f};const auto config=auditConfig(14,defaults);
    for(double rate:{44100.,48000.,88200.,96000.}){
        Stream saved;
        auto render=[&](bool touch,bool reopen=false,bool reactivate=false){
            Host h(module);require(h.recall(reopen?saved:config),"audit ThruZero recall");h.start(rate);
            std::array<float,256> l{},r{},a{},b{};
            if(touch){Queue q;q.id=auditLane(h,3);Changes changes;changes.queues={&q};q.points={{0,.75}};
                auditRender(h,rate,1,0,false,kRealtime,l.data(),r.data(),a.data(),b.data(),&changes);
                q.points={{0,double(defaults[3])}};auditRender(h,rate,1,1,false,kRealtime,l.data(),r.data(),a.data(),b.data(),&changes);
            }else auditRender(h,rate,1,0,false,kRealtime,l.data(),r.data(),a.data(),b.data());
            // Feedback setter resets phase. Both paths begin with exactly
            // one silent sample of phase progression and all-zero delay history.
            require(a[0]==0&&b[0]==0,"audit ThruZero aligned configuration");
            auto state=h.state();
            if(touch)saved=state;
            else require(state.data==(reopen?saved.data:config.data),"audit ThruZero saved configuration");
            if(reactivate){
                require(h.audio->setProcessing(false)==kResultOk&&h.component->setActive(false)==kResultOk,"ThruZero history deactivate");
                h.active=false;h.start(rate);
                require(h.state().data==state.data,"ThruZero history retained on activation");
                auditRender(h,rate,1,0,false,kRealtime,l.data(),r.data(),a.data(),b.data());
            }
            std::vector<float> result;result.reserve(8192);
            for(unsigned block=0;block<16;++block){for(unsigned i=0;i<256;++i){const float t=float(block*256+i+1);l[i]=.3f*std::sin(t*.043f);r[i]=.24f*std::cos(t*.071f);}
                auditRender(h,rate,256,block*256,false,kRealtime,l.data(),r.data(),a.data(),b.data());
                for(unsigned i=0;i<256;++i){result.push_back(a[i]);result.push_back(b[i]);}}
            h.close();return result;
        };
        const auto cold=render(false),live=render(true),same=render(true),recalled=render(false,true);
        require(live==same,"audit ThruZero repeat control");
        require(live==render(true,false,true),"ThruZero reactivation preserves setter PCM");
        double peak=0;for(unsigned i=0;i<cold.size();++i)peak=std::max(peak,std::abs(double(cold[i])-live[i]));
        std::printf("AUDIT_THRUZERO rate=%.0f peak_error=%g\n",rate,peak);
        counts.record("A-MDA-06","feedback-reset",rate,peak>1e-4&&recalled!=live,peak>1e-4&&recalled==live&&saved.data!=config.data);
    }
}
static void auditTone(const char* module,AuditCounts& counts){
    for(double rate:{44100.,48000.,88200.,96000.})for(unsigned mode:{6u,7u,8u}){
        const std::array<float,8> p{(float(mode)+.25f)/8.9f,.4f,.5f,.1f,.8f,0.f,0.f,1.f};
        const auto config=auditConfig(28,p);
        auto render=[&](int block,int32 processMode){
            Host h(module);require(h.recall(config),"audit TestTone recall");h.start(rate,processMode);
            std::array<float,512> l{},r{},a{},b{};std::vector<float> result;const int total=int(rate*7);result.reserve(total);
            for(int offset=0;offset<total;offset+=block){const int n=std::min(block,total-offset);
                auditRender(h,rate,n,unsigned(offset),true,processMode,l.data(),r.data(),a.data(),b.data());
                for(int i=0;i<n;++i){require(a[i]==b[i],"audit TestTone stereo");result.push_back(a[i]);}}
            h.close();return result;
        };
        const auto a=render(64,kRealtime),same=render(64,kOffline),b=render(512,kOffline);
        require(a==same,"audit TestTone same partition mode control");
        size_t first=a.size(),changed=0;double peak=0;
        for(size_t i=0;i<a.size();++i)if(a[i]!=b[i]){first=std::min(first,i);++changed;peak=std::max(peak,std::abs(double(a[i])-b[i]));}
        std::printf("AUDIT_TONE rate=%.0f mode=%u changed=%zu first=%zu peak_error=%g\n",rate,mode,changed,first,peak);
        const auto scene="mode-"+std::to_string(mode);
        counts.record("A-MDA-07",scene.c_str(),rate,changed>0&&first>=size_t(rate*3),changed==0);
    }
}
static int auditKnownFindings(const char* module){
    AuditCounts counts;unsigned harnessErrors=0;
    auto run=[&](const char* id,auto body){try{body(module,counts);}catch(const std::exception& e){++harnessErrors;std::fprintf(stderr,"AUDIT_HARNESS_ERROR id=%s detail=%s\n",id,e.what());}};
    run("A-MDA-03",auditStoppedController);run("A-MDA-05",auditLimiter);run("A-MDA-06",auditThruZero);run("A-MDA-07",auditTone);
    std::printf("AUDIT_NATIVE_RESULT reproduced=%u no_defect=%u inconclusive=%u harness_errors=%u\n",counts.reproduced,counts.corrected,counts.inconclusive,harnessErrors);
    // Never mark known reproduced faults as a green product test.
    return counts.reproduced||counts.inconclusive||harnessErrors||counts.corrected!=44?1:0;
}
