#include "../src/ProjectLoopState.hpp"
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <source_location>
using namespace mda_rack;
static void check(bool b,std::source_location loc=std::source_location::current()){
    if(!b){std::fprintf(stderr,"%u: check failed\n",loc.line());std::abort();}
}
static std::vector<uint8_t> bytes(BeatBoxKit k){std::vector<uint8_t> b;check(beatbox_wire::encode(k,2560024,b));return b;}
static std::vector<float> tone(float rate,float hz,float gain,unsigned n){
    std::vector<float> data(n);for(unsigned i=0;i<n;++i)data[i]=float(gain*std::sin(2*std::numbers::pi_v<double>*hz*i/rate));return data;
}
static double error(std::span<const float> data,float rate,float hz,float gain){
    double e=0,ref=0;for(size_t i=256;i+256<data.size();++i){double v=gain*std::sin(2*std::numbers::pi_v<double>*hz*i/rate);e+=(data[i]-v)*(data[i]-v);ref+=v*v;}return std::sqrt(e/ref);
}
static void record(BeatBoxDSP& d,unsigned voice,unsigned count,float amplitude){
    d.setParameter(10,voice==0?.5f:voice==1?.7f:1.f);
    std::array<float,256> l{},r{},a{},b{};l.fill(amplitude);r.fill(-amplitude*.5f);
    const float* in[]{l.data(),r.data()};float* out[]{a.data(),b.data()};
    for(unsigned i=0;i<count;i+=256)d.processReplacing(in,out,int(std::min(256u,count-i)));
    d.setParameter(10,0.f);check(d.finite());
}
int main(){
    unsigned pairs=0;double worst=0,alias=0;
    for(float from:{44100.f,48000.f,88200.f,96000.f})for(float to:{44100.f,48000.f,88200.f,96000.f}){
        auto source=std::make_unique<BeatBoxDSP>(from),dest=std::make_unique<BeatBoxDSP>(to),factory=std::make_unique<BeatBoxDSP>(to);
        auto kit=source->kit();auto l=tone(from,1000,.45f,unsigned(from*.1f)),r=tone(from,700,-.3f,unsigned(from*.1f));
        kit.recorded=4;kit.snareLeft=l;kit.snareRight=r;check(source->restoreKit(kit));
        const auto old=bytes(source->kit());check(beatbox_rate::restoreAtRate(source->kit(),*dest));
        auto result=dest->kit();check(result.rate==to&&result.recorded==4&&result.snareLeft.size()==size_t(std::llround(double(l.size())*to/from)));
        check(bytes(source->kit())==old);
        if(from==to)check(bytes(result)==old);
        else{
            auto f=factory->kit();check(std::equal(result.hats.begin(),result.hats.end(),f.hats.begin(),f.hats.end())&&std::equal(result.kicks.begin(),result.kicks.end(),f.kicks.begin(),f.kicks.end()));
            worst=std::max({worst,error(result.snareLeft,to,1000,.45f),error(result.snareRight,to,700,-.3f)});check(worst<.0002);
        }
        // Exercise wire -> staged adapter path at the new host rate, including mirror.
        using namespace project_pcm;
        std::vector<uint8_t> c(configHeader+configRow+4);put32(c.data(),legacyMagic);put32(c.data()+4,920);put32(c.data()+8,0x3f800000u);put32(c.data()+16,1);put32(c.data()+20,1);c[configHeader]=beatboxType;put32(c.data()+c.size()-4,crc32(Bytes(c).first(c.size()-4)));
        auto capture=std::make_unique<BeatBoxCapture>();source->attachCapture(*capture);project_loops::Capture cap;std::array<project_loops::Entry,1> rows{{{0,nullptr,capture.get()}}};std::vector<uint8_t> saved;
        check(cap.captureAtBoundary(rows)&&cap.encode(c,2560024,saved));cap.release();View v;check(inspect(saved,2560024,v));float staging=0;
        check(project_loops::beatBoxPreparationRate(v,0,to,true,staging)&&staging==to);
        auto loaded=std::make_unique<BeatBoxDSP>(staging);check(project_loops::restoreBeatBoxStaged(v,0,*loaded)&&bytes(loaded->kit())==bytes(result));
        ++pairs;
    }
    for(float to:{44100.f,48000.f}){
        auto input=tone(96000,32000,.5f,9600);std::vector<float> out;check(beatbox_rate::convert(input,96000,to,80000,out));double energy=0;for(size_t i=256;i+256<out.size();++i)energy+=double(out[i])*out[i];alias=std::max(alias,std::sqrt(energy/(out.size()-512))/(.5/std::sqrt(2.)));check(alias<.0001);
    }
    // One-shot must not wrap a tail impulse back to the beginning.
    std::vector<float> impulse(1024),out;impulse.back()=1.f;check(beatbox_rate::convert(impulse,44100,96000,80000,out));for(unsigned i=0;i<512;++i)check(out[i]==0.f);
    std::vector<float> old{.123f};out=old;check(!beatbox_rate::convert(impulse,44100,96000,1,out)&&out==old);
    impulse[10]=std::numeric_limits<float>::infinity();check(!beatbox_rate::convert(impulse,44100,96000,80000,out)&&out==old);
    std::array<float,1> tiny{.5f};check(beatbox_rate::convert(tiny,96000,44100,1,out)&&out.size()==1&&std::isfinite(out[0]));
    // Actual maximum recordings just above the original capacity step.
    auto source=std::make_unique<BeatBoxDSP>(49001.f),dest=std::make_unique<BeatBoxDSP>(96000.f);
    for(unsigned voice=0;voice<3;++voice)record(*source,voice,120000,.25f*(voice+1));
    auto original=source->kit();check(original.hats.size()==39998&&original.kicks.size()==39998&&original.snareLeft.size()==119998);
    check(beatbox_rate::restoreAtRate(original,*dest));auto migrated=dest->kit();check(migrated.hats.size()==size_t(std::llround(39998.*96000/49001))&&migrated.snareLeft.size()==size_t(std::llround(119998.*96000/49001)));
    check(migrated.hats.size()>39998&&migrated.snareLeft.size()>119998);
    // Verify actual playback beyond the original buffer limit and that the
    // cursor eventually reaches silence (does not get stuck at the old end).
    std::array<float,512> z{},l{},r{};const float* in[]{z.data(),z.data()};float* output[]{l.data(),r.data()};
    unsigned rendered=0;for(size_t i=0;i<migrated.snareLeft.size()+1024;i+=z.size()){
        dest->processReplacing(in,output,int(z.size()));check(dest->finite());
        for(unsigned j=0;j<z.size();++j){auto n=i+j+1;auto sample=[&](auto v){return n<v.size()?v[n]:0.f;};constexpr float gain=1.0001f;float drums=gain*sample(migrated.hats);drums+=gain*sample(migrated.kicks);check(std::abs(l[j]-(drums+gain*sample(migrated.snareLeft)))<1e-6f&&std::abs(r[j]-(drums+gain*sample(migrated.snareRight)))<1e-6f);++rendered;}
    }
    auto cap=std::make_unique<BeatBoxCapture>();dest->attachCapture(*cap);check(cap->request()&&cap->service());beatbox_wire::Owned copy;check(beatbox_wire::copyCaptured(*cap,copy)&&bytes(copy.view())==bytes(migrated));check(cap->cancel());
    // Check recording retains the original native maximum after a migration.
    record(*dest,2,120000,.25f);check(dest->kit().snareLeft.size()==119998);
    std::printf("%u rate pairs, worst relative tone error %.8g, max selected alias %.8g, %u full-capacity stereo playback frames; original recording limit retained\n",pairs,worst,alias,rendered);
}
