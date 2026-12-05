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
int main(){
    juce::ScopedJuceInitialiser_GUI gui;
    Counts counts;unsigned harnessErrors=0;
    auto run=[&](auto fn){try{fn(counts);}catch(const std::exception& e){++harnessErrors;std::fprintf(stderr,"GUI_AUDIT_HARNESS_ERROR %s\n",e.what());}};
    run(resetTests);run(textTests);
    std::printf("GUI_AUDIT_RESULT reproduced=%u no_defect=%u controls=%u harness_errors=%u\n",counts.reproduced,counts.preserved,counts.controls,harnessErrors);
    return counts.reproduced||harnessErrors||counts.reproduced+counts.preserved!=12||counts.controls!=7?1:0;
}
