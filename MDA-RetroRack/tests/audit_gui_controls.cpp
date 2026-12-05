// Native JUCE component audit. Uses actual production Processor and Editor.
// Dispatches real component handlers with synthetic events; not a DAW or OS hit test.
#include "../src/plugin/Processor.hpp"
#include <cstdio>
#include <stdexcept>
#include <memory>
#include <bit>
using namespace mda_rack;
using namespace mda_rack::plugin;
static void check(bool b,const char* s){if(!b)throw std::runtime_error(s);}
struct Counts {
    unsigned reproduced{},preserved{},controls{};
    void record(const char* id,const char* scene,float before,float actual,float expected){
        const bool ok=actual==expected;
        if(ok)++preserved;else ++reproduced;
        std::printf("GUI_AUDIT id=%s scene=%s before=%.9g actual=%.9g expected=%.9g result=%s\n",
            id,scene,before,actual,expected,ok?"NO_DEFECT_IN_SCENE":"REPRODUCED");
    }
};
static juce::Component* findID(juce::Component& c,const juce::String& id){
    if(c.getComponentID()==id)return &c;
    for(int i=0;i<c.getNumChildComponents();++i)
        if(auto* found=findID(*c.getChildComponent(i),id))return found;
    return nullptr;
}
template<class T> static T* findChild(juce::Component& c){
    if(auto* t=dynamic_cast<T*>(&c))return t;
    for(int i=0;i<c.getNumChildComponents();++i)
        if(auto* found=findChild<T>(*c.getChildComponent(i)))return found;
    return nullptr;
}
struct Fixture {
    std::unique_ptr<Processor> p=std::make_unique<Processor>();
    std::unique_ptr<juce::AudioProcessorEditor> editor;
    Fixture(Fx type,unsigned lane,float value){
        check(p->add(type,p->parameterEpoch()),"add effect");
        check(p->editParameter(lane,p->parameterEpoch(),value),"initial exact edit");
        editor.reset(p->createEditorIfNeeded());
        check(bool(editor),"create actual editor");
        editor->setVisible(true);
        check(read(lane)==value,"initial bank");
    }
    float read(unsigned lane){
        std::array<float,parameterCount> values{};
        check(p->copyParameterValues(values),"coherent bank snapshot");return values.at(lane);
    }
    juce::Slider& slider(unsigned lane){
        auto* c=findID(*editor,"mda-param-"+juce::String(lane));
        auto* s=dynamic_cast<juce::Slider*>(c);
        check(s!=nullptr,"actual slider by component ID");return *s;
    }
    juce::MemoryBlock state(){
        juce::MemoryBlock b;check(p->saveProjectState(b),"save real processor state");return b;
    }
};
struct GestureCounter final : juce::AudioProcessorParameter::Listener {
    unsigned begins{},ends{},changes{};
    void parameterValueChanged(int,float)override{++changes;}
    void parameterGestureChanged(int,bool start)override{if(start)++begins;else ++ends;}
};
static void reset(juce::Slider& s){
    auto now=juce::Time::getCurrentTime();
    const juce::Point<float> pt{float(s.getWidth())*.5f,10.f};
    juce::MouseEvent e(juce::Desktop::getInstance().getMainMouseSource(),pt,
        juce::ModifierKeys(juce::ModifierKeys::ctrlModifier|juce::ModifierKeys::leftButtonModifier),
        0.f,0.f,0.f,0.f,0.f,&s,&s,now,pt,now,1,false);
    s.mouseDown(e);
}
static void editText(juce::Slider& s,const char* input){
    auto* label=findChild<juce::Label>(s);check(label!=nullptr,"actual slider text label");
    // This invokes JUCE's actual text-change callback, equivalent to
    // committing the label text. OS focus/key delivery is not asserted.
    label->setText(juce::String::fromUTF8(input),juce::sendNotificationSync);
}
static void resetTests(Counts& c){
    const auto lane=parameterIndex(0,6);
    for(float prior:{.5f,.6668f}){
        Fixture f(Fx::Vocoder,lane,prior);
        check(f.p->view().rows[0].defaults[6]==.6667f,"Vocoder original default");
        auto before=f.state();auto& s=f.slider(lane);
        GestureCounter g;f.p->parameter(lane).addListener(&g);
        reset(s);const auto actual=f.read(lane);
        f.p->parameter(lane).removeListener(&g);
        auto after=f.state();
        const auto* bytes=static_cast<const std::uint8_t*>(after.getData());
        check(after.getSize()==86,"Vocoder saved wire size");
        std::uint32_t word=0;for(unsigned i=0;i<4;++i)word|=std::uint32_t(bytes[26+4*6+i])<<(8*i);
        check(word==std::bit_cast<std::uint32_t>(actual),"saved exact lane matches bank");
        check((before==after)==(prior==actual),"saved state and edit agree");
        std::printf("GUI_RESET_GESTURE prior=%.9g starts=%u ends=%u changes=%u\n",prior,g.begins,g.ends,g.changes);
        c.record("A-MDA-01",prior==.5f?"different-grid":"same-grid",prior,actual,.6667f);
    }
    const auto gain=parameterIndex(0,2);
    Fixture f(Fx::Overdrive,gain,.75f);reset(f.slider(gain));
    check(f.read(gain)==.5f,"exact grid reset positive");++c.controls;
}
static void textTests(Counts& c){
    for(auto lane:{unsigned(parameterIndex(0,2)),masterIndex}){
        for(const char* invalid:{"junk","12abc",".","12..3","45%%"}){
            Fixture f(Fx::Overdrive,lane,.75f);
            auto before=f.state();editText(f.slider(lane),invalid);
            const auto actual=f.read(lane);
            check((before==f.state())==(actual==.75f),"text state and bank agree");
            c.record("A-MDA-02",invalid,.75f,actual,.75f);
        }
        Fixture f(Fx::Overdrive,lane,.75f);
        editText(f.slider(lane),"0%");check(f.read(lane)==0.f,"valid zero percent");++c.controls;
    }
    // Trim already has a distinct strict parser; preserve its behavior.
    for(const char* invalid:{"junk","12abc",".","12..3"}){
        Fixture f(Fx::Overdrive,trimIndex,.75f);
        auto before=f.state();editText(f.slider(trimIndex),invalid);
        check(f.read(trimIndex)==.75f&&f.state()==before,"trim malformed text negative control");++c.controls;
    }
}
// Real processor state and audio, with a controlled interleaving at the
// source-derived GUI file-read boundary. No native file-dialog claim.
static void recallOrderTests(Counts& c){
    const auto lane=parameterIndex(0,2);
    Fixture f(Fx::Overdrive,lane,.5f);
    const auto baseline=f.state();
    check(f.p->editParameter(lane,f.p->parameterEpoch(),.6f),"preset A setup");
    const auto presetA=f.state();
    check(f.p->editParameter(lane,f.p->parameterEpoch(),.75f),"project B setup");
    const auto projectB=f.state();
    auto restore=[&](const juce::MemoryBlock& b){return f.p->restoreProjectState(b.getData(),int(b.getSize()));};
    auto pcm=[&](float expected){
        f.p->prepareToPlay(48000.,128);check(f.p->readyForAudio(),"recall audio prepared");
        juce::AudioBuffer<float> buffer(2,128);juce::MidiBuffer midi;
        for(int i=0;i<128;++i){buffer.setSample(0,i,.125f);buffer.setSample(1,i,-.25f);}
        f.p->processBlock(buffer,midi);
        const float gain=float(std::pow(10.,2.*expected-1.));
        for(int i=0;i<128;++i)check(std::abs(buffer.getSample(0,i)-.125f*gain)<2e-6f
            &&std::abs(buffer.getSample(1,i)+.25f*gain)<2e-6f,"recall independent wet stereo oracle");
        f.p->releaseResources();
    };
    // Sequential positive: A is genuinely selected after baseline.
    check(restore(baseline),"baseline restore");
    check(f.p->loadPreset(presetA)&&f.state()==presetA&&f.read(lane)==.6f,"sequential preset");
    pcm(.6f);++c.controls;
    for(bool validNewer:{true,false}){
        check(restore(baseline),"interleaved baseline");
        const auto expectedEpoch=f.p->view().epoch;
        check(f.p->view().epoch==expectedEpoch,"GUI entry epoch guard");
        // This is the deterministic read-boundary rendezvous: the earlier
        // GUI selection passed its guard, then host recall occurs before
        // the earlier bytes are returned to loadPreset.
        if(validNewer)check(restore(projectB),"newer host recall B");
        else check(!f.p->restoreProjectState(nullptr,0),"newer failed recall");
        const auto intended=validNewer?projectB:baseline;
        const float intendedValue=validNewer?.75f:.5f;
        check(f.state()==intended,"host recall before file returns");
        const auto accepted=f.p->loadPreset(presetA);
        const auto actual=f.read(lane);
        check((accepted&&actual==.6f&&f.state()==presetA)
            ||(!accepted&&actual==intendedValue&&f.state()==intended),"recognised ordering outcome");
        pcm(actual);
        c.record("A-MDA-04",validNewer?"newer-success":"newer-failure",intendedValue,actual,intendedValue);
    }
    // Existing correctly reserved host route: an earlier ticket must lose.
    check(restore(baseline),"ticket baseline");
    const auto ticket=f.p->beginProjectRecall();
    check(restore(projectB),"ticket newer host recall");
    check(!f.p->restoreProjectState(presetA.getData(),int(presetA.getSize()),ticket)
          &&f.state()==projectB,"earlier reserved ticket rejected");
    pcm(.75f);++c.controls;
}
static void labelTests(Counts& c){
    struct Scene {Fx type;unsigned lane;const char* title;const char* scene;};
    const Scene scenes[]{
        {Fx::Delay,4,"FX Mix","delay-mix"},
        {Fx::ThruZero,3,"Feedback","thruzero-feedback"},
        {Fx::ThruZero,4,"DepthMod","thruzero-depthmod"},
        {Fx::MultiBand,12,"Process","multiband-ms"},
    };
    auto visibleLabel=[](juce::Slider& s){
        auto* row=s.getParentComponent();check(row!=nullptr,"row parent");
        for(int i=0;i<row->getNumChildComponents();++i)
            if(auto* l=dynamic_cast<juce::Label*>(row->getChildComponent(i));
                l&&l->getBounds().getCentreX()==s.getBounds().getCentreX()&&l->getBottom()==s.getY())
                return l->getText();
        throw std::runtime_error("associated visible label not found");
    };
    for(const auto& scene:scenes){
        const auto lane=parameterIndex(0,scene.lane);
        Fixture f(scene.type,lane,.4f);
        auto& s=f.slider(lane);
        const auto label=visibleLabel(s);
        check(label==s.getTitle(),"visible label and slider accessibility name agree");
        const auto matched=label==juce::String(scene.title);
        std::printf("GUI_LABEL scene=%s actual=%s expected=%s\n",scene.scene,label.toRawUTF8(),scene.title);
        c.record("A-MDA-08",scene.scene,.4f,matched?1.f:0.f,1.f);
    }
    Fixture f(Fx::Delay,parameterIndex(0,2),.4f);
    check(visibleLabel(f.slider(parameterIndex(0,2)))=="Feedback","known correct visible label");++c.controls;
}

int main(){
    juce::ScopedJuceInitialiser_GUI gui;
    Counts counts;unsigned harnessErrors=0;
    auto run=[&](auto fn){try{fn(counts);}catch(const std::exception& e){++harnessErrors;std::fprintf(stderr,"GUI_AUDIT_HARNESS_ERROR %s\n",e.what());}};
    run(resetTests);run(textTests);run(recallOrderTests);run(labelTests);
    std::printf("GUI_AUDIT_RESULT reproduced=%u no_defect=%u controls=%u harness_errors=%u\n",counts.reproduced,counts.preserved,counts.controls,harnessErrors);
    return counts.reproduced||harnessErrors||counts.reproduced+counts.preserved!=18||counts.controls!=10?1:0;
}
