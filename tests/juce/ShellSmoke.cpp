#include "Plugin.hpp"
#include "GuiPresentation.hpp"
#include <cstdio>
#include <cstdlib>
using namespace retrorack;
using retrorack::plugin::Processor;
namespace retrorack::plugin {std::unique_ptr<Backend> createSyntheticTestBackend();}
static void check(bool b,const char* why){if(!b){std::fprintf(stderr,"%s\n",why);std::exit(1);}}
static void fill(juce::AudioBuffer<float>& b){for(int i=0;i<b.getNumSamples();++i){b.setSample(0,i,1);b.setSample(1,i,-2);}}
static void exact(const juce::AudioBuffer<float>& b,int first,int last,float l,float r){for(int i=first;i<last;++i)check(b.getSample(0,i)==l&&b.getSample(1,i)==r,"stereo PCM mismatch");}
int main(){
    juce::ScopedJuceInitialiser_GUI gui;
    Processor p(retrorack::plugin::createSyntheticTestBackend());using R=Processor::Result;check(p.getLatencySamples()==64,"latency");check(p.getParameters().size()==146,"stable master/bypass and module parameter inventory");
    check(p.edit([](HostRuntime& h){return h.append(0);})==R::accepted,"append while stopped");
    check(p.edit([](HostRuntime& h){return h.parameter(1,0,3);})==R::accepted,"stopped parameter");
    p.masterParameter().setValueNotifyingHost(.5f);
    p.width.store(1000);p.height.store(710);
    juce::MemoryBlock project;p.getStateInformation(project);check(project.getSize()>20,"project save");
    Processor fresh(retrorack::plugin::createSyntheticTestBackend());fresh.setStateInformation(project.getData(),static_cast<int>(project.getSize()));check(fresh.masterParameter().getValue()==.5f&&fresh.width.load()==1000&&fresh.height.load()==710,"project recall");
    fresh.prepareToPlay(48000,192);juce::AudioBuffer<float> b(2,192);juce::MidiBuffer midi;fill(b);fresh.processBlock(b,midi);exact(b,0,64,0,0);exact(b,64,192,2,-4);
    fresh.masterParameter().setValueNotifyingHost(0);fill(b);fresh.processBlock(b,midi);exact(b,128,192,1,-2);
    fresh.masterParameter().setValueNotifyingHost(1);fill(b);fresh.processBlock(b,midi);exact(b,128,192,3,-6);
    fresh.getBypassParameter()->setValueNotifyingHost(1);fill(b);fresh.processBlock(b,midi);exact(b,0,64,3,-6);for(int i=0;i<64;++i){const float gain=1.f+2.f*static_cast<float>(63-i)/64.f;exact(b,64+i,65+i,gain,-2*gain);}exact(b,128,192,1,-2);
    juce::MemoryBlock bypassState;fresh.getStateInformation(bypassState);Processor bypassRecall(retrorack::plugin::createSyntheticTestBackend());bypassRecall.setStateInformation(bypassState.getData(),static_cast<int>(bypassState.getSize()));check(bypassRecall.getBypassParameter()->getValue()==1,"bypass state");
    fresh.getBypassParameter()->setValueNotifyingHost(0);
    auto bad=project;static_cast<unsigned char*>(bad.getData())[bad.getSize()-1]^=1;fresh.setStateInformation(bad.getData(),static_cast<int>(bad.getSize()));check(fresh.masterParameter().getValue()==1,"corrupt state rollback");
    for(double rate:{44100.,48000.,96000.}){fresh.releaseResources();fresh.prepareToPlay(rate,192);fill(b);fresh.processBlock(b,midi);exact(b,0,64,0,0);exact(b,64,192,3,-6);}
    fresh.releaseResources();fresh.prepareToPlay(88200,192);fill(b);fresh.processBlock(b,midi);exact(b,0,64,0,0);exact(b,64,192,1,-2);
    {std::unique_ptr<juce::AudioProcessorEditor> editor(fresh.createEditor());check(editor&&editor->getWidth()==1000&&editor->getHeight()==retrorack::plugin::presentation::scaledHeight(1000),"editor restored dimensions");editor->setSize(1200,retrorack::plugin::presentation::scaledHeight(1200));check(editor->getWidth()==1200&&fresh.width.load()==1200,"editor resize");}
    {std::unique_ptr<juce::AudioProcessorEditor> editor(fresh.createEditor());check(editor&&editor->getWidth()==1200&&editor->getHeight()==retrorack::plugin::presentation::scaledHeight(1200),"editor reopen");}
    fresh.releaseResources();
    std::puts("SYNTHETIC_SHELL_SMOKE_PASS: master/bypass/state, original-value request, lifecycle, exact PCM, editor create/resize/reopen; NOT original DSP or VST3 host validation");
}
