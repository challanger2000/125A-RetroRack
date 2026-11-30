#include "Plugin.hpp"
#include "GuiPresentation.hpp"
#include <cstdio>
#include <cstdlib>
using namespace retrorack;
using namespace retrorack::plugin;
using namespace retrorack::plugin::presentation;
static void check(bool b,const char* why){if(!b){std::fprintf(stderr,"%s\n",why);std::exit(1);}}
class FixtureModule final:public RackModule{
    float gain_;
public:
    explicit FixtureModule(const ModuleState& m):RackModule(m.id),gain_(m.parameters[0].value/100.f){}
    bool setParameter(std::uint32_t key,float value)noexcept override{if(key==0)gain_=value/100.f;return true;}
    void render(QuantumStream::Block& b)noexcept override{for(auto& x:b)x*=gain_;}
};
class FixtureBackend final:public Backend{
    std::vector<EffectDescription> list_;
public:
    bool unavailable=false;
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
    std::shared_ptr<RackModule> create(const ModuleState& m,int)override{if(unavailable)throw std::runtime_error("missing fixture resource");return std::make_shared<FixtureModule>(m);}
};
static juce::Component* find(juce::Component& parent,const juce::String& id){
    if(parent.getComponentID()==id)return &parent;for(auto* child:parent.getChildren())if(auto* c=find(*child,id))return c;return nullptr;
}
static juce::Component& required(juce::Component& parent,const juce::String& id){auto* c=find(parent,id);check(c!=nullptr,"component not found");return *c;}
static juce::Slider& slider(juce::Component& parent,const juce::String& id){auto* s=dynamic_cast<juce::Slider*>(&required(parent,id));check(s!=nullptr,"slider type");return *s;}
int main(){
    juce::ScopedJuceInitialiser_GUI gui;
    Processor p(std::make_unique<FixtureBackend>());
    check(p.getNumPrograms()==1&&p.getCurrentProgram()==0&&p.getProgramName(0)=="Default Rack"&&p.getProgramName(-1).isEmpty()&&p.getProgramName(1).isEmpty(),"reported program metadata");
    for(int i=0;i<8;++i)check(p.edit([](HostRuntime& h){return h.append(0);})==HostRuntime::Result::accepted,"append fixture");
    p.width.store(1000);p.height.store(710);
    juce::MemoryBlock initial;check(p.chainSave(initial),"chain save before GUI");
    {
        std::unique_ptr<juce::AudioProcessorEditor> editor(p.createEditor());editor->setVisible(true);check(editor->getWidth()==1000&&editor->getHeight()==scaledHeight(1000),"old free-form state migration");
        auto& canvas=required(*editor,"rr-canvas");auto& row=required(*editor,"rr-module-1");auto& knob=slider(row,"rr-control-0");auto& next=slider(row,"rr-control-6");
        const auto before=knob.getBounds(),second=next.getBounds();check(second.getY()>before.getY()&&before.getX()==second.getX(),"fixed grid");
        check(required(row,"rr-label-5").getHeight()>=30,"two-line label bounds");
        auto& master=slider(*editor,"rr-master");check(master.getTextFromValue(100)=="100 %","master display");master.setValue(25,juce::sendNotificationSync);check(p.masterParameter().getValue()==.25f,"master GUI write");master.setValue(100,juce::sendNotificationSync);check(p.masterParameter().getValue()==1.f,"master GUI reset");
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
        juce::AudioBuffer<float> audio(2,64);juce::MidiBuffer midi;audio.clear();p.processBlock(audio,midi);
        check(!p.finishVst3Block()&&p.getParameters()[2]->getValue()==.375f,"old queue rejected, recalled lane retained");
        for(int k=0;k<5;++k){for(int i=0;i<64;++i){audio.setSample(0,i,1.f);audio.setSample(1,i,-2.f);}p.processBlock(audio,midi);}
        for(int i=0;i<64;++i)check(audio.getSample(0,i)==.375f&&audio.getSample(1,i)==-.75f,"stale queue did not affect recalled PCM");
        juce::MemoryBlock after;p.getStateInformation(after);check(after==saved,"stale queue did not change saved project");
        auto invalid=saved;static_cast<std::uint8_t*>(invalid.getData())[0]^=1;
        check(!p.restoreProjectState(invalid.getData(),static_cast<int>(invalid.getSize())),"invalid recall result propagated");
    }
    std::puts("NATIVE_GUI_SMOKE_PASS: fixed canvas, all unit families, transformed hit testing, scrolling, project zoom recall, unchanged chain state");
}
