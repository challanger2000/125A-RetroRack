#include "Plugin.hpp"
#include "GuiPresentation.hpp"
#include "../TransitionFixture.hpp"
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <atomic>
using namespace retrorack;
using namespace retrorack::plugin;
using namespace retrorack::plugin::presentation;
static void check(bool b,const char* why){if(!b){std::fprintf(stderr,"%s\n",why);std::exit(1);}}
class FixtureModule final:public RackModule{
    float gain_;
    std::atomic<unsigned>& syncCount_;
public:
    explicit FixtureModule(const ModuleState& m,std::atomic<unsigned>& count):RackModule(m.id),gain_(m.parameters[0].value/100.f),syncCount_(count){}
    bool trigger(std::uint32_t key)noexcept override{if(key!=12)return false;++syncCount_;return true;}
    bool setParameter(std::uint32_t key,float value)noexcept override{if(key==0)gain_=value/100.f;return true;}
    void render(QuantumStream::Block& b)noexcept override{for(auto& x:b)x*=gain_;}
};
class FixtureBackend final:public Backend{
    std::vector<EffectDescription> list_;
public:
    bool unavailable=false;
    std::uint64_t unavailableId=0;
    std::atomic<unsigned> syncCount{0};
    explicit FixtureBackend(bool withPresets=false){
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
        if(withPresets){
            e.parameters.push_back({{12,ParameterKind::trigger,0,1,0,0,0},"Sync (LFO Phase)","",{}});
            auto values=e.defaults().parameters;
            e.presets.push_back({"Half",values});values[0].value=75.f;e.presets.push_back({"Three Quarters",values});values[0].value=25.f;e.presets.push_back({"Quarter",values});
        }
        list_.push_back(std::move(e));
    }
    const std::vector<EffectDescription>& effects()const noexcept override{return list_;}
    bool supportsRate(int r)const noexcept override{return r==48000;}
    std::shared_ptr<RackModule> create(const ModuleState& m,int)override{if(unavailable||(unavailableId&&m.id==unavailableId))throw std::runtime_error("missing fixture resource");return std::make_shared<FixtureModule>(m,syncCount);}
};
static juce::Component* find(juce::Component& parent,const juce::String& id){
    if(parent.getComponentID()==id)return &parent;for(auto* child:parent.getChildren())if(auto* c=find(*child,id))return c;return nullptr;
}
static juce::Component& required(juce::Component& parent,const juce::String& id){auto* c=find(parent,id);check(c!=nullptr,"component not found");return *c;}
static juce::Slider& slider(juce::Component& parent,const juce::String& id){auto* s=dynamic_cast<juce::Slider*>(&required(parent,id));check(s!=nullptr,"slider type");return *s;}
// Inspect JUCE's actual text-box child, not only the outer slider.
static void verifyFieldGrid(juce::Component& editor,juce::Component& row,const EffectDescription& effect){
    const int cell=(row.getWidth()-20)/6;
    for(std::size_t i=0;i<effect.parameters.size();++i){
        const auto& p=effect.parameters[i];const auto key=juce::String(static_cast<juce::int64>(p.domain.key));
        auto& control=required(row,"rr-control-"+key);auto& label=required(row,"rr-label-"+key);
        auto* field=&control;
        if(auto* s=dynamic_cast<juce::Slider*>(&control)){
            juce::Label* value=nullptr;
            for(auto* child:s->getChildren())if(auto* l=dynamic_cast<juce::Label*>(child)){check(value==nullptr,"ambiguous slider text box");value=l;}
            check(value!=nullptr,"real slider text box missing");
            check(value->findColour(juce::Label::backgroundColourId)==juce::Colour(0xff111315),"opaque numeric field background");
            field=value;
        }
        const int col=static_cast<int>(i%6),line=static_cast<int>(i/6);
        const int cx=10+col*cell+3+(cell-6-132)/2;
        const int cy=44+line*116+116-2-3-22;
        const auto actual=row.getLocalArea(field,field->getLocalBounds());
        check(actual==juce::Rectangle<int>(cx,cy,132,22),"all control types share exact bottom field geometry");
        check(label.getBounds()==juce::Rectangle<int>(13+col*cell,47+line*116,cell-6,34),"consistent label grid");
        check(row.getLocalBounds().contains(actual)&&row.getLocalBounds().contains(label.getBounds()),"control fits module");
        const auto physical=editor.getLocalArea(field,field->getLocalBounds());
        check(std::abs(physical.getHeight()-22.*editor.getWidth()/920.)<=2.,"field zoom follows canvas");
        const auto img=field->createComponentSnapshot(field->getLocalBounds(),true);
        check(img.getPixelAt(3,3)==juce::Colour(0xff111315),"actual painted field opaque and dark");
        if(auto* box=dynamic_cast<juce::ComboBox*>(&control)){
            check(box->getNumItems()==static_cast<int>(p.domain.choices),"choice count unchanged");
            // A long original choice may require ellipsis; the full selected
            // name remains accessible via the existing tooltip.
            check(box->getTooltip()==box->getText(),"choice tooltip preserves full selection");
        }
    }
}
static int originalLayoutSweep(const char* directory){
    // Private local mode: use the real resourceDirectory and hash-pinned
    // original backend. No proprietary files are present in public CI.
    juce::File dest(juce::String::fromUTF8(directory));check(dest.createDirectory().wasOk(),"create screenshot directory");
    Processor p;check(p.effects().size()==23,"original catalog missing or incomplete");
    for(std::size_t i=0;i<p.effects().size();++i){
        check(p.edit([&](HostRuntime& h){return h.append(i);})==Processor::Result::accepted,"append original effect");
        RackState model;juce::String status;check(p.snapshot(model,status)&&model.modules.size()==1,"original module snapshot");
        const auto id=model.modules.front().id;
        {
            std::unique_ptr<juce::AudioProcessorEditor> editor(p.createEditor());editor->setVisible(true);
            auto& row=required(*editor,"rr-module-"+juce::String(std::to_string(id)));
            for(int w:{740,920,1400}){
                editor->setSize(w,scaledHeight(w));
                verifyFieldGrid(*editor,row,p.effects()[i]);
                auto image=row.createComponentSnapshot(row.getLocalBounds(),true,static_cast<float>(w)/920.f);
                auto file=dest.getChildFile(juce::String(static_cast<int>(i)).paddedLeft('0',2)+"-"+juce::String(w)+".png");
                juce::FileOutputStream out(file);check(out.openedOk(),"open original module screenshot");
                juce::PNGImageFormat png;check(png.writeImageToStream(image,out),"write original module screenshot");
            }
        }
        std::printf("ORIGINAL_LAYOUT_PASS %zu %s (%zu controls, 3 sizes)\n",i,p.effects()[i].name.c_str(),p.effects()[i].parameters.size());
        check(p.edit([&](HostRuntime& h){return h.remove(id);})==Processor::Result::accepted,"remove original effect");
    }
    std::puts("ORIGINAL_LAYOUT_SWEEP_PASS: 23 actual effect descriptions, 69 rendered module snapshots");return 0;
}
int main(int argc,char** argv){
    juce::ScopedJuceInitialiser_GUI gui;
    if(argc==3&&std::string_view(argv[1])=="--original-layout")return originalLayoutSweep(argv[2]);
    {
        auto fixture=std::make_unique<FixtureBackend>(true);auto* counts=fixture.get();
        Processor edited(std::move(fixture));
        check(edited.edit([](HostRuntime& h){return h.append(0);})==Processor::Result::accepted,"preset GUI append");
        edited.prepareToPlay(48000,64);
        std::unique_ptr<juce::AudioProcessorEditor> editor(edited.createEditor());editor->setVisible(true);
        auto& row=required(*editor,"rr-module-1");
        auto& combo=dynamic_cast<juce::ComboBox&>(required(row,"rr-preset"));
        auto& prev=dynamic_cast<juce::TextButton&>(required(row,"rr-preset-prev"));
        auto& next=dynamic_cast<juce::TextButton&>(required(row,"rr-preset-next"));
        auto& pulse=dynamic_cast<juce::TextButton&>(required(row,"rr-control-12"));
        const auto pump=[](){juce::Thread::sleep(70);juce::Timer::callPendingTimersSynchronously();};
        check(combo.getText()=="Half"&&prev.isEnabled()&&next.isEnabled(),"default preset and arrows");
        for(int w:{740,920,1400}){editor->setSize(w,scaledHeight(w));verifyFieldGrid(*editor,row,edited.effects()[0]);}
        std::puts("NATIVE_UNIFORM_FIELDS_PASS: numeric, choice and trigger geometry and rendered fill at three zooms");
        check(prev.getRight()<=combo.getX()&&combo.getRight()<=next.getX(),"preset controls non-overlap");
        combo.setSelectedId(2,juce::sendNotificationSync);pump();
        check(combo.getText()=="Three Quarters"&&slider(row,"rr-control-0").getValue()==75,"dropdown selects real values");
        slider(row,"rr-control-0").setValue(60,juce::sendNotificationSync);pump();
        check(combo.getText()=="Three Quarters *","edited origin remains visible");
        juce::MemoryBlock saved;edited.getStateInformation(saved);
        ProjectState decoded;check(ProjectCodec::decode({static_cast<const std::uint8_t*>(saved.getData()),saved.getSize()},decoded)&&decoded.rack.modules[0].presetOrigin==2&&decoded.rack.modules[0].parameters[0].value==60,"project origin and edited value");
        juce::MemoryBlock chain;check(edited.chainSave(chain),"save edited chain");
        Processor recalled(std::make_unique<FixtureBackend>(true));
        check(recalled.restoreProjectState(saved.getData(),static_cast<int>(saved.getSize())),"restore edited preset");
        std::unique_ptr<juce::AudioProcessorEditor> restored(recalled.createEditor());restored->setVisible(true);
        auto& restoredRow=required(*restored,"rr-module-1");
        check(dynamic_cast<juce::ComboBox&>(required(restoredRow,"rr-preset")).getText()=="Three Quarters *"&&slider(restoredRow,"rr-control-0").getValue()==60,"restored GUI origin");
        Processor chainRecall(std::make_unique<FixtureBackend>(true));
        check(chainRecall.chainLoad(chain.getData(),chain.getSize()),"recall edited chain");
        RackState model;juce::String status;
        check(chainRecall.snapshot(model,status)&&model.modules[0].presetOrigin==2&&model.modules[0].parameters[0].value==60,"chain origin");
        next.onClick();next.onClick();pump();
        check(combo.getText()=="Half"&&slider(row,"rr-control-0").getValue()==50,"two rapid next clicks wrap");
        prev.onClick();pump();check(combo.getText()=="Quarter"&&slider(row,"rr-control-0").getValue()==25,"previous wraps");
        // Host automation changes the value, not the recorded origin.
        check(edited.snapshot(model,status)&&edited.bindAutomation(model.modules[0],0),"bind selected preset");
        edited.getParameters()[2]->setValue(.5f);pump();
        check(combo.getText()=="Quarter *","automation preserves origin even at another preset's values");
        edited.getParameters()[2]->setValue(.25f);pump();check(combo.getText()=="Quarter","return to original clears star");
        juce::AudioBuffer<float> audio(2,64);juce::MidiBuffer midi;
        const auto render=[&](){audio.clear();edited.processBlock(audio,midi);};
        render();render();
        juce::MemoryBlock before;edited.getStateInformation(before);
        check(!pulse.isColourSpecified(juce::TextButton::buttonColourId)&&!pulse.getToggleState(),"sync starts momentary");
        pulse.onClick();
        check(pulse.isColourSpecified(juce::TextButton::buttonColourId)&&!pulse.getToggleState()&&counts->syncCount==0,"sync flash acknowledges queued request");
        render();render();check(counts->syncCount==1,"one click one actual DSP trigger");
        pulse.onClick();render();render();check(counts->syncCount==2,"repeated sync is another trigger");
        for(int i=0;i<6;++i)pump();
        check(!pulse.isColourSpecified(juce::TextButton::buttonColourId)&&!pulse.getToggleState(),"sync pulse expires, no latched state");
        juce::MemoryBlock after;edited.getStateInformation(after);check(after==before,"sync leaves persistent project unchanged");
        std::puts("NATIVE_PRESET_NAV_SYNC_PASS: dropdown, edited origin, project/chain recall, rapid arrows, host lane, momentary trigger and flash");
    }
    Processor p(std::make_unique<FixtureBackend>());
    check(p.getNumPrograms()==1&&p.getCurrentProgram()==0&&p.getProgramName(0)=="Default Rack"&&p.getProgramName(-1).isEmpty()&&p.getProgramName(1).isEmpty(),"reported program metadata");
    for(int i=0;i<8;++i)check(p.edit([](HostRuntime& h){return h.append(0);})==HostRuntime::Result::accepted,"append fixture");
    p.width.store(1000);p.height.store(710);
    juce::MemoryBlock initial;check(p.chainSave(initial),"chain save before GUI");
    {
        std::unique_ptr<juce::AudioProcessorEditor> editor(p.createEditor());editor->setVisible(true);check(editor->getWidth()==1000&&editor->getHeight()==scaledHeight(1000),"old free-form state migration");
        auto& canvas=required(*editor,"rr-canvas");auto& row=required(*editor,"rr-module-1");auto& knob=slider(row,"rr-control-0");auto& next=slider(row,"rr-control-6");
        // Sample actual painted surfaces in unobstructed logical strips,
        // not a separately generated reference tile. Detect flat fill,
        // incorrect direction, excessive contrast and over-bright panels.
        auto verifyMetal=[](const juce::Image& im,int x,int y,int minRed,int maxRed){
            int lo=255,hi=0;
            for(int i=0;i<12;++i){
                const auto c=im.getPixelAt(x,y+i);
                const int v=c.getRed();lo=std::min(lo,v);hi=std::max(hi,v);
                check(c.getAlpha()==255&&c.getBlue()>=v&&c.getBlue()-v<=8,"metal dark neutral palette");
                check(c==im.getPixelAt(x+1,y+i-1),"metal diagonal pitch");
                check(c==im.getPixelAt(x,y+i+12),"metal seamless pitch");
            }
            check(lo>=minRed&&hi<=maxRed&&hi-lo>=9&&hi-lo<=15,"metal visible but subdued");
        };
        // paint() alone avoids transforms, children and host screen capture.
        juce::Image face(juce::Image::RGB,row.getWidth(),row.getHeight(),true);
        {juce::Graphics g(face);row.paint(g);}
        verifyMetal(face,8,56,28,44);
        juce::Image whole(juce::Image::RGB,baseWidth,baseHeight,true);
        {juce::Graphics g(whole);canvas.paint(g);}
        verifyMetal(whole,150,12,28,44);
        verifyMetal(whole,150,150,16,31);
        std::puts("NATIVE_METAL_SURFACE_PASS: actual row/header/body paint, diagonal pitch, seamless tile and dark contrast");
        const auto before=knob.getBounds(),second=next.getBounds();check(second.getY()>before.getY()&&before.getX()==second.getX(),"fixed grid");
        check(required(row,"rr-label-5").getHeight()>=30,"two-line label bounds");
        auto& master=slider(*editor,"rr-master");check(master.getTextFromValue(100)=="100 %","master display");master.setValue(25,juce::sendNotificationSync);check(p.masterParameter().getValue()==.25f,"master GUI write");master.setValue(100,juce::sendNotificationSync);check(p.masterParameter().getValue()==1.f,"master GUI reset");
        check(knob.getTextFromValue(50)=="50 %","percent");check(slider(row,"rr-control-1").getTextFromValue(50)=="50 ms","milliseconds");
        check(slider(row,"rr-control-2").getTextFromValue(.5)=="0.50","dimensionless");check(slider(row,"rr-control-3").getTextFromValue(4)=="4:1","ratio");
        check(slider(row,"rr-control-4").getTextFromValue(99.9)=="99.9 %","fractional feedback");check(slider(row,"rr-control-6").getTextFromValue(-12)=="-12 dB","signed");
        check(slider(row,"rr-control-7").getTextFromValue(.5)=="0.5 s","seconds");check(slider(row,"rr-control-8").getTextFromValue(16000)=="16000 Hz","frequency");
        check(slider(row,"rr-control-9").getTextFromValue(12.09)=="12.09 semi","pitch");check(slider(row,"rr-control-10").getTextFromValue(.75)=="0.75 oct","bandwidth");check(slider(row,"rr-control-11").getTextFromValue(-4)=="-4 X","multiplier");
        check(required(row,"rr-grip").getWidth()>0,"grip");
        check(!required(row,"rr-preset-prev").isEnabled()&&!required(row,"rr-preset-next").isEnabled(),"no factory presets disable arrows");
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
    // Actual slider/ComboBox event handlers, not just formatting helpers.
    {std::unique_ptr<juce::AudioProcessorEditor> editor(fresh.createEditor());editor->setVisible(true);
        auto& row=required(*editor,"rr-module-1");auto& knob=slider(row,"rr-control-0");
        knob.setValue(70,juce::dontSendNotification);
        check(knob.getValueFromText("junk")==70&&knob.getValueFromText("42 %")==42,"slider parse binding");
        auto event=[](juce::Component& target){const auto now=juce::Time::getCurrentTime();auto pos=target.getLocalBounds().toFloat().getCentre();return juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(),pos,juce::ModifierKeys(juce::ModifierKeys::ctrlModifier|juce::ModifierKeys::leftButtonModifier),1.f,0.f,0.f,0.f,0.f,&target,&target,now,pos,now,1,false);};
        knob.mouseDown(event(knob));knob.mouseUp(event(knob));check(knob.getValue()==50,"Ctrl-click reset");
        auto& choice=dynamic_cast<juce::ComboBox&>(required(row,"rr-control-5"));choice.setSelectedId(1,juce::dontSendNotification);choice.mouseDown(event(choice));choice.mouseUp(event(choice));check(choice.getSelectedId()==2,"choice Ctrl reset");
        p.width.store(920);p.height.store(600);juce::MemoryBlock smaller;p.getStateInformation(smaller);
        const auto previousEpoch=fresh.recallEpoch.load();fresh.setStateInformation(smaller.getData(),static_cast<int>(smaller.getSize()));
        check(fresh.recallEpoch.load()!=previousEpoch&&fresh.recalledWidth.load()==920,"processor recall notification");
        // Flush the actual registered ChangeListener on the message thread,
        // independent of OS timer scheduling in an offscreen console fixture.
        fresh.projectChanges.dispatchPendingMessages();
        check(editor->getWidth()==920&&editor->getHeight()==600,"recall while editor open");
    }
    // A text editor may stay open when the recalled value happens to be
    // identical to the previous one; cancellation must not rely on setValue.
    {
        Processor textProcessor(std::make_unique<FixtureBackend>());
        check(textProcessor.setControllerParameter(0,.25f),"master text initial state");
        juce::MemoryBlock recalled;textProcessor.getStateInformation(recalled);
        std::unique_ptr<juce::AudioProcessorEditor> editor(textProcessor.createEditor());editor->setVisible(true);
        auto& master=slider(*editor,"rr-master");master.showTextBox();
        juce::Label* label=nullptr;for(auto* child:master.getChildren())if(auto* candidate=dynamic_cast<juce::Label*>(child)){label=candidate;break;}
        check(label&&label->isBeingEdited()&&label->getCurrentTextEditor(),"real master text edit opened");
        label->getCurrentTextEditor()->setText("90 %",false);
        check(textProcessor.restoreProjectState(recalled.getData(),static_cast<int>(recalled.getSize())),"recall during master text edit");
        textProcessor.projectChanges.dispatchPendingMessages();
        check(!label->isBeingEdited(),"recall discarded old text editor, even unchanged master");master.hideTextBox(false);
        check(textProcessor.masterParameter().getValue()==.25f,"old master text cannot change recalled project");
        master.showTextBox();check(label->getCurrentTextEditor()!=nullptr,"fresh text edit opened");
        label->getCurrentTextEditor()->setText("50 %",false);master.hideTextBox(false);
        check(textProcessor.masterParameter().getValue()==.5f,"fresh master text edit remains usable");
    }
    check(std::isinf(fresh.getTailLengthSeconds()),"infinite tail");
    check(parseValue("50 ms","msec",0,2000).value_or(-1)==50,"strict unit parse");
    check(parseValue("1,25 ms","msec",0,2000).value_or(-1)==1.25,"decimal comma");
    check(!parseValue("+-1 dB","dB",-50,20)&&parseValue("+1 dB","dB",-50,20)==1&&parseValue("-1 dB","dB",-50,20)==-1,"strict single sign");
    for(auto invalid:{"junk","12junk","10 Hz","NaN","-1 ms","3000 ms","1,2.3","+-1 ms","++1 ms","-+1 ms","--1 ms"})check(!parseValue(invalid,"msec",0,2000),"invalid numeric text accepted");
    check(parseId("18446744073709551614").value_or(0)==UINT64_MAX-1&&!parseId("-1")&&!parseId("18446744073709551616"),"unsigned IDs");
    auto unavailable=std::make_unique<FixtureBackend>();auto* switchable=unavailable.get();switchable->unavailable=true;
    Processor missing(std::move(unavailable));missing.setStateInformation(state.getData(),static_cast<int>(state.getSize()));
    check(missing.needsRecovery(),"failed project recall not latched");missing.prepareToPlay(48000,64);
    juce::MemoryBlock preserved;missing.getStateInformation(preserved);check(preserved==state&&missing.needsRecovery(),"failed project lost after prepare/save");
    check(missing.edit([](HostRuntime& h){return h.append(0);})==HostRuntime::Result::factoryFailed,"unresolved project overwritten");
    switchable->unavailable=false;missing.retryRecovery();RackState restored;juce::String message;
    check(!missing.needsRecovery()&&missing.snapshot(restored,message)&&restored.modules.size()==8,"resource retry recovery");
    juce::MemoryBlock recovered;missing.getStateInformation(recovered);check(recovered==state,"recovered project mismatch");
    // V15-01: an active, already automated project must survive a rejected
    // resource recall. CRC-valid unknown identity and construction failure
    // are distinct from invalid stream bytes and fresh-instance recovery.
    {
        ProjectState invalid;check(ProjectCodec::decode({static_cast<const std::uint8_t*>(state.getData()),state.getSize()},invalid),"target decode");
        invalid.rack.modules.back().imageHash[0]^=0x80;
        std::vector<std::uint8_t> rack,project;
        check(RackStateCodec::encode(invalid.rack,[](const ModuleState&){return true;},rack)&&ProjectCodec::encode(1100,700,true,rack,invalid.lanes,project),"CRC-valid unknown resource project");
        juce::MemoryBlock unknown(project.data(),project.size());
        auto corrupt=unknown;static_cast<std::uint8_t*>(corrupt.getData())[corrupt.getSize()-1]^=1;
        auto fixture=std::make_unique<FixtureBackend>();auto* faults=fixture.get();Processor active(std::move(fixture));
        check(active.edit([](HostRuntime& h){return h.append(0);})==HostRuntime::Result::accepted,"recall rollback source");
        RackState model;juce::String status;check(active.snapshot(model,status)&&active.bindAutomation(model.modules[0],0),"recall rollback lane");
        active.prepareToPlay(48000,64);
        juce::AudioBuffer<float> audio(2,64);juce::MidiBuffer midi;
        auto render=[&](float gain){for(int block=0;block<4;++block){for(int i=0;i<64;++i){audio.setSample(0,i,1);audio.setSample(1,i,-2);}active.processBlock(audio,midi);}for(int i=0;i<64;++i)check(audio.getSample(0,i)==gain&&audio.getSample(1,i)==-2*gain,"rejected recall altered stereo automation PCM");};
        auto* lane=active.getParameters()[2];lane->setValue(.75f);render(.75f);
        for(int mode=0;mode<3;++mode){
            // Fail the second module's constructor after the first succeeded.
            faults->unavailableId=mode==1?2:0;
            const auto& input=mode==0?unknown:mode==1?state:corrupt;
            juce::MemoryBlock before,after;active.getStateInformation(before);
            const auto epoch=active.uiEpoch(),recall=active.recallEpoch.load();
            check(!active.restoreProjectState(input.getData(),static_cast<int>(input.getSize())),"invalid resource recall accepted");
            active.getStateInformation(after);
            check(after==before&&!active.projectRecoveryPending()&&active.uiEpoch()==epoch&&active.recallEpoch.load()==recall,"rejected recall replaced saved state or epoch");
            check(active.snapshot(model,status)&&model.modules.size()==1&&active.automationParameter(model.modules[0],0)==lane,"rejected recall removed live routing");
            lane->setValue(.25f);render(.25f);active.getStateInformation(after);
            ProjectState saved;check(ProjectCodec::decode({static_cast<const std::uint8_t*>(after.getData()),after.getSize()},saved)&&saved.rack.modules.size()==1&&saved.rack.modules[0].parameters[0].value==25.f&&saved.lanes.find({1,model.modules[0].type,model.modules[0].imageHash,0})==0,"rejected recall lost automated save");
            lane->setValue(.75f);render(.75f);
        }
        faults->unavailableId=0;active.releaseResources();
        juce::MemoryBlock before,after;active.getStateInformation(before);
        check(!active.restoreProjectState(unknown.getData(),static_cast<int>(unknown.getSize())),"stopped invalid recall accepted");active.getStateInformation(after);check(after==before&&!active.projectRecoveryPending(),"stopped project replaced");
        check(active.restoreProjectState(state.getData(),static_cast<int>(state.getSize())),"valid recall after failures");active.getStateInformation(after);check(after==state,"valid recall did not commit");
        // A deliberately recalled empty project is established too.
        Processor empty(std::make_unique<FixtureBackend>()),emptyTarget(std::make_unique<FixtureBackend>());juce::MemoryBlock emptyState;empty.getStateInformation(emptyState);
        check(emptyTarget.restoreProjectState(emptyState.getData(),static_cast<int>(emptyState.getSize())),"empty project accepted");
        check(!emptyTarget.restoreProjectState(unknown.getData(),static_cast<int>(unknown.getSize())),"empty project invalid recall");emptyTarget.getStateInformation(after);check(after==emptyState&&!emptyTarget.projectRecoveryPending(),"established empty project replaced");
        // Initial unresolved project recovery retains its FIRST bytes even
        // when a subsequent unrelated recall also fails; valid retry commits.
        auto unavailable=std::make_unique<FixtureBackend>();auto* recovery=unavailable.get();recovery->unavailable=true;Processor first(std::move(unavailable));
        check(first.setControllerParameter(0,.25f),"host cache before initial recall");
        check(!first.restoreProjectState(state.getData(),static_cast<int>(state.getSize()))&&first.projectRecoveryPending(),"initial recovery not retained");
        check(!first.restoreProjectState(unknown.getData(),static_cast<int>(unknown.getSize())),"second unresolved project accepted");first.getStateInformation(after);check(after==state,"second failed recall replaced first recovery bytes");
        recovery->unavailable=false;first.retryRecovery();first.getStateInformation(after);check(after==state&&!first.projectRecoveryPending(),"initial recovery retry failed");
        std::puts("NATIVE_REJECTED_RECALL_PASS: resource/CRC failure, exact stereo and save, stopped/empty project, initial recovery");
    }
    // Full JUCE parameter -> exact core PCM, GUI -> parameter, stopped save,
    // fresh project recall and inert lane after unrelated chain import.
    {
        Processor automated(std::make_unique<FixtureBackend>());
        check(automated.getParameters().size()==146,"stable host parameter count");
        check(automated.edit([](HostRuntime& h){return h.append(0);})==HostRuntime::Result::accepted,"automation fixture");
        RackState model;juce::String status;check(automated.snapshot(model,status),"automation snapshot");
        check(automated.bindAutomation(model.modules[0],0)&&automated.automationLane(model.modules[0],0)==0,"explicit lane assignment");
        auto* param=dynamic_cast<juce::RangedAudioParameter*>(automated.getParameters()[2]);
        check(param&&param->getParameterID()=="rr_automation_001"&&param->getValue()==.5f,"stable host id and initial value");
        automated.prepareToPlay(48000,64);
        auto output=[](Processor& processor,float expected){
            juce::AudioBuffer<float> audio(2,64);juce::MidiBuffer midi;
            for(int block=0;block<4;++block){
                for(int i=0;i<64;++i){audio.setSample(0,i,1);audio.setSample(1,i,-2);}
                processor.processBlock(audio,midi);
            }
            for(int i=0;i<64;++i)check(std::abs(audio.getSample(0,i)-expected)<1e-6f&&std::abs(audio.getSample(1,i)+2*expected)<1e-6f,"automation PCM");
        };
        param->setValue(.75f);output(automated,.75f);
        {
            std::unique_ptr<juce::AudioProcessorEditor> editor(automated.createEditor());
            auto& row=required(*editor,"rr-module-1");auto& knob=slider(row,"rr-control-0");
            knob.setValue(25,juce::sendNotificationSync);check(param->getValue()==.25f,"GUI change reaches host parameter");
            output(automated,.25f);
        }
        param->setValue(.4f);juce::MemoryBlock project;automated.getStateInformation(project);
        check(project.getSize()>0,"stopped host value saved");
        Processor recalled(std::make_unique<FixtureBackend>());recalled.setStateInformation(project.getData(),static_cast<int>(project.getSize()));recalled.prepareToPlay(48000,64);
        check(recalled.snapshot(model,status)&&recalled.automationLane(model.modules[0],0)==0,"fresh project lane recall");
        output(recalled,.4f);recalled.getParameters()[2]->setValue(.6f);output(recalled,.6f);
        juce::MemoryBlock chain;check(recalled.chainSave(chain)&&recalled.chainLoad(chain.getData(),chain.getSize()),"import same chain");
        recalled.getParameters()[2]->setValue(.9f);
        output(recalled,.6f);output(recalled,.6f);
        check(recalled.snapshot(model,status)&&!recalled.automationLane(model.modules[0],0),"chain import retires prior lane");
    }
    // A host can recall synchronously from beginEdit; a write originating
    // in the old project must not follow that callback into the replacement.
    {
        Processor source(std::make_unique<FixtureBackend>()),target(std::make_unique<FixtureBackend>());
        check(source.setControllerParameter(0,.75f),"replacement master");
        check(source.edit([](HostRuntime& h){return h.append(0);})==HostRuntime::Result::accepted,"replacement module");
        RackState model;juce::String status;check(source.snapshot(model,status)&&source.bindAutomation(model.modules[0],0),"replacement lane");
        check(source.setControllerParameter(2,.75f),"replacement gain");
        juce::MemoryBlock replacement;source.getStateInformation(replacement);check(!replacement.isEmpty(),"replacement save");
        check(target.edit([](HostRuntime& h){return h.append(0);})==HostRuntime::Result::accepted,"initial module");
        check(target.snapshot(model,status)&&target.bindAutomation(model.modules[0],0),"initial lane");
        struct RecallSpy final:juce::AudioProcessorListener {
            Processor& target;const juce::MemoryBlock& replacement;
            unsigned begins=0,ends=0,values=0;bool restored=false;
            RecallSpy(Processor& p,const juce::MemoryBlock& b):target(p),replacement(b){}
            void audioProcessorParameterChanged(juce::AudioProcessor*,int,float) override{++values;}
            void audioProcessorChanged(juce::AudioProcessor*,const ChangeDetails&)override{}
            void audioProcessorParameterChangeGestureBegin(juce::AudioProcessor*,int)override{++begins;restored=target.restoreProjectState(replacement.getData(),static_cast<int>(replacement.getSize()));}
            void audioProcessorParameterChangeGestureEnd(juce::AudioProcessor*,int)override{++ends;}
        } spy(target,replacement);
        target.addListener(&spy);
        check(!target.setMasterFromGui(.5f,target.uiEpoch(),false)&&spy.restored,"reentrant master recall rejects old edit");
        check(target.masterParameter().getValue()==.75f&&spy.begins==1&&spy.ends==1&&spy.values==0,"reentrant master recall retains replacement; no value echo");
        check(target.snapshot(model,status),"replacement module snapshot");
        check(target.setModuleParameter(model.modules[0],0,25.f,nullptr,target.uiEpoch())==Processor::Result::invalid,"reentrant lane recall rejects old edit");
        check(target.getParameters()[2]->getValue()==.75f&&spy.begins==2&&spy.ends==2&&spy.values==0,"reentrant lane retains replacement");
        juce::MemoryBlock saved;target.getStateInformation(saved);check(saved==replacement,"reentrant gestures preserve saved replacement");
        target.removeListener(&spy);
    }
    // Actual Processor scheduling, using the same timed queue API as the
    // pinned VST3 wrapper. The synthetic gain is an independent PCM oracle.
    {
        struct Point {int offset;double value;};
        auto read=[](void* context,int index,int& offset,double& value)noexcept {
            const auto& points=*static_cast<std::vector<Point>*>(context);
            if(index<0||static_cast<std::size_t>(index)>=points.size())return false;
            const auto& p=points[static_cast<std::size_t>(index)];offset=p.offset;value=p.value;return true;
        };
        const std::vector<Point> events{{0,.5},{63,.25},{64,.75},{129,1.},{192,.125}};
        auto curve=[&](int at,bool ramp){if(ramp)return .5+static_cast<double>(at+1)/1024.;double v=.5;for(auto p:events)if(p.offset<=at)v=p.value;return v;};
        auto run=[&](const std::vector<int>& partitions,bool ramp){
            Processor timed(std::make_unique<FixtureBackend>());
            check(timed.edit([](HostRuntime& h){return h.append(0);})==HostRuntime::Result::accepted,"timed fixture");
            RackState model;juce::String status;check(timed.snapshot(model,status)&&timed.bindAutomation(model.modules[0],0),"timed bind");
            timed.prepareToPlay(48000,512);std::array<float,640> pcm{};int pos=0;std::size_t block=0;
            while(pos<320){const int n=std::min(partitions[block++%partitions.size()],320-pos);std::vector<Point> points;
                if(ramp)points.push_back({n-1,curve(pos+n-1,true)});
                else for(int k=0;k<n;++k){const auto at=pos+k;const auto v=curve(at,false);if(k==0||k==n-1||v!=curve(at-1,false)||v!=curve(at+1,false))points.push_back({k,v});}
                timed.beginVst3Block(n);check(timed.registerVst3Queue(2,{&points,static_cast<int>(points.size()),read}),"timed queue registered");
                juce::AudioBuffer<float> audio(2,n);juce::MidiBuffer midi;for(int i=0;i<n;++i){audio.setSample(0,i,1.f);audio.setSample(1,i,-2.f);}
                timed.processBlock(audio,midi);check(timed.finishVst3Block(),"timed queue applied");
                for(int i=0;i<n;++i){pcm[static_cast<std::size_t>(2*(pos+i))]=audio.getSample(0,i);pcm[static_cast<std::size_t>(2*(pos+i)+1)]=audio.getSample(1,i);}pos+=n;
            }
            check(timed.getParameters()[2]->getValue()==static_cast<float>(curve(319,ramp)),"timed last value");return pcm;
        };
        for(bool ramp:{false,true}){const auto whole=run({320},ramp);const auto irregular=run({128,1,63,7,121},ramp);check(whole==irregular,"actual Processor host partition equivalence");
        for(int i=0;i<320;++i){float expected=0;if(i>=64){const auto boundary=((i-64)/64)*64;expected=static_cast<float>(curve(boundary,ramp));}
            check(whole[static_cast<std::size_t>(2*i)]==expected&&whole[static_cast<std::size_t>(2*i+1)]==-2.f*expected,"actual Processor timed PCM oracle");}}
    }
    // Actual Processor timed queue path under deterministic preset and setter
    // interleavings, using the same fixture as the independent core PCM test.
    for(int scenario=0;scenario<3;++scenario){
        auto backend=std::make_unique<retrorack::test::TransitionFixture>();auto* fixture=backend.get();
        Processor tested(std::move(backend));
        const int moduleCount=scenario==2?1:2;
        for(int i=0;i<moduleCount;++i)check(tested.edit([](HostRuntime& h){return h.append(0);})==Processor::Result::accepted,"transition append");
        RackState model;juce::String status;check(tested.snapshot(model,status),"transition snapshot");
        for(const auto& m:model.modules)check(tested.bindAutomation(m,1),"transition bind");
        if(scenario==1)check(tested.setControllerParameter(0,.25f),"transition master initial");
        tested.prepareToPlay(48000,192);
        juce::MidiBuffer midi;
        auto render=[&](int count){juce::AudioBuffer<float> audio(2,count);for(int i=0;i<count;++i){audio.setSample(0,i,1.f);audio.setSample(1,i,-2.f);}tested.processBlock(audio,midi);return audio;};
        auto exact=[&](const juce::AudioBuffer<float>& audio,float gain){for(int i=0;i<audio.getNumSamples();++i)check(audio.getSample(0,i)==gain&&audio.getSample(1,i)==-2.f*gain,"transition exact stereo PCM");};
        for(int i=0;i<5;++i)(void)render(64);
        exact(render(64),scenario==0?4.f:scenario==1?1.75f:2.f);
        auto preset=[&]{check(tested.edit([](HostRuntime& h){return h.preset(2,0);})==Processor::Result::accepted,"transition preset B");};
        struct Point{int offset;double value;};
        auto read=[](void* context,int index,int& at,double& value)noexcept{auto& points=*static_cast<std::vector<Point>*>(context);if(index<0||static_cast<std::size_t>(index)>=points.size())return false;at=points[static_cast<std::size_t>(index)].offset;value=points[static_cast<std::size_t>(index)].value;return true;};
        std::vector<Point> points=scenario==1?std::vector<Point>{{0,.25},{63,.25},{64,.75},{191,.75}}:std::vector<Point>{{0,.75}};
        if(scenario==0)fixture->onSetter=[&]{preset();return true;};
        else if(scenario==1)fixture->onRender=preset;
        else fixture->onSetter=[&]{check(tested.setControllerParameter(2,.5f)&&tested.setControllerParameter(2,.75f),"ABA newer controller writes");return false;};
        const int count=scenario==1?192:64;
        tested.beginVst3Block(count);
        if(scenario==1)check(tested.registerVst3Queue(0,{&points,static_cast<int>(points.size()),read}),"master queue");
        // The rejected-setter scenario uses a one-shot controller write:
        // no later endpoint may accidentally re-send the rejected value.
        if(scenario==2){tested.discardVst3Block();check(tested.setControllerParameter(2,.75f),"ABA initial write");}
        else{
            for(int i=0;i<moduleCount;++i)check(tested.registerVst3Queue(i+2,{&points,static_cast<int>(points.size()),read}),"transition gain queue");
            check(tested.validateVst3Block(),"transition preflight");
        }
        (void)render(count);
        if(scenario!=2)check(tested.finishVst3Block(),"accepted timed block");
        if(scenario==0)exact(render(64),36.f);
        if(scenario==2){check(tested.getParameters()[2]->getValue()==.75f,"ABA newer equal request retained");exact(render(64),2.f);exact(render(64),6.f);}
        for(int i=0;i<5;++i)(void)render(64);
        exact(render(64),scenario==0?18.f:scenario==1?13.75f:6.f);
        check(tested.snapshot(model,status)&&model.modules[0].parameters[0].value==6.f,"transition actual A state");
        if(scenario!=2)check(model.modules[1].parameters[0].value==3.f,"transition actual B preset");
        check(model.masterWet==(scenario==1?.75f:1.f),"transition master state");
        juce::MemoryBlock stored;tested.getStateInformation(stored);ProjectState restored;
        check(ProjectCodec::decode(std::span(static_cast<const std::uint8_t*>(stored.getData()),stored.getSize()),restored)&&restored.rack==model,"transition saved state equals live state");
    }
    // Actual Processor listener callbacks: persistent edits dirty the project;
    // restoring the same state does not emit a synthetic parameter gesture.
    {
        struct Spy final:juce::AudioProcessorListener {
            unsigned dirty=0,refresh=0,values=0;
            void audioProcessorParameterChanged(juce::AudioProcessor*,int,float) override{++values;}
            void audioProcessorChanged(juce::AudioProcessor* processor,const ChangeDetails& d) override{
                if(d.nonParameterStateChanged)++dirty;
                if(static_cast<Processor*>(processor)->isHostValueRefresh())++refresh;
            }
        } spy;
        Processor p(std::make_unique<FixtureBackend>());p.addListener(&spy);
        auto pump=[](){for(int i=0;i<8;++i){juce::Thread::sleep(20);juce::Timer::callPendingTimersSynchronously();}};
        check(p.edit([](HostRuntime& h){return h.append(0);})==Processor::Result::accepted,"dirty append");pump();check(spy.dirty>0,"structural edit sends dirty");
        RackState model;juce::String status;unsigned epoch=0;check(p.snapshot(model,status,&epoch),"epoch snapshot");const auto old=model.modules[0];
        check(p.bindAutomation(old,0,epoch),"bind before recall");pump();check(spy.refresh>0&&spy.values==0,"lane seed is cache refresh, not parameter edit");
        juce::MemoryBlock state;p.getStateInformation(state);check(state.getSize()>0,"epoch fixture save");
        spy.dirty=spy.refresh=spy.values=0;
        p.setStateInformation(state.getData(),static_cast<int>(state.getSize()));pump();check(spy.dirty==0&&spy.refresh>0&&spy.values==0,"sterile recall notification");
        check(p.uiEpoch()!=epoch,"same-id recall invalidates old editor actions");
        check(p.edit([](HostRuntime& h){return h.remove(1);},epoch)==Processor::Result::invalid,"stale row delete rejected");
        check(p.setModuleParameter(old,0,75.f,nullptr,epoch)==Processor::Result::invalid&&!p.bindAutomation(old,1,epoch),"stale controls/menu rejected");
        check(p.snapshot(model,status)&&model.modules.size()==1&&model.modules[0].parameters[0].value==50.f,"stale actions leave fresh project unchanged");
        check(p.setControllerParameter(0,.5f)&&p.masterParameter().getValue()==.5f&&spy.values==0,"controller update is not user gesture");
        check(p.setMasterFromGui(.75f,p.uiEpoch(),false)&&p.masterParameter().getValue()==.75f&&spy.values==1,"accepted master GUI edit reported");
        check(!p.setMasterFromGui(.25f,epoch,false)&&p.masterParameter().getValue()==.75f&&spy.values==1,"stale master GUI edit rejected");
        p.removeListener(&spy);
    }
    {
        Processor bounds(std::make_unique<FixtureBackend>());
        check(bounds.configureVst3Maximum(65536)&&!bounds.configureVst3Maximum(65537)&&!bounds.configureVst3Maximum(0),"processor rejects unsupported maximum");
        bounds.beginVst3Block(0);
        int dummy=0;auto read=[](void*,int,int&,double&)noexcept{return false;};
        check(bounds.registerVst3Queue(0,{&dummy,0,read}),"empty queue allowed once");
        check(!bounds.registerVst3Queue(0,{&dummy,0,read})&&!bounds.validateVst3Block()&&!bounds.finishVst3Block(),"duplicate empty descriptor rejected before flush");
    }
    // A real Processor queue reader can re-enter recall before registration
    // returns. Its block's original revision must remain the only authority.
    {
        Processor p(std::make_unique<FixtureBackend>());
        check(p.edit([](HostRuntime& h){return h.append(0);})==Processor::Result::accepted,"stale queue append");
        RackState model;juce::String status;check(p.snapshot(model,status)&&p.bindAutomation(model.modules[0],0),"stale queue bind");
        p.getParameters()[2]->setValue(.375f);juce::MemoryBlock saved;p.getStateInformation(saved);
        check(saved.getSize()>0,"stale queue save");p.prepareToPlay(48000,64);
        struct Recall {Processor* p;juce::MemoryBlock* saved;bool fired=false;bool restored=false;} recall{&p,&saved};
        auto read=[](void* context,int index,int& at,double& value)noexcept {
            auto& x=*static_cast<Recall*>(context);if(index!=0)return false;
            if(!x.fired){x.fired=true;try{x.restored=x.p->restoreProjectState(x.saved->getData(),static_cast<int>(x.saved->getSize()));}catch(...){return false;}}
            at=0;value=.75;return x.restored;
        };
        p.beginVst3Block(64);check(p.registerVst3Queue(2,{&recall,1,read})&&recall.restored,"recall during old host queue");
        juce::AudioBuffer<float> audio(2,64);juce::MidiBuffer midi;for(int i=0;i<64;++i){audio.setSample(0,i,7.f);audio.setSample(1,i,-11.f);}
        check(!p.validateVst3Block(),"stale queue rejected before render");p.processBlock(audio,midi);
        for(int i=0;i<64;++i)check(audio.getSample(0,i)==7.f&&audio.getSample(1,i)==-11.f,"rejected call leaves input buffer unchanged");
        check(!p.finishVst3Block()&&p.getParameters()[2]->getValue()==.375f,"old queue rejected, recalled lane retained");
        for(int k=0;k<5;++k){for(int i=0;i<64;++i){audio.setSample(0,i,1.f);audio.setSample(1,i,-2.f);}p.processBlock(audio,midi);
            for(int i=0;i<64;++i)check(k==0?(audio.getSample(0,i)==0.f&&audio.getSample(1,i)==0.f):(audio.getSample(0,i)==.375f&&audio.getSample(1,i)==-.75f),"first and subsequent PCM exclude failed-call marker");}
        for(int i=0;i<64;++i)check(audio.getSample(0,i)==.375f&&audio.getSample(1,i)==-.75f,"stale queue did not affect recalled PCM");
        juce::MemoryBlock after;p.getStateInformation(after);check(after==saved,"stale queue did not change saved project");
        auto invalid=saved;static_cast<std::uint8_t*>(invalid.getData())[0]^=1;
        check(!p.restoreProjectState(invalid.getData(),static_cast<int>(invalid.getSize())),"invalid recall result propagated");
    }
    // Ordered A/B/C recalls with a single-quantum C pulse: the same public
    // processor/state path used by the VST3 wrapper, including exact delay.
    {
        Processor tested(std::make_unique<retrorack::test::TransitionFixture>());
        auto makeProject=[](std::uint64_t id,float gain,float master,bool bind){
            retrorack::test::TransitionFixture fixture;RackState model;model.nextId=id+1;model.masterWet=master;
            auto m=fixture.effects()[0].defaults();m.id=id;m.parameters[0].value=gain;model.modules.push_back(m);
            AutomationLanes lanes;if(bind)check(lanes.bind({id,m.type,m.imageHash,1},model)==0,"cohort project lane");
            std::vector<std::uint8_t> rack,project;check(RackStateCodec::encode(model,[&](const ModuleState& mod){return fixture.validates(mod);},rack)&&ProjectCodec::encode(920,600,false,rack,lanes,project),"cohort project encode");
            return juce::MemoryBlock(project.data(),project.size());
        };
        auto a=makeProject(1,2,.25f,true),b=makeProject(2,3,.25f,true),c=makeProject(3,5,.75f,true);
        auto recall=[&](const juce::MemoryBlock& bytes){check(tested.restoreProjectState(bytes.getData(),static_cast<int>(bytes.getSize())),"ordered recall accepted");};
        juce::MidiBuffer midi;auto render=[&](int count){juce::AudioBuffer<float> pcm(2,count);for(int i=0;i<count;++i){pcm.setSample(0,i,1.f);pcm.setSample(1,i,-2.f);}tested.processBlock(pcm,midi);return pcm;};
        auto exact=[](const juce::AudioBuffer<float>& pcm,float gain){for(int i=0;i<pcm.getNumSamples();++i)check(pcm.getSample(0,i)==gain&&pcm.getSample(1,i)==-2.f*gain,"cohort exact full PCM");};
        recall(a);tested.prepareToPlay(48000,64);(void)render(64);exact(render(64),1.25f);
        recall(b);exact(render(64),1.25f);recall(c);
        struct Value{double v;};Value pulse{.875};auto read=[](void* context,int index,int& at,double& value)noexcept{if(index!=0)return false;at=0;value=static_cast<Value*>(context)->v;return true;};
        auto timed=[&]{tested.beginVst3Block(64);check(tested.registerVst3Queue(2,{&pulse,1,read})&&tested.validateVst3Block(),"cohort timed pulse");auto pcm=render(64);check(tested.finishVst3Block(),"cohort timed accepted");return pcm;};
        auto old=timed();check(old.getSample(0,63)==1.5f&&old.getSample(1,63)==-3.f,"B graph and B master");
        juce::MemoryBlock saved;tested.getStateInformation(saved);ProjectState savedState;
        check(ProjectCodec::decode(std::span(static_cast<const std::uint8_t*>(saved.getData()),saved.getSize()),savedState)&&savedState.rack.masterWet==.75f&&savedState.rack.modules[0].parameters[0].value==7.f,"C pulse saved");
        pulse.v=.625;auto audible=timed();for(int i=0;i<64;++i){const float expected=mixFinite(1.5f,5.5f,static_cast<float>(i)/63.f);check(audible.getSample(0,i)==expected&&audible.getSample(1,i)==-2.f*expected,"C pulse full PCM envelope");}
        exact(render(64),4.f);
        // Both GUI and DAW-bound paths must use the same input boundary.
        for(bool bound:{false,true}){
            auto project=makeProject(4,2,1,bound);recall(project);for(int i=0;i<3;++i)(void)render(64);exact(render(64),2.f);
            RackState model;juce::String status;unsigned epoch=0;check(tested.snapshot(model,status,&epoch),"cohort UI snapshot");
            (void)render(32);check(tested.setModuleParameter(model.modules[0],1,6.f,nullptr,epoch)==Processor::Result::accepted,"midquantum GUI edit");(void)render(32);exact(render(64),2.f);exact(render(64),6.f);
        }
        // Actual Processor snapshot and serialized state use a single host
        // group while the audio thread alternates two coherent tuples.
        auto project=makeProject(5,2,.25f,true);recall(project);std::atomic<bool> done=false,failed=false;
        std::thread writer([&]{for(int i=0;i<40000;++i){Value v{i%2?.75:.25};tested.beginVst3Block(0);if(!tested.registerVst3Queue(0,{&v,1,read})||!tested.registerVst3Queue(2,{&v,1,read})||!tested.finishVst3Block())failed=true;if(i%16==0)std::this_thread::yield();}done=true;});
        unsigned reads=0,mixed=0;while(!done){RackState model;juce::String status;if(tested.snapshot(model,status)){++reads;if(model.modules[0].parameters[0].value!=8.f*model.masterWet)++mixed;}}
        writer.join();check(!failed&&reads>0&&mixed==0,"coherent native Processor master/lane snapshot");
        std::puts("NATIVE_COHORT_TRANSITIONS_PASS: ordered recall pulse, bound/unbound GUI, coherent snapshots");
    }
    std::puts("NATIVE_GUI_SMOKE_PASS: fixed canvas, all unit families, transformed hit testing, scrolling, project zoom recall, unchanged chain state");
}
