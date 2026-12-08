// Independent extracted VST2 routine comparison, against CURRENT product
// RackKernel, not the historical portable adapter. Diagnostic only: a
// numerical difference is recorded, never silently counted as fidelity PASS.
#include "../src/Catalog.hpp"
#include "../research/portable-pilot/OriginalReference.hpp"
#include "../research/portable-pilot/OriginalExtra.hpp"
#include "../research/portable-pilot/OriginalBatch3.hpp"
#include "../research/portable-pilot/OriginalBatch4.hpp"
#include "../research/portable-pilot/OriginalBatch5.hpp"
#include "../research/portable-pilot/OriginalBatch6.hpp"
#include "../research/portable-pilot/OriginalBatch7.hpp"
#include "../research/portable-pilot/OriginalBatch8.hpp"
#include "../research/portable-pilot/OriginalTestTone.hpp"
#include "../research/portable-pilot/OriginalBatch9.hpp"
#include <bit>
#include <cstdio>
#include <cstdint>
#include <limits>
#include <vector>
#include <string_view>

using namespace mda_rack;
struct Measurement {
    std::size_t words{},differences{},refActive{},productActive{},invalidRef{},invalidProduct{};
    double peakRef{},peakProduct{},maxError{},energyRef{},energyError{};
    void add(float ref,float product) noexcept {
        ++words;
        if(!std::isfinite(ref)){++invalidRef;return;}
        if(!std::isfinite(product)){++invalidProduct;return;}
        refActive+=ref!=0.f;productActive+=product!=0.f;
        differences+=std::bit_cast<std::uint32_t>(ref)!=std::bit_cast<std::uint32_t>(product);
        peakRef=std::max(peakRef,std::abs(double(ref)));
        peakProduct=std::max(peakProduct,std::abs(double(product)));
        const double err=double(product)-ref;
        maxError=std::max(maxError,std::abs(err));energyRef+=double(ref)*ref;energyError+=err*err;
    }
};
static unsigned cases=0,productFaults=0;
template<class Original> void measure(Fx type,const char* name){
    constexpr unsigned frames=32768;
    for(float rate:{44100.f,48000.f,88200.f,96000.f})for(int scene=0;scene<2;++scene){
        original_batch7::reference_seed=original_batch8::reference_seed=original_batch9::reference_seed=original_tone::reference_seed=1;
        auto ref=std::make_unique<Original>(rate);
        auto product=std::make_unique<RackKernel>(type);
        if(!product->prepare(rate)){++productFaults;continue;}
        // Default constructor scenario and active, deliberately non-silent
        // signal scenario. Apply the same explicit normalized setters to
        // both sides, preserving their order. No extreme control sweeps
        // of unsafe historical source in this diagnostic.
        auto set=[&](unsigned k,float v){
            ref->setParameter(int(k),v);
            if(!product->set(k,v))++productFaults;
        };
        if(scene){
            if(type==Fx::TestTone){set(0,0.f);set(1,.4f);set(6,0.f);}
            else if(type==Fx::RePsycho){set(3,0.f);}
            else if(type==Fx::TalkBox){set(1,.15f);}
            else if(type==Fx::VocInput){set(1,.75f);}
            else if(type==Fx::BeatBox){set(11,.25f);}
            else if(type==Fx::Detune){set(0,.35f);}
            else if(type==Fx::Dynamics){set(1,.4f);}
            else if(type==Fx::RezFilter){set(1,.35f);set(6,.5f);}
            else if(type!=Fx::SpecMeter&&product->count())set(0,.37f);
        }
        // Every original pointer has a valid preceding element (legacy
        // pre-decrement idiom). Separate input copies prevent an original
        // mutating input from changing the product stimulus.
        std::vector<float> l(frames+1),r(frames+1),rl(frames+1),rr(frames+1),
            a(frames+1),b(frames+1),x(frames+1),y(frames+1);
        for(unsigned i=1;i<=frames;++i){
            const double t=double(i-1)/rate;
            if(i<=frames*3/4){
                l[i]=float(.12*std::sin(6.283185307179586*437*t)+.06*std::cos(6.283185307179586*137*t));
                r[i]=float(.09*std::sin(6.283185307179586*683*t)-.04*std::cos(6.283185307179586*179*t));
                if(scene&&(i%4096)==1){l[i]=.6f;r[i]=.4f;}
            }
        }
        rl=l;rr=r;
        constexpr unsigned lengths[]{63,128,512,31};
        bool valid=true;unsigned block=0;
        for(unsigned at=1;at<=frames;){
            const unsigned n=std::min(lengths[block++%4],frames-at+1);
            float* in[]{rl.data()+at,rr.data()+at};
            float* out[]{a.data()+at,b.data()+at};
            ref->processReplacing(in,out,int(n));
            if(!product->process({l.data()+at,n},{r.data()+at,n},{x.data()+at,n},{y.data()+at,n})||!product->finite()){
                valid=false;break;
            }
            at+=n;
        }
        Measurement m;
        if(valid)for(unsigned i=1;i<=frames;++i){m.add(a[i],x[i]);m.add(b[i],y[i]);}
        ++cases;productFaults+=!valid||m.invalidProduct!=0;
        const double relative=m.energyRef>0?std::sqrt(m.energyError/m.energyRef):
            m.energyError==0?0.:std::numeric_limits<double>::infinity();
        std::printf("ORIGINAL_RACK name=%s rate=%.0f scene=%d words=%zu bitdiff=%zu ref_active=%zu product_active=%zu ref_invalid=%zu product_invalid=%zu ref_peak=%.9g product_peak=%.9g max_abs=%.9g rel_rms=%.9g valid=%d\n",
            name,rate,scene,m.words,m.differences,m.refActive,m.productActive,m.invalidRef,m.invalidProduct,m.peakRef,m.peakProduct,m.maxError,relative,int(valid));
        std::fflush(stdout);
    }
}
int main(){
    Measurement check;
    check.add(.25f,.25f);check.add(-.5f,-.5f);
    if(check.differences||check.maxError||check.refActive!=2)return 2;
    check.add(.25f,.125f);
    if(check.differences!=1||check.maxError!=.125||check.energyError!=.015625)return 3;
    check.add(0.f,std::numeric_limits<float>::quiet_NaN());
    if(check.invalidProduct!=1)return 4;
    measure<original_reference::Overdrive>(Fx::Overdrive, "Overdrive");
    measure<original_reference::RingMod>(Fx::RingMod, "RingMod");
    measure<original_reference::Envelope>(Fx::Envelope, "Envelope");
    measure<original_reference::Transient>(Fx::Transient, "Transient");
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
    measure<original_batch5::MultiBand>(Fx::MultiBand, "MultiBand");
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
    std::printf("ORIGINAL_RACK_RESULT effects=34 cases=%u product_faults=%u fidelity=DIAGNOSTIC_ONLY looplex_original=NOT_RUN\n",cases,productFaults);
    return cases==272&&!productFaults?0:1;
}
