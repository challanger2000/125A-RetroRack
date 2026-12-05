#include "../src/VocInputSeed.hpp"
#include "../research/portable-pilot/Batch8DSP.hpp"
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <source_location>
using namespace mda_rack::voc_seed;
using batch8_dsp::VocInput;
static void check(bool b,std::source_location loc=std::source_location::current()) {
    if(!b){std::fprintf(stderr,"%u: failed\n",loc.line());std::abort();}
}
static void apply(VocInput& dsp,Controls& p,const Controls& desired,float& seed) {
    for(unsigned i=0;i<p.size();++i)if(p[i]!=desired[i]){
        dsp.setParameter(i,desired[i]);p[i]=desired[i];
        if(dsp.track==0)seed=p[1];
    }
}
int main(){
    unsigned scenes=0,frames=0;
    for(float source:{44100.f,48000.f,96000.f})for(float target:{44100.f,48000.f,96000.f})
    for(float pitch:{.0f,.25f,.5f,.75f,1.f})for(float mode:{.25f,.5f,1.f}){
        VocInput live(source);Controls p=defaults;float history=-1.f;
        auto fixedControls=defaults;fixedControls[1]=pitch;fixedControls[2]=.4f;
        apply(live,p,fixedControls,history);
        auto desired=defaults;desired[0]=mode;desired[1]=.5f;
        Mirror mirror;mirror.publish(p,history);
        float seed=-2.f;check(mirror.saved(desired,seed));
        // Independent expected sequence: replay original setters on a fresh
        // target-rate instance, then compare complete cold-start audio.
        VocInput reference(target);Controls q=defaults;float expected=-1.f;
        apply(reference,q,fixedControls,expected);apply(reference,q,desired,expected);
        check(seed==expected);
        VocInput restored(target);Controls current=defaults;float ignored=-1.f;
        apply(restored,current,desired,ignored);check(restorePitch(restored,desired,seed));
        check(restored.pstep==reference.pstep);
        std::array<float,128> l{},r{},a{},b{},x{},y{};
        const float* in[]{l.data(),r.data()};float* ref[]{a.data(),b.data()},*out[]{x.data(),y.data()};
        for(int block=0;block<4;++block){
            reference.processReplacing(in,ref,128);restored.processReplacing(in,out,128);
            check(a==x&&b==y);frames+=128;
        }
        ++scenes;
    }
    Mirror pristine;float seed=99.f;
    check(pristine.saved(defaults,seed)&&seed==-1.f);
    auto tracking=defaults;tracking[0]=1.f;
    check(pristine.saved(tracking,seed)&&seed==-1.f);
    pristine.publish(tracking,-1.f);check(pristine.saved(defaults,seed)&&seed==.5f);
    VocInput cold(48000.f);check(restorePitch(cold,defaults,.5f)&&cold.pstep>0);
    check(restorePitch(cold,defaults,-1.f)&&cold.pstep==0);
    const auto previous=cold.pstep;
    for(float bad:{-.5f,1.01f,std::numeric_limits<float>::quiet_NaN(),.25f})
        check(!restorePitch(cold,defaults,bad)&&cold.pstep==previous);
    auto invalid=defaults;invalid[2]=std::numeric_limits<float>::infinity();
    check(!pristine.saved(invalid,seed)&&seed==.5f);
    std::printf("%u configuration histories, %u bit-exact stereo cold-start frames, all rate pairs and invalid seed rollback PASS\n",scenes,frames);
}
