#include "Editor.hpp"
#include <BinaryData.h>
#if RETRO_EXTERNAL_BACKEND
#include "BridgeProvider.hpp"
#endif
#include <map>
namespace retrorack::plugin {
namespace {const auto bg=juce::Colour(0xff17191c), panel=juce::Colour(0xff292d31), edge=juce::Colour(0xff454b50), text=juce::Colour(0xffd5d9db), accent=juce::Colour(0xffce5143);}
class Editor::KnobLook final:public juce::LookAndFeel_V4 {
public:
    KnobLook(){setColour(juce::Slider::textBoxTextColourId,text);setColour(juce::Slider::textBoxBackgroundColourId,bg);setColour(juce::Slider::textBoxOutlineColourId,edge);setColour(juce::TextButton::buttonColourId,panel);setColour(juce::TextButton::buttonOnColourId,accent);setColour(juce::TextButton::textColourOffId,text);setColour(juce::ComboBox::backgroundColourId,bg);setColour(juce::ComboBox::outlineColourId,edge);setColour(juce::ComboBox::textColourId,text);}
    void drawRotarySlider(juce::Graphics& g,int x,int y,int w,int h,float pos,float start,float end,juce::Slider&) override{
        auto r=juce::Rectangle<float>(static_cast<float>(x),static_cast<float>(y),static_cast<float>(w),static_cast<float>(h)).reduced(5);float d=std::min(r.getWidth(),r.getHeight());r=r.withSizeKeepingCentre(d,d);const auto c=r.getCentre();const auto rad=d*.5f;
        g.setColour(bg);g.fillEllipse(r);g.setGradientFill(juce::ColourGradient(juce::Colour(0xff62676a),r.getX(),r.getY(),juce::Colour(0xff202326),r.getRight(),r.getBottom(),false));g.fillEllipse(r.reduced(3));g.setColour(edge);g.drawEllipse(r.reduced(2),1);
        juce::Path arc;arc.addCentredArc(c.x,c.y,rad-1,rad-1,0,start,start+(end-start)*pos,true);g.setColour(accent);g.strokePath(arc,juce::PathStrokeType(2));
        const float angle=start+(end-start)*pos;g.setColour(text);g.drawLine(c.x+std::sin(angle)*rad*.45f,c.y-std::cos(angle)*rad*.45f,c.x+std::sin(angle)*rad*.75f,c.y-std::cos(angle)*rad*.75f,2);
    }
};
class Editor::Row final:public juce::Component,public juce::DragAndDropTarget {
    Editor& editor_;Processor& proc_;ModuleState state_;const EffectDescription& desc_;
    juce::TextButton handle_{"::"},collapse_{"-"},bypass_{"Bypass"},remove_{"X"};juce::ComboBox preset_;
    struct Control {std::uint32_t key;const ParameterDescription* desc;std::unique_ptr<juce::Label> label;std::unique_ptr<juce::Slider> slider;std::unique_ptr<juce::ComboBox> choice;std::unique_ptr<juce::TextButton> trigger;};
    std::vector<Control> controls_;
    struct Handle final:juce::MouseListener {Row& row;explicit Handle(Row& r):row(r){}void mouseDrag(const juce::MouseEvent& e) override {if(e.getDistanceFromDragStart()>4&&!row.editor_.isDragAndDropActive())row.editor_.startDragging(juce::String(static_cast<juce::int64>(row.state_.id)),&row);}} drag_{*this};
public:
    Row(Editor& ed,Processor& proc,const ModuleState& m,const EffectDescription& desc):editor_(ed),proc_(proc),state_(m),desc_(desc){
        for(auto* b:{&handle_,&collapse_,&bypass_,&remove_})addAndMakeVisible(*b);
        handle_.addMouseListener(&drag_,false);
        collapse_.onClick=[this]{proc_.edit([&](HostRuntime& h){return h.collapse(state_.id,!state_.collapsed);});};
        bypass_.onClick=[this]{proc_.edit([&](HostRuntime& h){return h.bypass(state_.id,!state_.bypass);});};
        remove_.onClick=[this]{proc_.edit([&](HostRuntime& h){return h.remove(state_.id);});};
        addAndMakeVisible(preset_);preset_.setTextWhenNothingSelected("Factory Preset");for(std::size_t i=0;i<desc_.presets.size();++i)preset_.addItem(juce::String::fromUTF8(desc_.presets[i].name.c_str()),static_cast<int>(i+1));preset_.setEnabled(!desc_.presets.empty());preset_.onChange=[this]{auto id=preset_.getSelectedId();if(id>0)proc_.edit([&](HostRuntime& h){return h.preset(state_.id,static_cast<std::size_t>(id-1));});};
        for(const auto& p:desc_.parameters){
            Control c{};c.key=p.domain.key;c.desc=&p;c.label=std::make_unique<juce::Label>();c.label->setText(juce::String::fromUTF8(p.name.c_str()),juce::dontSendNotification);c.label->setJustificationType(juce::Justification::centred);c.label->setColour(juce::Label::textColourId,text);addAndMakeVisible(*c.label);const auto key=c.key;
            if(p.domain.kind==ParameterKind::trigger){c.trigger=std::make_unique<juce::TextButton>("Sync");c.trigger->onClick=[this,key]{proc_.edit([&](HostRuntime& h){return h.trigger(state_.id,key);});};addAndMakeVisible(*c.trigger);}
            else if(p.domain.kind==ParameterKind::choice){c.choice=std::make_unique<juce::ComboBox>();for(std::uint32_t i=0;i<p.domain.choices;++i)c.choice->addItem(i<p.choices.size()?juce::String::fromUTF8(p.choices[i].c_str()):juce::String(static_cast<int>(i)),static_cast<int>(i+1));auto* box=c.choice.get();box->onChange=[this,key,box]{if(box->getSelectedId()>0)proc_.edit([&](HostRuntime& h){return h.parameter(state_.id,key,static_cast<float>(box->getSelectedId()-1));});};addAndMakeVisible(*box);}
            else{c.slider=std::make_unique<juce::Slider>();auto* s=c.slider.get();s->setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);s->setTextBoxStyle(juce::Slider::TextBoxBelow,false,78,20);s->setRange(p.domain.minimum,p.domain.maximum,0);s->setNumDecimalPlacesToDisplay(3);s->setTextValueSuffix(p.unit.empty()?juce::String{}:" "+juce::String::fromUTF8(p.unit.c_str()));s->setDoubleClickReturnValue(true,p.domain.initial);s->onValueChange=[this,key,s]{proc_.edit([&](HostRuntime& h){return h.parameter(state_.id,key,static_cast<float>(s->getValue()));});};addAndMakeVisible(*s);}
            controls_.push_back(std::move(c));
        }
        sync(m);
    }
    ~Row() override {handle_.removeMouseListener(&drag_);}
    std::uint64_t id()const{return state_.id;}
    int wantedHeight(int w)const {const int columns=std::max(1,(w-20)/106);return state_.collapsed?43:48+static_cast<int>((controls_.size()+static_cast<std::size_t>(columns)-1)/static_cast<std::size_t>(columns))*100;}
    void sync(const ModuleState& m){
        state_=m;collapse_.setButtonText(m.collapsed?"+":"-");bypass_.setToggleState(m.bypass,juce::dontSendNotification);
        int matched=0;for(std::size_t i=0;i<desc_.presets.size();++i)if(desc_.presets[i].values==m.parameters){matched=static_cast<int>(i+1);break;}
        preset_.setTextWhenNothingSelected(desc_.presets.empty()?"No Factory Presets":"Custom / Factory Preset");preset_.setSelectedId(matched,juce::dontSendNotification);
        for(auto& c:controls_){c.label->setVisible(!m.collapsed);if(c.slider)c.slider->setVisible(!m.collapsed);if(c.choice)c.choice->setVisible(!m.collapsed);if(c.trigger)c.trigger->setVisible(!m.collapsed);for(const auto& v:m.parameters)if(v.key==c.key){if(c.slider&&!c.slider->isMouseButtonDown())c.slider->setValue(v.value,juce::dontSendNotification);if(c.choice)c.choice->setSelectedId(static_cast<int>(v.value)+1,juce::dontSendNotification);}}repaint();
    }
    void paint(juce::Graphics& g)override{auto r=getLocalBounds().toFloat().reduced(1);g.setColour(panel);g.fillRoundedRectangle(r,4);g.setColour(edge);g.drawRoundedRectangle(r,4,1);g.setColour(text);g.setFont(juce::FontOptions(15.f,juce::Font::bold));g.drawFittedText(juce::String::fromUTF8(desc_.name.c_str()),juce::Rectangle<int>(40,4,std::max(1,getWidth()-345),34),juce::Justification::centredLeft,1);g.setColour(state_.bypass?edge:accent);g.fillEllipse(30,18,5,5);}
    void resized()override{auto head=getLocalBounds().removeFromTop(42).reduced(5);handle_.setBounds(head.removeFromLeft(22));remove_.setBounds(head.removeFromRight(32));head.removeFromRight(4);collapse_.setBounds(head.removeFromRight(32));head.removeFromRight(4);bypass_.setBounds(head.removeFromRight(76));head.removeFromRight(4);preset_.setBounds(head.removeFromRight(174));if(state_.collapsed)return;const int columns=std::max(1,(getWidth()-20)/106);const int cell=(getWidth()-20)/columns;for(std::size_t i=0;i<controls_.size();++i){auto& c=controls_[i];auto area=juce::Rectangle<int>(10+static_cast<int>(i%static_cast<std::size_t>(columns))*cell,44+static_cast<int>(i/static_cast<std::size_t>(columns))*100,cell,98).reduced(3);c.label->setBounds(area.removeFromTop(20));if(c.slider)c.slider->setBounds(area);if(c.choice)c.choice->setBounds(area.withSizeKeepingCentre(std::max(1,area.getWidth()-4),25));if(c.trigger)c.trigger->setBounds(area.withSizeKeepingCentre(72,25));}}
    bool isInterestedInDragSource(const SourceDetails& d)override{return d.description.toString().getLargeIntValue()>0;}
    void itemDropped(const SourceDetails& d)override{const auto id=static_cast<std::uint64_t>(d.description.toString().getLargeIntValue());for(std::size_t i=0;i<editor_.rows_.size();++i)if(editor_.rows_[i].get()==this){proc_.edit([&](HostRuntime& h){return h.reorder(id,i);});break;}}
};
Editor::Editor(Processor& p):AudioProcessorEditor(p),proc_(p),look_(std::make_unique<KnobLook>()){
    setLookAndFeel(look_.get());
#if RETRO_EXTERNAL_BACKEND
    try {const auto path=resourceDirectory()/L"125A_Logo_Master_FINAL.svg";juce::File file(juce::String(path.c_str()));if(file.existsAsFile()&&file.getSize()==30602)logo_=juce::Drawable::createFromSVGFile(file);}catch(...){}
#else
    logo_=juce::Drawable::createFromImageData(BinaryData::RetroRackLogo_svg,BinaryData::RetroRackLogo_svgSize);
#endif
    addAndMakeVisible(viewport_);viewport_.setViewedComponent(&list_,false);viewport_.setScrollBarsShown(true,false);list_.addAndMakeVisible(add_);add_.onClick=[this]{addMenu();};addAndMakeVisible(save_);addAndMakeVisible(load_);save_.onClick=[this]{chooseFile(true);};load_.onClick=[this]{chooseFile(false);};
    addAndMakeVisible(master_);master_.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);master_.setTextBoxStyle(juce::Slider::TextBoxBelow,false,66,20);master_.setTextValueSuffix("%");master_.setDoubleClickReturnValue(true,100);masterAttachment_=std::make_unique<juce::SliderParameterAttachment>(proc_.masterParameter(),master_);
    addAndMakeVisible(status_);status_.setColour(juce::Label::textColourId,text);status_.setJustificationType(juce::Justification::centredLeft);
    const auto w=proc_.width.load(),h=proc_.height.load();setResizable(true,true);setResizeLimits(740,320,1400,1100);setSize(w,h);timerCallback();startTimerHz(20);
}
Editor::~Editor(){stopTimer();chooser_.reset();masterAttachment_.reset();rows_.clear();viewport_.setViewedComponent(nullptr,false);setLookAndFeel(nullptr);}
void Editor::paint(juce::Graphics& g){g.fillAll(bg);g.setColour(panel);g.fillRect(0,0,getWidth(),83);g.setColour(edge);g.drawHorizontalLine(83,0,static_cast<float>(getWidth()));if(logo_)logo_->drawWithin(g,juce::Rectangle<float>(10,8,105,63),juce::RectanglePlacement::centred,1);g.setColour(text);g.setFont(juce::FontOptions(25.f,juce::Font::bold));g.drawText("RETRORACK",126,10,220,32,juce::Justification::centredLeft);g.setFont(juce::FontOptions(12.f));
#if RETRO_SYNTHETIC_BACKEND
    g.drawText("SYNTHETIC TEST ONLY",127,43,220,20,juce::Justification::centredLeft);
#else
    g.drawText("Original E-MU effects",127,43,220,20,juce::Justification::centredLeft);
#endif
    g.drawText("MASTER MIX",getWidth()-116,3,106,16,juce::Justification::centred);}
