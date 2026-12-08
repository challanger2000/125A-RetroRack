// Native JUCE component audit. Uses actual production Processor and Editor.
// Dispatches real component handlers with synthetic events; not a DAW or OS hit test.
#include "../src/plugin/Processor.hpp"
#include "../src/plugin/RackPresetFile.hpp"
#include <cstdio>
#include <stdexcept>
#include <memory>
#include <bit>
#include <future>
#include <chrono>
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
        if(actual==.6667f)check(g.begins==1&&g.ends==1&&g.changes==1,"exact reset host gesture");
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
    const auto sequential=f.p->beginPresetRecall(f.p->parameterEpoch());
    check(sequential&&f.p->loadPreset(presetA,sequential)&&f.state()==presetA&&f.read(lane)==.6f,"sequential preset");
    pcm(.6f);++c.controls;
    for(bool validNewer:{true,false}){
        check(restore(baseline),"interleaved baseline");
        const auto expectedEpoch=f.p->view().epoch;
        check(f.p->view().epoch==expectedEpoch,"GUI entry epoch guard");
        const auto earlier=f.p->beginPresetRecall(expectedEpoch);
        check(earlier!=0,"reserve before file read");
        // This is the deterministic read-boundary rendezvous: the earlier
        // GUI selection passed its guard, then host recall occurs before
        // the earlier bytes are returned to loadPreset.
        if(validNewer)check(restore(projectB),"newer host recall B");
        else check(!f.p->restoreProjectState(nullptr,0),"newer failed recall");
        const auto intended=validNewer?projectB:baseline;
        const float intendedValue=validNewer?.75f:.5f;
        check(f.state()==intended,"host recall before file returns");
        if(validNewer)check(f.p->beginPresetRecall(expectedEpoch)==0,"stale editor must not supersede recall");
        const auto accepted=f.p->loadPreset(presetA,earlier);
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

// Separate positive-only coverage of actual component mapping and meter
// publication. Known red findings are not re-run in this mode.
static void controlMapping(){
    unsigned types=0,lanes=0,edits=0;
    for(const auto& def:effects){
        auto p=std::make_unique<Processor>();
        check(p->add(def.type,p->parameterEpoch()),"mapping add");
        std::unique_ptr<juce::AudioProcessorEditor> editor(p->createEditorIfNeeded());
        check(bool(editor),"mapping editor");
        editor->setVisible(true);
        const auto snapshot=[&]{
            std::array<float,parameterCount> values{};
            check(p->copyParameterValues(values),"mapping snapshot");return values;
        };
        for(unsigned k=0;k<def.parameters.size()&&!def.parameters[k].empty();++k){
            const auto lane=parameterIndex(0,k);
            auto* s=dynamic_cast<juce::Slider*>(findID(*editor,"mda-param-"+juce::String(lane)));
            check(s&&s->isVisible(),"actual named slider");
            for(float expected:{.25f,.75f}){
                const auto before=snapshot();
                s->setValue(double(expected)*100.,juce::sendNotificationSync);
                const auto after=snapshot();
                check(after[lane]==expected,"actual slider writes intended lane");
                for(unsigned j=0;j<parameterCount;++j)
                    if(j!=lane)check(before[j]==after[j],"no unintended parameter lane");
                ++edits;
            }
            ++lanes;
        }
        ++types;
    }
    check(types==35&&lanes==211&&edits==422,"complete visible effect control mapping");
    std::printf("GUI_MAPPING_RESULT types=%u lanes=%u edits=%u unchanged_other_lane_checks=%u\n",types,lanes,edits,edits*(parameterCount-1));
}
static void meterPublication(bool only882=false){
    unsigned cases=0,words=0,negative=0;
    for(double rate:{44100.,48000.,88200.,96000.}){
        if((rate==88200.)!=only882)continue;
        auto p=std::make_unique<Processor>();
        check(p->add(Fx::SpecMeter,p->parameterEpoch()),"meter add");
        check(p->meter(0)==std::array<float,26>{},"initial meter silence");
        p->prepareToPlay(rate,512);
        check(p->readyForAudio(),"meter prepare");
        juce::AudioBuffer<float> buffer(2,512);juce::MidiBuffer midi;
        for(unsigned block=0;block<64;++block){
            for(int i=0;i<512;++i){
                const auto n=block*512u+unsigned(i);
                buffer.setSample(0,i,n%2?.25f:-.25f);
                buffer.setSample(1,i,float(.25*std::sin(6.283185307179586*100.*double(n)/rate)));
            }
            p->processBlock(buffer,midi);
            for(int i=0;i<512;++i){
                const auto n=block*512u+unsigned(i);
                check(buffer.getSample(0,i)==(n%2?.25f:-.25f)&&
                      buffer.getSample(1,i)==float(.25*std::sin(6.283185307179586*100.*double(n)/rate)),"meter transparent stereo");
                words+=2;
            }
        }
        const unsigned high=rate>64000.?12u:11u;
        const auto actual=p->meter(0);
        auto distinguishes=[&](const std::array<float,26>& reading){
            for(float v:reading)if(!std::isfinite(v)||v<0.f)return false;
            float lowRight=0.f;for(unsigned i=0;i<8;++i)lowRight=std::max(lowRight,reading[13+i]);
            return reading[high]>.01f&&reading[high]>10.f*reading[7]&&
                   lowRight>.01f&&lowRight>10.f*reading[13+high];
        };
        check(distinguishes(actual),"actual stereo meter frequency discrimination");
        std::array<float,26> zero{};check(!distinguishes(zero),"zero meter negative");++negative;
        auto swapped=actual;for(unsigned i=0;i<13;++i)std::swap(swapped[i],swapped[13+i]);
        check(!distinguishes(swapped),"swapped stereo bands negative");++negative;
        auto invalid=actual;invalid[high]=std::numeric_limits<float>::quiet_NaN();
        check(!distinguishes(invalid),"invalid meter negative");++negative;
        // Meter is bypassed before processing, so its published values hold
        // after wet fade completes. Do not equate this with a UI paint check.
        check(p->editParameter(parameterIndex(0,controls),p->parameterEpoch(),1.f),"meter bypass");
        for(unsigned i=0;i<16;++i){buffer.clear();p->processBlock(buffer,midi);}
        const auto held=p->meter(0);
        for(unsigned i=0;i<16;++i){buffer.clear();p->processBlock(buffer,midi);}
        check(p->meter(0)==held,"bypassed meter holds publication");
        p->releaseResources();
        ++cases;
        std::printf("METER_PUBLICATION rate=%.0f left_high=%.9g right_high=%.9g\n",rate,actual[high],actual[13+high]);
    }
    check(cases==(only882?1u:3u)&&words==cases*65536&&negative==cases*3,"meter scenario coverage");
    std::printf("METER_PUBLICATION_RESULT cases=%u transparent_words=%u negative_controls=%u\n",cases,words,negative);
}

// Force real budget denial without allocating dummy gigabytes. The
// processor and storage budget are linked from the same shared-code target.
static void resourceCoverage(){
    using namespace mda_snapshot;
    check(processStorageBudget.used()==0,"isolated storage budget");
    unsigned denials=0,controls=0;
    juce::MemoryBlock recorded;
    {
        auto p=std::make_unique<Processor>();
        p->prepareToPlay(48000.,128);check(p->readyForAudio(),"looper prepare");
        check(p->add(Fx::Looplex,p->parameterEpoch()),"looper add");
        juce::AudioBuffer<float> b(2,128);juce::MidiBuffer midi;
        const auto lane=parameterIndex(0,2);
        check(p->editParameter(lane,p->parameterEpoch(),1.f),"record start");
        for(unsigned block=0;block<8;++block){
            for(int i=0;i<128;++i){b.setSample(0,i,.125f);b.setSample(1,i,-.25f);}
            p->processBlock(b,midi);
            for(int i=0;i<128;++i)check(b.getSample(0,i)==.125f&&b.getSample(1,i)==-.25f,"record monitor");
        }
        check(p->editParameter(lane,p->parameterEpoch(),0.f),"record stop");
        b.clear();p->processBlock(b,midi);
        p->releaseResources();
        check(p->saveProjectState(recorded)&&recorded.getSize()>4096,"recorded state");
        const auto used=processStorageBudget.used();check(used>0,"actual allocated storage");
        {
            StorageReservation occupied(processStorageBudget,processStorageBudget.maximum()-used);
            p->prepareToPlay(96000.,128);
            check(!p->readyForAudio(),"rate migration denied");
            juce::MemoryBlock after;
            check(p->saveProjectState(after)&&after==recorded,"denied migration retains recorded state");
            check(processStorageBudget.used()==processStorageBudget.maximum(),"denied migration budget unchanged");
            ++denials;
        }
        p->prepareToPlay(48000.,128);check(p->readyForAudio(),"same-rate retry");
        b.clear();p->processBlock(b,midi);
        for(int i=0;i<128;++i)
            check(std::abs(b.getSample(0,i)-.125f)<.0001f&&std::abs(b.getSample(1,i)+.25f)<.0001f,"recorded playback after denial");
        p->releaseResources();++controls;
    }
    check(processStorageBudget.used()==0,"recorded owner destroyed");
    {
        Fixture f(Fx::Overdrive,parameterIndex(0,2),.75f);
        const auto before=f.state();const auto epoch=f.p->parameterEpoch();
        {
            StorageReservation occupied(processStorageBudget,processStorageBudget.maximum());
            check(!f.p->add(Fx::Looplex,epoch),"actual add denied");++denials;
            check(f.state()==before&&f.p->view().count==1&&f.p->parameterEpoch()==epoch,"denied add rollback");
            check(!f.p->restoreProjectState(recorded.getData(),int(recorded.getSize())),"actual recorded recall denied");++denials;
            check(f.state()==before&&f.p->view().count==1&&f.p->parameterEpoch()==epoch,"denied recall rollback");
        }
        f.p->prepareToPlay(48000.,128);check(f.p->readyForAudio(),"rollback ordinary prepare");
        juce::AudioBuffer<float> b(2,128);juce::MidiBuffer midi;
        for(int i=0;i<128;++i){b.setSample(0,i,.125f);b.setSample(1,i,-.25f);}
        f.p->processBlock(b,midi);
        for(int i=0;i<128;++i)check(std::abs(b.getSample(0,i)-.125f*std::sqrt(10.f))<2e-6f&&std::abs(b.getSample(1,i)+.25f*std::sqrt(10.f))<2e-6f,"denied add/recall keeps stereo PCM");
        f.p->releaseResources();++controls;
        check(f.p->restoreProjectState(recorded.getData(),int(recorded.getSize())),"recorded retry succeeds");
        juce::MemoryBlock after;
        check(f.p->saveProjectState(after)&&after==recorded,"successful recorded retry exact state");++controls;
    }
    check(processStorageBudget.used()==0,"all owners released");
    std::printf("RESOURCE_COVERAGE_RESULT denials=%u controls=%u final_used=%zu\n",denials,controls,processStorageBudget.used());
}

static void savePathRegression(){
    Fixture f(Fx::Overdrive,parameterIndex(0,2),.75f);
    const auto temp=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("mda-save-path-","",false);
    check(temp.createDirectory().wasOk(),"create private fixture directory");
    struct Cleanup{juce::File directory;~Cleanup(){directory.deleteRecursively();}} cleanup{temp};
    const auto valid=temp.getChildFile("song.mdarack"),foreign=temp.getChildFile("song.txt"),fresh=temp.getChildFile("new.mdarack");
    const char sentinel[]="existing project must survive";
    check(valid.replaceWithData(sentinel,sizeof(sentinel)),"write existing sentinel");
    juce::MemoryBlock prior;check(valid.loadFileAsData(prior),"read sentinel");
    check(!saveSelectedRackFile(*f.p,foreign),"foreign extension rejected");
    juce::MemoryBlock retained;check(valid.loadFileAsData(retained)&&retained==prior&&!foreign.exists(),"foreign path did not overwrite or create");
    check(!saveSelectedRackFile(*f.p,temp.getChildFile("song")),"extensionless path rejected");
    check(saveSelectedRackFile(*f.p,fresh),"explicit new target saved");
    const auto expected=f.state();juce::MemoryBlock actual;check(fresh.loadFileAsData(actual)&&actual==expected,"new target exact project");
    check(!saveSelectedRackFile(*f.p,valid),"unconfirmed existing target rejected");
    juce::MemoryBlock unconfirmed;
    check(valid.loadFileAsData(unconfirmed)&&unconfirmed==prior,"unconfirmed existing bytes preserved");
    check(saveSelectedRackFile(*f.p,valid,RackSaveMode::replaceConfirmed),"explicit already-confirmed target saved");
    // JUCE loadFileAsData appends to its destination MemoryBlock.
    // Use a fresh buffer, compare exact file size and independently verify
    // that the persisted bytes restore into a fresh Processor.
    juce::MemoryBlock overwritten;
    check(valid.getSize()==static_cast<juce::int64>(expected.getSize())&&
          valid.loadFileAsData(overwritten)&&overwritten==expected,"exact overwrite path");
    auto restored=std::make_unique<Processor>();
    check(restored->restoreProjectState(overwritten.getData(),int(overwritten.getSize())),"restore overwritten project");
    juce::MemoryBlock saved;
    check(restored->saveProjectState(saved)&&saved==expected,"overwrite recall roundtrip");
    const auto directoryTarget=temp.getChildFile("directory.mdarack");
    check(directoryTarget.createDirectory().wasOk(),"directory target fixture");
    check(!saveSelectedRackFile(*f.p,directoryTarget)&&directoryTarget.isDirectory(),"directory target rejected");
    const auto absentParent=temp.getChildFile("absent").getChildFile("project.mdarack");
    check(!saveSelectedRackFile(*f.p,absentParent)&&!absentParent.exists(),"missing parent rejected");
    // Actual JUCE temporary-file adapter, multiple chunks and a partial final chunk.
    const auto large=temp.getChildFile("large.mdarack");
    std::vector<std::uint8_t> payload(2*rack_file::chunkBytes+17);
    for(std::size_t i=0;i<payload.size();++i)payload[i]=static_cast<std::uint8_t>(i*31+17);
    for(unsigned pass=0;pass<2;++pass){
        if(pass)for(auto& byte:payload)byte^=0x5a;
        detail::RackFileTransaction io(large,pass?RackSaveMode::replaceConfirmed:RackSaveMode::createOnly);
        check(rack_file::replaceVerified(io,payload),"actual multi-chunk temporary transaction");
        juce::MemoryBlock readback;
        check(large.loadFileAsData(readback)&&readback.getSize()==payload.size()&&
              std::memcmp(readback.getData(),payload.data(),payload.size())==0,"actual multi-chunk persisted bytes");
    }
    // Real filesystem transaction with deterministic competing creation at
    // the verified commit boundary, not a time-sensitive thread sleep.
    const auto collision=temp.getChildFile("race.mdarack");
    struct CompetingWrite {
        detail::RackFileTransaction io;
        juce::File target;
        const juce::MemoryBlock& sentinel;
        bool created=false;
        CompetingWrite(const juce::File& p,const juce::MemoryBlock& bytes)
            :io(p,RackSaveMode::createOnly),target(p),sentinel(bytes){}
        bool openWrite(){return io.openWrite();}
        bool write(std::span<const std::uint8_t> b){return io.write(b);}
        bool finishWrite(){return io.finishWrite();}
        bool openRead(std::size_t n){return io.openRead(n);}
        bool read(std::span<std::uint8_t> b){return io.read(b);}
        bool finishRead(){return io.finishRead();}
        bool commit(){
            created=target.replaceWithData(sentinel.getData(),sentinel.getSize());
            return created&&io.commit();
        }
    };
    {
        CompetingWrite raced(collision,prior);
        check(!rack_file::replaceVerified(raced,payload)&&raced.created,"late target create conflicts");
        juce::MemoryBlock bytes;
        check(collision.loadFileAsData(bytes)&&bytes==prior,"late competing file preserved byte-for-byte");
    }
    check(saveSelectedRackFile(*f.p,collision,RackSaveMode::replaceConfirmed),"confirmed conflict retry");
    juce::MemoryBlock racedRetry;
    check(collision.loadFileAsData(racedRetry)&&racedRetry==expected,"confirmed retry exact");
    std::puts("RACK_SAVE_CREATE_CONFLICT late_create=1 preserved=1 confirmed_retry=1 PASS");
    std::vector<std::uint8_t> readback{9,8,7};
    check(detail::readSelectedRackBytes(large,payload.size(),readback)&&readback==payload,"actual bounded multi-chunk read");
    check(!detail::readSelectedRackBytes(large,payload.size()-1,readback)&&readback==payload,"actual oversize read rollback");
    auto loaded=std::make_unique<Processor>();
    check(loadSelectedRackFile(*loaded,valid,loaded->beginPresetRecall(loaded->parameterEpoch())),"load actual selected preset");
    juce::MemoryBlock loadedState;
    check(loaded->saveProjectState(loadedState)&&loadedState==expected,"loaded exact selected preset");
    const auto beforeEpoch=loaded->parameterEpoch();
    const auto corrupt=temp.getChildFile("corrupt.mdarack");
    check(corrupt.replaceWithData(sentinel,sizeof(sentinel)),"corrupt fixture");
    for(const auto& path:{corrupt,absentParent,directoryTarget}){
        check(!loadSelectedRackFile(*loaded,path,loaded->beginPresetRecall(beforeEpoch)),"invalid selected preset rejected");
        juce::MemoryBlock after;
        check(loaded->parameterEpoch()==beforeEpoch&&loaded->saveProjectState(after)&&after==loadedState,"failed selected read/recall keeps state");
    }
   #if JUCE_WINDOWS
    // Actual Windows sharing-denial regression: the pinned FileOutputStream
    // uses FILE_SHARE_READ without FILE_SHARE_DELETE. Do not write to the
    // open stream; independently check the old target and retry after close.
    const auto locked=temp.getChildFile("locked.mdarack");
    check(locked.replaceWithData(sentinel,sizeof(sentinel)),"locked target fixture");
    {
        juce::FileOutputStream holder(locked,0);
        check(holder.openedOk(),"hold existing target without delete sharing");
        check(!saveSelectedRackFile(*f.p,locked,RackSaveMode::replaceConfirmed),"reject replacement while target locked");
        juce::MemoryBlock oldBytes;
        check(locked.loadFileAsData(oldBytes)&&oldBytes==prior,"sharing denial preserves old bytes");
    }
    check(saveSelectedRackFile(*f.p,locked,RackSaveMode::replaceConfirmed),"retry after target released");
    juce::MemoryBlock retryBytes;
    check(locked.loadFileAsData(retryBytes)&&retryBytes==expected,"retry persists exact project");
    std::puts("RACK_FILE_WINDOWS_SHARING_DENIAL retained=1 retry_exact=1 PASS");
   #endif
    std::puts("CODEX_SAVE_PATH foreign=REJECT no_suffix=REJECT original_retained=1 exact_new=1 exact_overwrite=1 directory=REJECT missing_parent=REJECT multi_chunk=2 bounded_load=PASS");
}

// Render through the actual editor's graphite vector LookAndFeel. Measure visible dial coverage, not just component bounds.
// Distinct endpoint pixels and a real alpha footprint detect blank or tiny dials.
static void brandedDialRegression(){
    auto p=std::make_unique<Processor>();
    std::unique_ptr<juce::AudioProcessorEditor> editor(p->createEditorIfNeeded());
    check(editor&&editor->getComponentID()=="mda-editor-graphite","actual graphite editor");
    auto* slider=dynamic_cast<juce::Slider*>(findID(*editor,"mda-param-"+juce::String(masterIndex)));
    check(slider!=nullptr,"actual branded master slider");
    unsigned rendered=0;
    for(int side:{36,52,68,100}){
        juce::Image first,last;
        for(int frame=0;frame<128;++frame){
            juce::Image result(juce::Image::ARGB,side,side,true,juce::SoftwareImageType{});
            {
                juce::Graphics g(result);
                slider->getLookAndFeel().drawRotarySlider(g,0,0,side,side,float(frame)/127.f,
                    juce::MathConstants<float>::pi*1.25f,juce::MathConstants<float>::pi*2.75f,*slider);
            }
            int left=side,top=side,right=0,bottom=0;
            const juce::Image::BitmapData pixels(result,juce::Image::BitmapData::readOnly);
            for(int y=0;y<side;++y)for(int x=0;x<side;++x)
                if(pixels.getPixelColour(x,y).getAlpha()>8){
                    left=std::min(left,x);top=std::min(top,y);
                    right=std::max(right,x+1);bottom=std::max(bottom,y+1);
                }
            const auto visible=std::min(right-left,bottom-top);
            check(visible*100>=60*(side-4),"dial artwork uses available control surface");
            check(left>0&&top>0&&right<side&&bottom<side,"dial artwork not clipped");
            if(frame==0)first=result;
            if(frame==127)last=result;
            ++rendered;
        }
        bool different=false;
        for(int y=0;y<side&&!different;++y)for(int x=0;x<side&&!different;++x)
            different=first.getPixelAt(x,y)!=last.getPixelAt(x,y);
        check(different,"visible dial endpoints distinct");
    }
    std::printf("GUI_BRANDED_DIAL frames=%u sizes=4 visible_min=60pct distinct_endpoints=1 PASS\n",rendered);
}

// Inspect actual child component bounds, not a duplicated layout model.
static void dragReorderRegression(){
    Processor p;
    const auto epoch=p.parameterEpoch();
    check(p.add(Fx::Delay,epoch)&&p.add(Fx::Ambience,epoch)&&p.add(Fx::Delay,epoch)&&p.add(Fx::Tracker,epoch),"four effects");
    auto original=p.view();
    const auto a=original.rows[0].bank,b=original.rows[1].bank,c=original.rows[2].bank,d=original.rows[3].bank;
    const auto param=parameterIndex(a,0);
    check(p.editParameter(param,epoch,.123f),"parameter marker");
    std::unique_ptr<juce::AudioProcessorEditor> editor(p.createEditorIfNeeded());
    auto row=[&](unsigned bank){auto* grip=findID(*editor,"mda-row-"+juce::String(bank)+"-grip");check(grip!=nullptr&&grip->isVisible(),"actual drag grip exists");return grip->getParentComponent();};
    auto* source=row(a);auto* destination=row(d);
    auto* target=dynamic_cast<juce::DragAndDropTarget*>(destination);
    check(target!=nullptr,"actual drop target");
    juce::DragAndDropTarget::SourceDetails details(juce::var("mda-row-"+juce::String(a)),source,{0,0});
    check(target->isInterestedInDragSource(details),"actual drag accepted");
    target->itemDropped(details);
    auto v=p.view();
    check(v.count==4&&v.rows[0].bank==b&&v.rows[1].bank==c&&v.rows[2].bank==d&&v.rows[3].bank==a,"direct move forward");
    check(p.parameter(param).getValue()==.123f,"same automation lane");
    check(!p.moveTo(a,b,epoch,original.revision),"stale layout rejected");
    check(p.moveTo(a,b,epoch,v.revision),"direct move backward");
    v=p.view();
    check(v.rows[0].bank==a&&v.rows[1].bank==b&&v.rows[2].bank==c&&v.rows[3].bank==d,"stable order restored");
    check(!p.moveTo(a,999,epoch,v.revision),"invalid target rejected");
    check(!p.moveTo(a,b,epoch+1,v.revision),"stale epoch rejected");
    check(p.moveTo(a,a,epoch,v.revision)&&p.view().revision==v.revision,"same position no-op");
    std::printf("GUI_DRAG_REORDER direct_forward_backward=2 stale_revision_epoch=2 identity=PASS\n");
}
static void layoutRegression(){
    dragReorderRegression();
    brandedDialRegression();
    unsigned buttons=0,fields=0,labels=0,scenes=0;
    for(const auto& effect:effects){
        auto p=std::make_unique<Processor>();
        check(p->add(effect.type,p->parameterEpoch()),"layout add");
        std::unique_ptr<juce::AudioProcessorEditor> editor(p->createEditorIfNeeded());
        check(bool(editor),"layout actual editor");
        check(editor->getComponentID()=="mda-editor-graphite","graphite vector dial editor");
        check(findID(*editor,"mda-canvas-branded")!=nullptr,"embedded master logo parsed");
        editor->setVisible(true);
        const auto bank=p->view().rows[0].bank;
        auto group=[&](juce::String prefix,std::initializer_list<const char*> names,int width,int height){
            juce::Rectangle<int> prior{};
            for(auto name:names){
                auto* b=dynamic_cast<juce::TextButton*>(findID(*editor,prefix+name));
                check(b&&b->isVisible(),"actual rectangular button");
                auto r=b->getBounds();
                check(r.getWidth()==width&&r.getHeight()==height,"equal button dimensions");
                if(!prior.isEmpty())check(r.getY()==prior.getY()&&r.getX()-prior.getRight()==6,"equal button gap and baseline");
                prior=r;++buttons;
            }
        };
        group("mda-header-",{"load","save","output","bypass"},104,28);
        group("mda-row-"+juce::String(bank)+"-",{"preset","bypass","remove"},104,28);
        const auto prefix="mda-row-"+juce::String(bank)+"-";
        auto* title=findID(*editor,prefix+"title");
        auto* preset=dynamic_cast<juce::TextButton*>(findID(*editor,prefix+"preset"));
        auto* grip=dynamic_cast<juce::TextButton*>(findID(*editor,prefix+"grip"));
        check(grip&&grip->isVisible()&&grip->isEnabled()&&grip->getWidth()==22&&grip->getHeight()==28&&grip->getX()==12&&title&&grip->getRight()+6==title->getX()&&grip->getY()==title->getY(),"visible left-hand EMU-style grip");
        const auto gripImage=grip->createComponentSnapshot(grip->getLocalBounds(),true,1.f);
        check(gripImage.isValid(),"actual grip render");
        const auto centre=grip->getLocalBounds().getCentre();
        for(int yy=-1;yy<=1;++yy)for(int xx=0;xx<2;++xx){
            auto dot=gripImage.getPixelAt(centre.x-3+xx*5,centre.y+yy*5);
            check(dot.getRed()>110&&dot.getGreen()>110&&dot.getBlue()>110,"six individually visible grip dots");
        }
        ++buttons;
        check(title&&preset&&title->getBounds().getRight()+6==preset->getX()
            &&preset->isEnabled()==(effect_preset::count(effect.type)>0),"preset and row title/action separation");
        check(!findID(*editor,prefix+"up")&&!findID(*editor,prefix+"down"),"no stepwise reorder buttons");
        check(dynamic_cast<juce::DragAndDropTarget*>(title->getParentComponent())!=nullptr,"row is a drop target");
        check(title->getParentComponent()->getWidth()==880,"header and module outer widths match");
        auto* add=findID(*editor,"mda-add-effect");
        check(add&&add->getWidth()==104&&add->getHeight()==28,"add action same dimensions");
        auto* globalBypass=findID(*editor,"mda-header-bypass");
        check(globalBypass&&add->getParentComponent()==globalBypass->getParentComponent()&&
              add->getY()==globalBypass->getY()&&add->getX()-globalBypass->getRight()==6,
              "add action fixed in header independent of scroll");
        std::vector<juce::Rectangle<int>> rowCells;
        juce::Rectangle<int> masterBounds,trimBounds;
        auto field=[&](unsigned index){
            auto* slider=dynamic_cast<juce::Slider*>(findID(*editor,"mda-param-"+juce::String(index)));
            check(slider!=nullptr,"actual slider");
            auto* label=findChild<juce::Label>(*slider);
            check(label&&label->getWidth()==64&&label->getHeight()==18,"equal actual value field dimensions");
            check(slider->findColour(juce::Slider::textBoxBackgroundColourId)==juce::Colour(0xff17191c),"equal field background");
            check(slider->findColour(juce::Slider::textBoxOutlineColourId)==juce::Colour(0xff54585e),"equal field outline");
            auto* caption=dynamic_cast<juce::Label*>(findID(*editor,"mda-label-"+juce::String(index)));
            check(caption&&caption->getParentComponent()==slider->getParentComponent(),"matching parameter caption");
            const auto c=caption->getBounds(),s=slider->getBounds();
            check(c.getWidth()==90&&c.getHeight()==18&&s.getWidth()==84&&s.getHeight()==68,"equal caption and control geometry");
            check(c.getCentreX()==s.getCentreX()&&c.getBottom()==s.getY(),"caption centered on control");
            const auto combined=c.getUnion(s);
            check(slider->getParentComponent()->getLocalBounds().contains(combined),"control not clipped by parent");
            check(slider->getLocalBounds().contains(label->getBounds()),"value field not clipped");
            if(index==masterIndex)masterBounds=combined;
            else if(index==trimIndex)trimBounds=combined;
            else {
                const auto k=rowCells.size();
                check(c.getX()==12+int(k%9)*94&&c.getY()==42+int(k/9)*90,"fixed row grid");
                for(auto prior:rowCells)check(!combined.intersects(prior),"no overlapping control cells");
                check(c.getY()>title->getBottom(),"no header overlap");
                rowCells.push_back(combined);
            }
            ++fields;++labels;
        };
        field(masterIndex);field(trimIndex);
        check(masterBounds.getY()==trimBounds.getY()&&masterBounds.getX()-trimBounds.getX()==100,
              "global controls aligned");
        for(unsigned k=0;k<effect.parameters.size()&&!effect.parameters[k].empty();++k)field(parameterIndex(bank,k));
        ++scenes;
    }
    check(scenes==35&&buttons==280&&fields==281&&labels==281,"complete layout inventory");
    std::printf("GUI_GRIP visible=35 six_dots=210 PASS\n");
    std::printf("GUI_LAYOUT scenes=%u buttons=%u fields=%u aligned_labels=%u PASS\n",scenes,buttons,fields,labels);
}

// Source-built production editor snapshot; not a host desktop screenshot.
static void captureEditor(const juce::File& dir){
    check(dir.createDirectory().wasOk(),"create screenshot directory");
    auto capture=[&](const char* name,std::initializer_list<Fx> types){
        auto p=std::make_unique<Processor>();
        for(auto type:types)
            check(p->add(type,p->parameterEpoch()),"add screenshot fixture");
        std::unique_ptr<juce::AudioProcessorEditor> editor(p->createEditorIfNeeded());
        check(bool(editor),"create actual production editor");
        check(editor->getComponentID()=="mda-editor-graphite"&&findID(*editor,"mda-canvas-branded"),
              "snapshot requires embedded logo and graphite design");
        editor->setVisible(true);
        const auto bounds=editor->getLocalBounds();
        check(bounds.getWidth()>0&&bounds.getHeight()>0,"valid editor size");
        const auto image=editor->createComponentSnapshot(bounds,true,1.f);
        check(image.isValid()&&image.getWidth()==bounds.getWidth()&&image.getHeight()==bounds.getHeight(),"valid snapshot");
        // A uniform image is not useful evidence.
        bool varied=false;const auto first=image.getPixelAt(0,0);
        for(int y=0;y<image.getHeight()&&!varied;y+=8)
            for(int x=0;x<image.getWidth();x+=8)
                if(image.getPixelAt(x,y)!=first){varied=true;break;}
        check(varied,"snapshot not blank");
        const auto file=dir.getChildFile(name);
        check(!file.exists(),"new snapshot path");
        {
            auto out=file.createOutputStream();check(out&&out->openedOk(),"open PNG");
            juce::PNGImageFormat png;
            check(png.writeImageToStream(image,*out),"encode PNG");
            out->flush();check(out->getStatus().wasOk(),"flush PNG");
        }
        const auto read=juce::ImageFileFormat::loadFrom(file);
        check(read.isValid()&&read.getWidth()==image.getWidth()&&read.getHeight()==image.getHeight(),"PNG readback");
        std::printf("EDITOR_SNAPSHOT %s %dx%d\\n",name,image.getWidth(),image.getHeight());
    };
    capture("MDA-RetroRack-empty.png",{});
    capture("MDA-RetroRack-three-effects.png",{Fx::Overdrive,Fx::RoundPan,Fx::Delay});
    capture("MDA-RetroRack-dense-and-meter.png",{Fx::Vocoder,Fx::SpecMeter});
}

// Hold the actual JUCE parameter listener lock via a gesture callback.
// The audio worker must finish while that lock is still occupied, not
// merely complete after the gesture releases it. Always release and join
// both workers before inspecting the result, including the failing case.
static void hostQueueListenerContention(){
    struct HeldGesture final : juce::AudioProcessorParameter::Listener {
        std::promise<void> entered;
        std::shared_future<void> release;
        std::atomic<unsigned> begins{},ends{},changes{};
        explicit HeldGesture(std::shared_future<void> r):release(std::move(r)){}
        void parameterValueChanged(int,float)override{++changes;}
        void parameterGestureChanged(int,bool start)override{
            if(start){++begins;entered.set_value();release.wait();}
            else ++ends;
        }
    };
    unsigned scenes=0,words=0;
    for(unsigned lane:{masterIndex,bypassIndex,parameterIndex(0,2),parameterIndex(31,12),trimIndex})
        for(int frames:{0,64}){
            const auto target=lane==bypassIndex?1.f:.25f;
            auto create=[]{
                auto p=std::make_unique<Processor>();
                check(p->add(Fx::Overdrive,p->parameterEpoch()),"contention fixture effect");
                p->prepareToPlay(44100.,64);
                check(p->readyForAudio(),"contention fixture prepared");return p;
            };
            auto reference=create(),actual=create();
            juce::AudioBuffer<float> expected(2,64),measured(2,64);
            for(int i=0;i<64;++i){
                expected.setSample(0,i,float(i+1)*.001f);
                expected.setSample(1,i,-float(i+1)*.002f);
            }
            measured.makeCopyOf(expected);
            auto run=[&](Processor& p,juce::AudioBuffer<float>& buffer){
                automation::Point point{frames?frames-1:0,double(target)};
                automation::QueueReader reader{&point,[](void* object,int i,automation::Point& value)noexcept{
                    if(i!=0)return false;value=*static_cast<automation::Point*>(object);return true;
                }};
                Processor::HostBlock block(p,frames);
                return bool(block)&&block.addQueue(lane,reader,1)&&block.run(frames?&buffer:nullptr);
            };
            check(run(*reference,expected),"uncontended queue control");
            auto& param=actual->parameter(lane);
            check(param.getValue()!=target,"contention fixture changes endpoint");
            std::promise<void> release;
            HeldGesture listener(release.get_future().share());
            auto entered=listener.entered.get_future();
            param.addListener(&listener);
            auto gesture=std::async(std::launch::async,[&]{param.beginChangeGesture();param.endChangeGesture();});
            struct Unblock {
                std::promise<void>& promise;bool done{};
                void now(){if(!done){done=true;promise.set_value();}}
                ~Unblock(){now();}
            } unblock{release};
            if(entered.wait_for(std::chrono::seconds(3))!=std::future_status::ready){
                unblock.now();gesture.get();param.removeListener(&listener);
                check(false,"gesture did not acquire listener lock");
            }
            auto audio=std::async(std::launch::async,[&]{return run(*actual,measured);});
            const bool beforeRelease=audio.wait_for(std::chrono::seconds(3))==std::future_status::ready;
            unblock.now();
            const bool result=audio.get();gesture.get();
            const auto inboundChanges=listener.changes.load();
            const auto finalValue=param.getValue();
            const auto editedValue=lane==bypassIndex?0.f:.75f;
            const bool edited=actual->editParameter(lane,actual->parameterEpoch(),editedValue);
            param.removeListener(&listener);
            check(beforeRelease&&result,"host queue waited on held JUCE listener lock");
            check(listener.begins==1&&listener.ends==1&&inboundChanges==0,"gesture balanced and no inbound echo");
            check(finalValue==target&&edited&&param.getValue()==editedValue&&listener.changes==1,"endpoint and subsequent GUI notification");
            for(int i=0;i<64;++i)for(int ch=0;ch<2;++ch){
                check(std::bit_cast<std::uint32_t>(measured.getSample(ch,i))==
                      std::bit_cast<std::uint32_t>(expected.getSample(ch,i)),"contended queue exact PCM");
                ++words;
            }
            actual->releaseResources();reference->releaseResources();++scenes;
        }
    check(scenes==10&&words==1280,"listener test completeness");
    std::printf("HOST_QUEUE_LISTENER_LOCK scenes=%u exact_words=%u blocked=0 GUI_notifications=10 PASS\n",scenes,words);
}

static void presetRegression(){
    Processor p;
    const auto epoch=p.parameterEpoch();
    check(p.add(Fx::Vocoder,epoch)&&p.add(Fx::Vocoder,epoch)&&p.add(Fx::Looplex,epoch),"preset fixture");
    auto rows=p.view().rows;
    const auto a=rows[0].bank,b=rows[1].bank,loop=rows[2].bank;
    effect_preset::Values original{},other{},current{};
    check(p.captureEffectPreset(Fx::Vocoder,a,epoch,original)&&p.captureEffectPreset(Fx::Vocoder,b,epoch,other),"coherent captures");
    const auto& factory=effect_preset::factory[17];
    check(factory.type==Fx::Vocoder&&p.applyEffectPreset(factory.type,a,epoch,factory.values),"factory preset apply");
    check(p.captureEffectPreset(factory.type,a,epoch,current)&&current==factory.values,"exact original values");
    check(p.captureEffectPreset(factory.type,b,epoch,current)&&current==other,"other instance unchanged");
    check(!p.applyEffectPreset(Fx::Detune,a,epoch,factory.values)&&!p.applyEffectPreset(factory.type,a,epoch+1,factory.values),"wrong type and epoch refused");
    auto invalid=factory.values;invalid[0]=std::numeric_limits<float>::quiet_NaN();
    check(!p.applyEffectPreset(factory.type,a,epoch,invalid),"invalid value refused");
    check(p.captureEffectPreset(factory.type,a,epoch,current)&&current==factory.values,"invalid inputs changed nothing");
    auto loopValues=rows[2].defaults;
    loopValues[1]=1.f;loopValues[2]=1.f;
    auto resetBefore=p.parameter(parameterIndex(loop,1)).getValue(),recordBefore=p.parameter(parameterIndex(loop,2)).getValue();
    check(p.applyEffectPreset(Fx::Looplex,loop,epoch,loopValues),"loop parameter preset");
    check(p.parameter(parameterIndex(loop,1)).getValue()==resetBefore&&p.parameter(parameterIndex(loop,2)).getValue()==recordBefore,"record and reset not triggered");
    auto dir=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("mda-effect-preset","",false);
    check(dir.createDirectory().wasOk(),"preset test directory");
    const auto path=dir.getChildFile("test.mdafx");
    const auto bytes=effect_preset::encode(factory.type,factory.values);
    {
        detail::RackFileTransaction io(path,RackSaveMode::createOnly);
        check(rack_file::replaceVerified(io,std::span<const std::uint8_t>(bytes)),"verified effect preset save");
    }
    {
        detail::RackFileTransaction io(path,RackSaveMode::createOnly);
        auto different=effect_preset::encode(factory.type,original);
        check(!rack_file::replaceVerified(io,std::span<const std::uint8_t>(different)),"no silent overwrite");
    }
    std::vector<std::uint8_t> disk;
    check(detail::readSelectedRackBytes(path,60,disk)&&disk==bytes&&effect_preset::decode(factory.type,disk,current),"exact persisted preset");
    check(p.applyEffectPreset(factory.type,a,epoch,original)&&p.applyEffectPreset(factory.type,b,epoch,current),"cross instance user preset");
    check(p.captureEffectPreset(factory.type,a,epoch,current)&&current==original,"default restore");
    check(p.captureEffectPreset(factory.type,b,epoch,current)&&current==factory.values,"user recall");
    check(p.remove(a,epoch)&&!p.applyEffectPreset(factory.type,a,epoch,original),"removed effect rejected");
    dir.deleteRecursively();
    std::puts("EFFECT_PRESET_NATIVE exact values, isolation, default, type/epoch validation, recording guards, atomic file and removed row PASS");
}

int main(int argc,char** argv){
    juce::ScopedJuceInitialiser_GUI gui;
    if(argc==2&&std::string_view(argv[1])=="effect-presets"){
        try{presetRegression();return 0;}catch(const std::exception& e){std::fprintf(stderr,"EFFECT_PRESET_NATIVE_FAIL %s\n",e.what());return 1;}
    }
    if(argc==2&&std::string_view(argv[1])=="layout"){
        try{layoutRegression();return 0;}catch(const std::exception& e){std::fprintf(stderr,"GUI_LAYOUT_FAIL %s\n",e.what());return 1;}
    }
    if(argc==3&&std::string_view(argv[1])=="snapshot"){
        try{captureEditor(juce::File::getCurrentWorkingDirectory().getChildFile(juce::String::fromUTF8(argv[2])));return 0;}
        catch(const std::exception& e){std::fprintf(stderr,"EDITOR_SNAPSHOT_FAIL %s\n",e.what());return 1;}
    }
    if(argc==2&&std::string_view(argv[1])=="save-path"){
        try{savePathRegression();return 0;}catch(const std::exception& e){std::fprintf(stderr,"SAVE_PATH_FAIL %s\n",e.what());return 1;}
    }
    if(argc==2&&std::string_view(argv[1])=="meter-882"){
        try{meterPublication(true);return 0;}catch(const std::exception& e){std::fprintf(stderr,"METER_882_FAIL %s\n",e.what());return 1;}
    }
    if(argc==2&&std::string_view(argv[1])=="resource"){
        try{resourceCoverage();return 0;}catch(const std::exception& e){std::fprintf(stderr,"RESOURCE_COVERAGE_FAIL %s\n",e.what());return 1;}
    }
    if(argc==2&&std::string_view(argv[1])=="coverage"){
        unsigned failed=0;
        for(auto test:{controlMapping,+[]{meterPublication();},hostQueueListenerContention})try{test();}catch(const std::exception& e){++failed;std::fprintf(stderr,"GUI_COVERAGE_FAIL %s\n",e.what());}
        return failed?1:0;
    }
    if(argc!=1){std::fprintf(stderr,"unknown GUI test mode\n");return 2;}
    Counts counts;unsigned harnessErrors=0;
    auto run=[&](auto fn){try{fn(counts);}catch(const std::exception& e){++harnessErrors;std::fprintf(stderr,"GUI_AUDIT_HARNESS_ERROR %s\n",e.what());}};
    run(resetTests);run(textTests);run(recallOrderTests);run(labelTests);
    std::printf("GUI_AUDIT_RESULT reproduced=%u no_defect=%u controls=%u harness_errors=%u\n",counts.reproduced,counts.preserved,counts.controls,harnessErrors);
    return counts.reproduced||harnessErrors||counts.reproduced+counts.preserved!=18||counts.controls!=10?1:0;
}
