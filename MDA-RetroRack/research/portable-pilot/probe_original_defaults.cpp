// Independent initial-control vectors read from the pinned upstream VST2
// constructors, program-zero defaults, getParameter and constructor setter calls.
#include "src/Catalog.hpp"
#include <cstdio>
#include <cstdlib>
#include <source_location>
using namespace mda_rack;
struct Row {Fx fx; std::initializer_list<float> values;};
static const Row expected[]={
{Fx::Overdrive,{0,0,.5f}}, {Fx::RingMod,{.0625f,0,0}}, {Fx::Envelope,{0,.25f,.40f,.5f}}, {Fx::Transient,{.5f,.5f,.5f,.49f,.35f,.35f}}, {Fx::Image,{.6f,.75f,.5f,.75f,.5f,.5f}}, {Fx::Limiter,{.60f,.60f,.50f,.15f,.40f}}, {Fx::DeEss,{.5f,.6f,.5f}}, {Fx::RoundPan,{.5f,.8f}}, {Fx::Bandisto,{1,.4f,.5f,.5f,.5f,.5f,.5f,.5f,.5f,.4f}}, {Fx::Loudness,{.7f,.5f,.35f}},
{Fx::SubSynth,{0,.3f,.6f,1,.6f,.65f}}, {Fx::Stereo,{.78f,.43f,.50f,0,.50f}}, {Fx::Splitter,{.10f,.5f,.25f,.5f,.5f,.5f,.5f}}, {Fx::Delay,{.5f,.27f,.7f,.5f,.33f,.5f}}, {Fx::ThruZero,{.30f,.43f,.47f,.30f,1}}, {Fx::DubDelay,{.5f,.7f,.4f,0,.5f,.33f,.5f}}, {Fx::MultiBand,{1,.103f,.878f,.54f,0,.60f,.45f,.50f,.50f,.22f,.602f,.55f,.40f}}, {Fx::Ambience,{.7f,.7f,.9f,.5f}}, {Fx::RePsycho,{1,1,.5f,.6f,.45f,1,.4f}}, {Fx::Detune,{.2f,.9f,.5f,.5f}},
{Fx::Tracker,{0,1,1,.97f,.5f,.8f,.5f,.5f}}, {Fx::Vocoder,{.33f,.50f,.40f,.40f,.16f,.55f,.6667f,.33f}}, {Fx::Combo,{0,.5f,.5f,.5f,.4f,0,.5f}}, {Fx::Leslie,{.66f,.5f,.6f,.7f,.6f,.7f,.48f,.5f,.5f}}, {Fx::Shepard,{.2f,.7f,.5f}}, {Fx::Dither,{.5f,.88f,.5f,.5f,0}}, {Fx::VocInput,{.25f,.5f,.2f,.5f,.35f}}, {Fx::TalkBox,{.5f,0,0,1}}, {Fx::TestTone,{.47f,.71f,.5f,.57f,.5f,.3f,0,1}}, {Fx::Degrade,{.8f,.5f,.65f,.9f,.58f,.5f}},
{Fx::BeatBox,{.30f,.45f,.50f,.46f,.15f,.50f,.50f,.70f,.50f,0,0,0}}, {Fx::SpecMeter,{}}, {Fx::Looplex,{0,0,0,1,.50f,1,1}}, {Fx::Dynamics,{.60f,.40f,.10f,.18f,.55f,1,0,.10f,.50f,1}}, {Fx::RezFilter,{.33f,.70f,.50f,.85f,0,.50f,.70f,.40f,0,.75f}}
};
static void check(bool b,std::source_location at=std::source_location::current()){if(!b){std::fprintf(stderr,"check failed line %u\n",at.line());std::abort();}}
int main(){unsigned scenes=0,comparisons=0;for(auto rate:{44100.f,48000.f,88200.f,96000.f})for(const auto& row:expected){
    auto kernel=std::make_unique<RackKernel>(row.fx);const auto* description=describe(row.fx);check(description&&description->type==row.fx);check(kernel->count()==row.values.size());
    std::array<float,13> p{};std::copy(row.values.begin(),row.values.end(),p.begin());
    auto verify=[&]{for(unsigned i=0;i<13;++i){check(kernel->p[i]==p[i]);check(description->parameters[i].empty()==(i>=row.values.size()));++comparisons;}check(!kernel->setterHistory());};
    verify();check(kernel->prepare(rate));verify();kernel->reset();verify();++scenes;
}check(scenes==140&&comparisons==5460);std::printf("ORIGINAL_DEFAULTS %u rate/effect scenes %u lane comparisons; constructor prepare reset exact PASS\n",scenes,comparisons);}