void Editor::resized(){proc_.width.store(getWidth());proc_.height.store(getHeight());master_.setBounds(getWidth()-110,18,100,63);save_.setBounds(getWidth()-344,29,106,29);load_.setBounds(getWidth()-230,29,106,29);status_.setBounds(9,getHeight()-26,getWidth()-18,24);viewport_.setBounds(7,90,getWidth()-14,getHeight()-120);layoutRows();}
void Editor::layoutRows(){int y=0;const int w=std::max(1,viewport_.getWidth()-viewport_.getScrollBarThickness()-2);for(auto& row:rows_){int h=row->wantedHeight(w);row->setBounds(0,y,w,h);y+=h+5;}add_.setBounds(0,y,w,33);list_.setSize(w,y+38);}
void Editor::rebuild(const RackState& s){rows_.clear();for(auto& m:s.modules)if(const auto* d=proc_.description(m)){auto row=std::make_unique<Row>(*this,proc_,m,*d);list_.addAndMakeVisible(*row);rows_.push_back(std::move(row));}layoutRows();}
void Editor::timerCallback(){RackState s;juce::String msg;if(!proc_.snapshot(s,msg))return;bool topology=s.modules.size()!=visible_.modules.size();if(!topology)for(std::size_t i=0;i<s.modules.size();++i)if(s.modules[i].id!=visible_.modules[i].id||s.modules[i].type!=visible_.modules[i].type||s.modules[i].imageHash!=visible_.modules[i].imageHash){topology=true;break;}if(topology)rebuild(s);else{bool layout=false;for(std::size_t i=0;i<rows_.size();++i){layout|=s.modules[i].collapsed!=visible_.modules[i].collapsed;rows_[i]->sync(s.modules[i]);}if(layout)layoutRows();}status_.setText(msg.isEmpty()?juce::String(static_cast<int>(s.modules.size()))+" active modules":msg,juce::dontSendNotification);visible_=std::move(s);}
void Editor::addMenu(){juce::PopupMenu menu;std::map<std::string,juce::PopupMenu> categories;for(std::size_t i=0;i<proc_.effects().size();++i){const auto& e=proc_.effects()[i];categories[e.category].addItem(static_cast<int>(i+1),juce::String::fromUTF8(e.name.c_str()));}for(auto& [name,sub]:categories)menu.addSubMenu(juce::String::fromUTF8(name.c_str()),sub);menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&add_),[safe=juce::Component::SafePointer<Editor>(this)](int id){if(safe&&id>0)safe->proc_.edit([&](HostRuntime& h){return h.append(static_cast<std::size_t>(id-1));});});}
void Editor::chooseFile(bool saving){chooser_=std::make_unique<juce::FileChooser>(saving?"Save RetroRack chain":"Open RetroRack chain",juce::File{},"*.rrchain");chooser_->launchAsync(saving?(juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::canSelectFiles|juce::FileBrowserComponent::warnAboutOverwriting):(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles),[safe=juce::Component::SafePointer<Editor>(this),saving](const juce::FileChooser& f){if(!safe)return;auto file=f.getResult();if(file==juce::File{})return;juce::MemoryBlock data;if(saving){file=file.withFileExtension("rrchain");if(!safe->proc_.chainSave(data)||!file.replaceWithData(data.getData(),data.getSize()))juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,"RetroRack","Chain could not be saved.");}else if(file.getSize()<=0||file.getSize()>65536||!file.loadFileAsData(data)||!safe->proc_.chainLoad(data.getData(),data.getSize()))juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,"RetroRack","Chain could not be loaded. Previous state retained.");});}
}
