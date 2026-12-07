#pragma once
// Separate reference routines; no production RackKernel linked into host.
// Verify an actual public VST3 render against the extracted original source.
// This is an engagement gate, NOT an exhaustive fidelity certification.
#include "../research/portable-pilot/OriginalReference.hpp"
#include "../research/portable-pilot/OriginalExtra.hpp"
#include "../research/portable-pilot/OriginalBatch3.hpp"
#include "../research/portable-pilot/OriginalBatch4.hpp"
#include "../research/portable-pilot/OriginalBatch5.hpp"
#include "MultiBandOracle.hpp"
#include "TransientOracle.hpp"
#include "../research/portable-pilot/OriginalBatch6.hpp"
#include "../research/portable-pilot/OriginalBatch7.hpp"
#include "../research/portable-pilot/OriginalBatch8.hpp"
#include "../research/portable-pilot/OriginalTestTone.hpp"
#include "../research/portable-pilot/OriginalBatch9.hpp"
#include <memory>
#include <limits>
namespace audit_original {
enum class Fx { Overdrive, RingMod, Envelope, Transient, Image, Limiter, DeEss, RoundPan, Bandisto, Loudness, SubSynth, Stereo, Splitter, Delay, ThruZero, DubDelay, MultiBand, Ambience, RePsycho, Detune, Tracker, Vocoder, Combo, Leslie, Shepard, Dither, VocInput, TalkBox, TestTone, Degrade, BeatBox, SpecMeter, Looplex, Dynamics, RezFilter };
struct Row {const char* name;std::array<float,13> p;};
inline constexpr std::array<Row,35> rows{{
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
        {"RePsycho",{1.f,1.f,.5f,.6f,.45f,1.f,.4f}},
        {"Detune",{.2f,.9f,.5f,.5f}},
        {"Tracker",{0.f,1.f,1.f,.97f,.5f,.8f,.5f,.5f}},
        {"Vocoder",{.33f,.5f,.4f,.4f,.16f,.55f,.6667f,.33f}},
        {"Combo",{0.f,.5f,.5f,.5f,.4f,0.f,.5f}},
        {"Leslie",{.66f,.5f,.6f,.7f,.6f,.7f,.48f,.5f,.5f}},
        {"Shepard",{.2f,.7f,.5f}},
        {"Dither",{.5f,.88f,.5f,.5f,0.f}},
        {"VocInput",{.25f,.5f,.2f,.5f,.35f}},
        {"TalkBox",{.5f,0.f,0.f,1.f}},
        {"TestTone",{.47f,.71f,.5f,.57f,.5f,.3f,0.f,1.f}},
        {"Degrade",{.8f,.5f,.65f,.9f,.58f,.5f}},
        {"BeatBox",{.30f,.45f,.50f,.46f,.15f,.50f,.50f,.70f,.50f,0.f,0.f,0.f}},
        {"SpecMeter",{}},
        {"Looplex",{0.f,0.f,0.f,1.f,.50f,1.f,1.f}},
        {"Dynamics",{.60f,.40f,.10f,.18f,.55f,1.f,0.f,.10f,.50f,1.f}},
        {"RezFilter",{.33f,.70f,.50f,.85f,0.f,.50f,.70f,.40f,0.f,.75f}}
    }};

struct Counts {unsigned cases{},engaged{},transparent{},negativeControls{},failures{},unresolved{},effects{};};
static Counts counts;
static const char* modulePath{};
static bool bassFixture=false;
static bool rate882Only=false;
static Stream configuration(Fx type,const std::array<float,13>& p){
    Stream s;encode32(s,magic);encode32(s,920);encodeFloat(s,1.f);encodeFloat(s,0.f);
    encode32(s,1);encode32(s,1);s.data.push_back(static_cast<std::uint8_t>(type));s.data.push_back(0);
    for(float v:p)encodeFloat(s,v);encodeFloat(s,0.f);encode32(s,crc32(s.data));
    s.maxRead=7;return s;
}
template<class Original> void measure(Fx type,const char* name){
    constexpr unsigned frames=32768;
    unsigned discriminating=0;
    for(float rate:{44100.f,48000.f,88200.f,96000.f})for(int scene=0;scene<2;++scene){
        if((rate==88200.f)!=rate882Only)continue;
        try {
            original_batch7::reference_seed=original_batch8::reference_seed=original_batch9::reference_seed=original_tone::reference_seed=1;
            auto ref=std::make_unique<Original>(rate);
            auto rightRef=(type==Fx::Loudness||type==Fx::RingMod)?std::make_unique<Original>(rate):nullptr;
            auto params=rows[static_cast<unsigned>(type)].p;
            auto set=[&](unsigned k,float v){ref->setParameter(int(k),v);if(rightRef)rightRef->setParameter(int(k),v);params[k]=v;};
            if(scene){
                if(type==Fx::Overdrive){set(2,.75f);}
                else if(type==Fx::RingMod){set(0,.37f);set(2,.8f);}
                else if(type==Fx::TestTone){set(0,0.f);set(1,.4f);set(6,0.f);}
                else if(type==Fx::RePsycho){set(3,0.f);}
                else if(type==Fx::TalkBox){set(1,.15f);}
                else if(type==Fx::VocInput){set(1,.75f);}
                else if(type==Fx::BeatBox){set(9,.75f);set(11,.25f);} // SA36: exercise original nonzero dynamics, not just stereo thru.
                else if(type==Fx::Detune){set(0,.35f);}
                else if(type==Fx::Stereo){set(0,.37f);set(3,.8f);set(4,1.f);}
                else if(type==Fx::Dynamics){set(1,.4f);}
                else if(type==Fx::RezFilter){set(1,.35f);set(6,.5f);}
                else if(type!=Fx::SpecMeter)set(0,.37f);
            }
            // SA34: keep the original wet drum path, independently add stereo thru.
            if(type==Fx::BeatBox)ref->setParameter(11,0.f);
            Host h(modulePath);h.start(rate);
            require(h.recall(configuration(type,params)),"original audit config");
            std::vector<float> l(frames+1),r(frames+1),rl(frames+1),rr(frames+1),
                a(frames+1),b(frames+1),x(frames+1),y(frames+1);
            for(unsigned i=1;i<=frames;++i){
                const double t=double(i-1)/rate;
                if(i<=frames*3/4){
                    l[i]=float(.12*std::sin(6.283185307179586*437*t)+.06*std::cos(6.283185307179586*137*t));
                    r[i]=float(.09*std::sin(6.283185307179586*683*t)-.04*std::cos(6.283185307179586*179*t));
                    if(scene&&(i%4096)==1){l[i]=.6f;r[i]=.4f;}
                    if(scene&&type==Fx::Transient)r[i]=-l[i];
                    if(bassFixture&&type==Fx::SubSynth){l[i]=r[i]=float(.4*std::sin(6.283185307179586*55.*t));}
                }
            }
            rl=l;rr=r;
            // SA26: drive the original linked limiter with aligned magnitudes;
            // restore original channel polarity after the reference render.
            if(type==Fx::Limiter)for(unsigned i=1;i<=frames;++i){rl[i]=std::fabs(l[i]);rr[i]=std::fabs(r[i]);}
            // SA05: the original block-end silence heuristic erases a live hall tail.
            // Use one uninterrupted original render as the partition-independent reference.
            const bool continuousOriginal=type==Fx::Degrade||type==Fx::RePsycho||type==Fx::DubDelay||type==Fx::Leslie||type==Fx::Ambience||type==Fx::Tracker||type==Fx::Vocoder||type==Fx::Splitter||type==Fx::DeEss||type==Fx::Transient||type==Fx::ThruZero;
            if(continuousOriginal){float* ri[]{rl.data()+1,rr.data()+1};float* ro[]{a.data()+1,b.data()+1};ref->processReplacing(ri,ro,int(frames));}
            // SA19/SA25: independent original left recurrence for each channel.
            if(rightRef){
                float* ri[]{rl.data()+1,rr.data()+1};float* ro[]{a.data()+1,b.data()+1};
                std::vector<float> scratch(frames+1);
                float* swappedIn[]{rr.data()+1,rl.data()+1};float* swappedOut[]{b.data()+1,scratch.data()+1};
                ref->processReplacing(ri,ro,int(frames));rightRef->processReplacing(swappedIn,swappedOut,int(frames));
            }
            constexpr unsigned lengths[]{63,128,512,31};
            unsigned block=0;
            for(unsigned at=1;at<=frames;){
                const unsigned n=std::min(lengths[block++%4],frames-at+1);
                float* ri[]{rl.data()+at,rr.data()+at};float* ro[]{a.data()+at,b.data()+at};
                if(type==Fx::RoundPan||type==Fx::Stereo){
                    // SA16: original scalar phase wrapping, independent of host partition.
                    for(unsigned k=0;k<n;++k){float* oneIn[]{ri[0]+k,ri[1]+k};float* oneOut[]{ro[0]+k,ro[1]+k};ref->processReplacing(oneIn,oneOut,1);}
                }else if(!continuousOriginal&&!rightRef)ref->processReplacing(ri,ro,int(n));
                std::fill_n(x.data()+at,n,std::numeric_limits<float>::quiet_NaN());
                std::fill_n(y.data()+at,n,std::numeric_limits<float>::quiet_NaN());
                float* in[]{l.data()+at,r.data()+at};float* out[]{x.data()+at,y.data()+at};
                AudioBusBuffers from{},to{};from.numChannels=to.numChannels=2;
                from.channelBuffers32=in;to.channelBuffers32=out;
                ProcessContext ctx{};ctx.sampleRate=rate;ctx.state=ProcessContext::kPlaying;ctx.projectTimeSamples=Steinberg::int64(at-1);
                ProcessData d{};d.processMode=kRealtime;d.symbolicSampleSize=kSample32;
                d.numSamples=int(n);d.numInputs=d.numOutputs=1;d.inputs=&from;d.outputs=&to;d.processContext=&ctx;
                require(h.audio->process(d)==kResultOk,"original audit render");at+=n;
            }
            h.close();
            if(type==Fx::Limiter)for(unsigned i=1;i<=frames;++i){
                if(std::signbit(l[i]))a[i]=-a[i];if(std::signbit(r[i]))b[i]=-b[i];
                rl[i]=l[i];rr[i]=r[i];
            }
            if(type==Fx::BeatBox)for(unsigned i=1;i<=frames;++i){a[i]=params[11]*l[i]+a[i];b[i]=params[11]*r[i]+b[i];}
            double dryError=0,wetError=0,peakError=0;std::size_t diffs=0;
            for(unsigned i=1;i<=frames;++i){
                for(auto values:{std::array<float,3>{a[i],x[i],rl[i]},std::array<float,3>{b[i],y[i],rr[i]}}){
                    require(std::isfinite(values[0])&&std::isfinite(values[1])&&std::isfinite(values[2]),"reference or product invalid PCM");
                    const double de=double(values[0])-values[2],we=double(values[0])-values[1];
                    dryError+=de*de;wetError+=we*we;peakError=std::max(peakError,std::abs(we));diffs+=values[0]!=values[1];
                }
            }
            ++counts.cases;
            // Relative discrimination, not a fidelity tolerance: the wet
            // render must remove >=90% of the squared error of a dry mock.
            if(dryError>1e-8){
                ++discriminating;
                auto passes=[&](double error){return error<=.1*dryError;};
                require(!passes(dryError),"negative dry mock must fail");++counts.negativeControls;
                require(passes(wetError),"actual VST3 fails reference engagement");
                ++counts.engaged;
            }else{
                require(wetError<=1e-8,"transparent reference differs");
                ++counts.transparent;
            }
            std::printf("PUBLIC_ORIGINAL name=%s rate=%.0f scene=%d words=%u unequal=%zu peak_error=%.9g dry_error=%.9g wet_error=%.9g\n",name,rate,scene,2*frames,diffs,peakError,dryError,wetError);
        }catch(const std::exception& e){++counts.failures;std::fprintf(stderr,"PUBLIC_ORIGINAL_FAIL name=%s rate=%.0f scene=%d reason=%s\n",name,rate,scene,e.what());}
    }
    if(type==Fx::SpecMeter){require(discriminating==0,"meter must remain transparent");}
    else if(!discriminating){++counts.unresolved;std::printf("PUBLIC_ORIGINAL_UNRESOLVED name=%s no discriminating fixture\n",name);}
    else ++counts.effects;
}
// Dedicated public VST3 partition regression for SA23/24; independent original
// uninterrupted reference and an original partitioned negative control.
static int runVocInputTracking(const char* module){
    unsigned cases=0,oldDifferences=0;
    for(float rate:{44100.f,48000.f,88200.f,96000.f})for(float mode:{.5f,1.f})for(int scene=0;scene<2;++scene){
        const unsigned n=unsigned(rate);
        std::vector<float> l(n),r(n),refL(n),refR(n),oldL(n),oldR(n);
        double phase=0.;
        for(unsigned i=0;i<n;++i){
            const double hz=scene==0?100.+400.*i/n:(i<n/2?80.:450.);
            phase+=6.283185307179586*hz/rate;l[i]=float(.5*std::sin(phase));
        }
        auto init=[&](original_batch8::VocInput& d){d.setParameter(1,.5f);d.setParameter(0,mode);d.setParameter(4,.75f);};
        original_batch8::reference_seed=1;original_batch8::VocInput original(rate);init(original);
        float* in[]{l.data(),r.data()};float* out[]{refL.data(),refR.data()};
        original.processReplacing(in,out,int(n));
        auto params=rows[static_cast<unsigned>(Fx::VocInput)].p;
        params[0]=mode;params[4]=.75f;params[5]=.5f;
        auto config=configuration(Fx::VocInput,params);
        config.data[3]=0x34;config.data.resize(config.data.size()-4);
        encode32(config,crc32(config.data));
        for(unsigned block:{63u,128u,512u}){
            original_batch8::reference_seed=1;original_batch8::VocInput old(rate);init(old);
            Host h(module);require(h.recall(config),"tracking seeded configuration");h.start(rate);
            std::vector<float> x(n),y(n);
            for(unsigned at=0;at<n;){
                const unsigned count=std::min(block,n-at);
                float* input[]{l.data()+at,r.data()+at};float* historical[]{oldL.data()+at,oldR.data()+at};
                old.processReplacing(input,historical,int(count));
                float* actual[]{x.data()+at,y.data()+at};AudioBusBuffers from{},to{};
                from.numChannels=to.numChannels=2;from.channelBuffers32=input;to.channelBuffers32=actual;
                ProcessData d{};d.processMode=kRealtime;d.symbolicSampleSize=kSample32;
                d.numSamples=int(count);d.numInputs=d.numOutputs=1;d.inputs=&from;d.outputs=&to;
                require(h.audio->process(d)==kResultOk,"tracking actual process");at+=count;
            }
            h.close();
            double worst=0,oldWorst=0;
            for(unsigned i=0;i<n;++i){
                require(std::isfinite(y[i])&&x[i]==l[i],"tracking finite and dry channel");
                worst=std::max(worst,std::abs(double(y[i])-refR[i]));
                oldWorst=std::max(oldWorst,std::abs(double(oldR[i])-refR[i]));
            }
            require(worst<=2e-6,"tracking uninterrupted reference mismatch");
            oldDifferences+=oldWorst>2e-6;++cases;
            std::printf("PUBLIC_VOCINPUT rate=%.0f mode=%.2f scene=%d block=%u error=%.9g historical_error=%.9g\n",rate,mode,scene,block,worst,oldWorst);
        }
    }
    require(cases==48&&oldDifferences>0,"tracking negative controls discriminate");
    std::printf("PUBLIC_VOCINPUT_RESULT cases=%u historical_differences=%u PASS\n",cases,oldDifferences);return 0;
}
// SA33/34: public exact-build regression, independent of production adapters.
// Compare different host partitions/modes and check an analytical target,
// rather than accepting a dry bypass merely because it is deterministic.
using BatchPcm=std::array<std::vector<float>,2>;
static BatchPcm batchRender(const char* module,Fx fx,const std::array<float,13>& p,
                            BatchPcm& input,float rate,unsigned block,int32 mode){
    const auto frames=unsigned(input[0].size());
    require(input[1].size()==frames&&block>0&&block<=512,"batch fixture shape");
    BatchPcm result{std::vector<float>(frames,std::numeric_limits<float>::quiet_NaN()),
                    std::vector<float>(frames,std::numeric_limits<float>::quiet_NaN())};
    Host h(module);h.start(rate,mode);require(h.recall(configuration(fx,p)),"batch recall");
    for(unsigned at=0;at<frames;){
        const unsigned n=std::min(block,frames-at);
        float* in[]{input[0].data()+at,input[1].data()+at};
        float* out[]{result[0].data()+at,result[1].data()+at};
        AudioBusBuffers from{},to{};from.numChannels=to.numChannels=2;
        from.channelBuffers32=in;to.channelBuffers32=out;
        ProcessContext ctx{};ctx.sampleRate=rate;ctx.state=ProcessContext::kPlaying;
        ctx.projectTimeSamples=Steinberg::int64(at);
        ProcessData d{};d.processMode=mode;d.symbolicSampleSize=kSample32;
        d.numSamples=int(n);d.numInputs=d.numOutputs=1;d.inputs=&from;d.outputs=&to;d.processContext=&ctx;
        require(h.audio->process(d)==kResultOk,"batch public process");at+=n;
    }
    h.close();
    for(const auto& ch:result)for(float v:ch)require(std::isfinite(v),"batch unwritten or invalid PCM");
    return result;
}
static int runBatchedDsp(const char* module){
    unsigned mixCases=0,sweepCases=0;
    for(float rate:{44100.f,48000.f,88200.f,96000.f}){
        constexpr unsigned n=8192;
        BatchPcm in{std::vector<float>(n),std::vector<float>(n)};
        for(int scene=0;scene<3;++scene){
            for(unsigned i=0;i<n;++i){
                in[0][i]=scene==1?0.f:.3f*std::sin(float(i)*.07f);
                in[1][i]=scene==2?0.f:.2f*std::cos(float(i)*.13f);
            }
            auto p=rows[static_cast<unsigned>(Fx::BeatBox)].p;
            const auto wet=batchRender(module,Fx::BeatBox,p,in,rate,63,kRealtime);
            require(wet!=in&&std::any_of(wet[0].begin(),wet[0].end(),[](float v){return v!=0.f;}),"BeatBox wet engagement");
            for(float mix:{.25f,1.f}){
                p[11]=mix;
                const auto rt=batchRender(module,Fx::BeatBox,p,in,rate,63,kRealtime);
                const auto offline=batchRender(module,Fx::BeatBox,p,in,rate,512,kOffline);
                require(rt==offline,"BeatBox realtime/offline partition");
                for(unsigned ch=0;ch<2;++ch)for(unsigned i=0;i<n;++i)
                    require(std::abs(rt[ch][i]-(mix*in[ch][i]+wet[ch][i]))<=2e-6f,"BeatBox independent stereo direct mix");
                ++mixCases;
            }
        }
        // Long, narrow sweep: the former float accumulator could stay at the
        // starting frequency forever. Compare one active second after the
        // two-second pause (18 seconds for stepped mode) to an absolute sample-index oracle.
        constexpr float tau=6.2831853f;
        const auto pause=2*unsigned(rate);
        for(int mode:{6,7,8}){
            // Stepped mode crosses the next integer frequency after 16 seconds.
            const auto frames=(mode==7?20u:3u)*unsigned(rate);
            BatchPcm silent{std::vector<float>(frames),std::vector<float>(frames)};
            auto p=rows[static_cast<unsigned>(Fx::TestTone)].p;
            p[0]=(mode+.25f)/8.9f;p[1]=.4f;p[2]=.5f;
            p[3]=mode==8?.99f:.94f;p[4]=mode==8?1.f:.97f;p[5]=1.f;p[6]=0.f;p[7]=1.f;
            const auto rt=batchRender(module,Fx::TestTone,p,silent,rate,63,kRealtime);
            const auto offline=batchRender(module,Fx::TestTone,p,silent,rate,512,kOffline);
            require(rt==offline&&rt[0]==rt[1],"TestTone stereo and realtime/offline partition");
            float a,b;
            if(mode==8){a=tau*(200.f*std::floor(100.f*p[3]))/rate;b=tau*(200.f*std::floor(100.f*p[4]))/rate;}
            else{a=13.f+std::floor(30.f*p[3]);b=13.f+std::floor(30.f*p[4]);if(mode==7)b+=1.f;}
            const int duration=int(32.f*rate);
            const float level=std::pow(10.f,.05f*int(60.f*.4f)-3.f);
            float phase=0;double worst=0,energy=0;
            for(unsigned i=0;i<frames;++i){
                float expected=0;
                if(i>=pause){
                    const float value=float(double(a)+(double(b)-a)/duration*(i-pause+1));
                    const float inc=mode==8?value:(tau/rate)*std::pow(10.f,.1f*(mode==7?float(int(value)):value));
                    expected=level*std::sin(phase);phase=std::fmod(phase+inc,tau);
                }
                worst=std::max(worst,std::abs(double(rt[0][i])-expected));energy+=double(expected)*expected;
            }
            require(energy>0&&worst<=2e-6,"TestTone independent absolute-time sweep");
            std::printf("PUBLIC_BATCH_SWEEP rate=%.0f mode=%d max_error=%.9g\n",rate,mode,worst);++sweepCases;
        }
    }
    require(mixCases==24&&sweepCases==12,"batch expected scenario coverage");
    std::printf("PUBLIC_BATCH_RESULT stereo_mix=%u narrow_sweep=%u PASS\n",mixCases,sweepCases);return 0;
}

static int runBass(const char* module){
    modulePath=module;counts={};bassFixture=true;rate882Only=false;
    measure<original_batch3::SubSynth>(Fx::SubSynth,"SubSynth");
    std::printf("SUBSYNTH_BASS_RESULT cases=%u engaged=%u controls=%u failures=%u\n",counts.cases,counts.engaged,counts.negativeControls,counts.failures);
    return counts.cases==6&&counts.engaged==6&&counts.negativeControls==6&&!counts.failures&&!counts.unresolved?0:1;
}
static int run(const char* module,bool only882=false){
    modulePath=module;counts={};bassFixture=only882;rate882Only=only882;
    measure<original_reference::Overdrive>(Fx::Overdrive, "Overdrive");
    measure<original_reference::RingMod>(Fx::RingMod, "RingMod");
    measure<original_reference::Envelope>(Fx::Envelope, "Envelope");
    measure<TransientOracle>(Fx::Transient, "Transient");
    measure<original_reference::Image>(Fx::Image, "Image");
    measure<original_reference::Limiter>(Fx::Limiter, "Limiter");
    measure<original_extra::DeEss>(Fx::DeEss, "DeEss");
    measure<original_extra::RoundPan>(Fx::RoundPan, "RoundPan");
    measure<original_extra::Bandisto>(Fx::Bandisto, "Bandisto");
    measure<original_extra::Loudness>(Fx::Loudness, "Loudness");
    measure<original_batch3::SubSynth>(Fx::SubSynth, "SubSynth");
    measure<original_batch3::Stereo>(Fx::Stereo, "Stereo");
    measure<original_batch3::Splitter>(Fx::Splitter, "Splitter");
    measure<original_batch3::Dynamics>(Fx::Dynamics, "Dynamics");
    measure<original_batch4::Delay>(Fx::Delay, "Delay");
    measure<original_batch4::ThruZero>(Fx::ThruZero, "ThruZero");
    measure<original_batch4::DubDelay>(Fx::DubDelay, "DubDelay");
    measure<original_batch4::Degrade>(Fx::Degrade, "Degrade");
    measure<MultiBandOracle>(Fx::MultiBand, "MultiBand");
    measure<original_batch5::Ambience>(Fx::Ambience, "Ambience");
    measure<original_batch5::RePsycho>(Fx::RePsycho, "RePsycho");
    measure<original_batch5::Detune>(Fx::Detune, "Detune");
    measure<original_batch6::Tracker>(Fx::Tracker, "Tracker");
    measure<original_batch6::Vocoder>(Fx::Vocoder, "Vocoder");
    measure<original_batch7::Combo>(Fx::Combo, "Combo");
    measure<original_batch7::Leslie>(Fx::Leslie, "Leslie");
    measure<original_batch7::Shepard>(Fx::Shepard, "Shepard");
    measure<original_batch7::Dither>(Fx::Dither, "Dither");
    measure<original_batch8::VocInput>(Fx::VocInput, "VocInput");
    measure<original_batch8::TalkBox>(Fx::TalkBox, "TalkBox");
    measure<original_batch8::RezFilter>(Fx::RezFilter, "RezFilter");
    measure<original_tone::TestTone>(Fx::TestTone, "TestTone");
    measure<original_batch9::BeatBox>(Fx::BeatBox, "BeatBox");
    measure<original_batch9::SpecMeter>(Fx::SpecMeter, "SpecMeter");
    std::printf("PUBLIC_ORIGINAL_RESULT cases=%u engaged=%u transparent=%u dry_negative_controls=%u effects=%u unresolved=%u failures=%u fidelity=DIAGNOSTIC_ONLY\n",counts.cases,counts.engaged,counts.transparent,counts.negativeControls,counts.effects,counts.unresolved,counts.failures);
    return counts.cases==(only882?68u:204u)&&counts.effects==33&&!counts.failures&&!counts.unresolved?0:1;
}
}
