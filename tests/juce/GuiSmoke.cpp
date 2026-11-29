#include "Plugin.hpp"
#include "GuiPresentation.hpp"
#include <cstdio>
#include <cstdlib>
using namespace retrorack;
using namespace retrorack::plugin;
using namespace retrorack::plugin::presentation;
static void check(bool b,const char* why){if(!b){std::fprintf(stderr,"%s\n",why);std::exit(1);}}
class FixtureModule final:public RackModule{
public:
    explicit FixtureModule(std::uint64_t id):RackModule(id){}
    void render(QuantumStream::Block&)noexcept override{}
};
class FixtureBackend final:public Backend{
    std::vector<EffectDescription> list_;
public:
    FixtureBackend(){
        EffectDescription e;e.type[0]=1;e.imageHash[0]=2;e.name="Fixture Effect";e.category="Test";
        e.parameters.push_back({{0,ParameterKind::continuous,0,100,50,1,0},"Wet/Dry Mix","%",{}});
        e.parameters.push_back({{1,ParameterKind::continuous,0,2000,50,1,0},"Pre Delay","msec",{}});
        e.parameters.push_back({{2,ParameterKind::continuous,0,1,.5f,.01f,0},"Tail Room Size","",{}});
        e.parameters.push_back({{3,ParameterKind::continuous,.2f,10,4,.1f,0},"Ratio",": 1",{}});
        e.parameters.push_back({{4,ParameterKind::continuous,0,100,99.9f,1,0},"Feedback","%",{}});
        e.parameters.push_back({{5,ParameterKind::choice,0,1,1,1,2},"Early Reflections Mode","",{"Hall","Long selection name"}});
        e.parameters.push_back({{6,ParameterKind::continuous,-50,20,-12,.1f,0},"Threshold","dB",{}});
        e.parameters.push_back({{7,ParameterKind::continuous,0,1,.5f,.01f,0},"Release","sec",{}});
        e.parameters.push_back({{8,ParameterKind::continuous,40,16000,16000,1,0},"Frequency","Hz",{}});
        e.parameters.push_back({{9,ParameterKind::continuous,-36,24,12.09f,.01f,0},"Pitch Shift","semi",{}});
        e.parameters.push_back({{10,ParameterKind::continuous,.01f,2,.75f,.01f,0},"Bandwidth","oct",{}});
        e.parameters.push_back({{11,ParameterKind::continuous,-10,10,-4,.1f,0},"Envelope follower","X",{}});
        list_.push_back(std::move(e));
    }
    const std::vector<EffectDescription>& effects()const noexcept override{return list_;}
    bool supportsRate(int r)const noexcept override{return r==48000;}
    std::shared_ptr<RackModule> create(const ModuleState& m,int)override{return std::make_shared<FixtureModule>(m.id);}
};
static juce::Component* find(juce::Component& parent,const juce::String& id){
    if(parent.getComponentID()==id)return &parent;for(auto* child:parent.getChildren())if(auto* c=find(*child,id))return c;return nullptr;
}
static juce::Component& required(juce::Component& parent,const juce::String& id){auto* c=find(parent,id);check(c!=nullptr,"component not found");return *c;}
static juce::Slider& slider(juce::Component& parent,const juce::String& id){auto* s=dynamic_cast<juce::Slider*>(&required(parent,id));check(s!=nullptr,"slider type");return *s;}
int main(){
    juce::ScopedJuceInitialiser_GUI gui;
    Processor p(std::make_unique<FixtureBackend>());
    for(int i=0;i<8;++i)check(p.edit([](HostRuntime& h){return h.append(0);})==HostRuntime::Result::accepted,"append fixture");
    p.width.store(1000);p.height.store(710);
    juce::MemoryBlock initial;check(p.chainSave(initial),"chain save before GUI");
    {
        std::unique_ptr<juce::AudioProcessorEditor> editor(p.createEditor());editor->setVisible(true);check(editor->getWidth()==1000&&editor->getHeight()==scaledHeight(1000),"old free-form state migration");
        auto& canvas=required(*editor,"rr-canvas");auto& row=required(*editor,"rr-module-1");auto& knob=slider(row,"rr-control-0");auto& next=slider(row,"rr-control-6");
        const auto before=knob.getBounds(),second=next.getBounds();check(second.getY()>before.getY()&&before.getX()==second.getX(),"fixed grid");
        check(required(row,"rr-label-5").getHeight()>=30,"two-line label bounds");
        auto& master=slider(*editor,"rr-master");check(master.getTextFromValue(100)=="100 %","master display");
        check(knob.getTextFromValue(50)=="50 %","percent");check(slider(row,"rr-control-1").getTextFromValue(50)=="50 ms","milliseconds");
        check(slider(row,"rr-control-2").getTextFromValue(.5)=="0.50","dimensionless");check(slider(row,"rr-control-3").getTextFromValue(4)=="4:1","ratio");
        check(slider(row,"rr-control-4").getTextFromValue(99.9)=="99.9 %","fractional feedback");check(slider(row,"rr-control-6").getTextFromValue(-12)=="-12 dB","signed");
        check(slider(row,"rr-control-7").getTextFromValue(.5)=="0.5 s","seconds");check(slider(row,"rr-control-8").getTextFromValue(16000)=="16000 Hz","frequency");
        check(slider(row,"rr-control-9").getTextFromValue(12.09)=="12.09 semi","pitch");check(slider(row,"rr-control-10").getTextFromValue(.75)=="0.75 oct","bandwidth");check(slider(row,"rr-control-11").getTextFromValue(-4)=="-4 X","multiplier");
        check(required(row,"rr-grip").getWidth()>0,"grip");
        for(int w:{740,920,1100,1400,1000}){
            editor->setSize(w,scaledHeight(w));
            check(canvas.getWidth()==baseWidth&&canvas.getHeight()==baseHeight&&knob.getBounds()==before&&next.getBounds()==second,"logical geometry changed");
            const auto mapped=editor->getLocalArea(&knob,knob.getLocalBounds());
            check(std::abs(mapped.getWidth()-static_cast<double>(before.getWidth())*w/baseWidth)<=2.0,"physical size not scaled");
            const auto point=editor->getLocalPoint(&knob,juce::Point<int>(knob.getWidth()/2,knob.getHeight()/3));
            auto* hit=editor->getComponentAt(point);check(hit&&(hit==&knob||knob.isParentOf(hit)),"transformed hit test");
        }
        auto& viewport=dynamic_cast<juce::Viewport&>(required(*editor,"rr-viewport"));check(viewport.getViewedComponent()->getHeight()>viewport.getHeight(),"scrollable rack");
        viewport.setViewPosition(0,viewport.getViewedComponent()->getHeight()-viewport.getHeight());check(viewport.getViewPositionY()>0,"scrolling");
        editor->setSize(1200,scaledHeight(1200));
        check(p.width.load()==1200&&p.height.load()==scaledHeight(1200),"persist zoom");
        juce::MemoryBlock after;check(p.chainSave(after)&&initial==after,"GUI altered rack state");
    }
    juce::MemoryBlock state;p.getStateInformation(state);Processor fresh(std::make_unique<FixtureBackend>());fresh.setStateInformation(state.getData(),static_cast<int>(state.getSize()));
    {std::unique_ptr<juce::AudioProcessorEditor> editor(fresh.createEditor());editor->setVisible(true);check(editor->getWidth()==1200&&editor->getHeight()==scaledHeight(1200),"project zoom recall");}
    check(formatValue(-.0001,"%")=="0 %"&&formatValue(1.25,"msec")=="1.25 ms","format boundaries");
    std::puts("NATIVE_GUI_SMOKE_PASS: fixed canvas, all unit families, transformed hit testing, scrolling, project zoom recall, unchanged chain state");
}
