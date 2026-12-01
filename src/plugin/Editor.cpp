#include "Editor.hpp"
#include "GuiPresentation.hpp"
#include <BinaryData.h>
#if RETRO_EXTERNAL_BACKEND
#include "BridgeProvider.hpp"
#endif
#include <map>
namespace retrorack::plugin {
namespace {const auto bg=juce::Colour(0xff17191c), panel=juce::Colour(0xff292d31), edge=juce::Colour(0xff454b50), text=juce::Colour(0xffe6e9eb), accent=juce::Colour(0xffce5143);
const auto fieldBg=juce::Colour(0xff111315);
// Set the value-box colours on the slider before JUCE creates its label.
// Labels can be created before the row inherits its parent look-and-feel.
void styleValueSlider(juce::Slider& s){
    s.setColour(juce::Slider::textBoxBackgroundColourId,fieldBg);
    s.setColour(juce::Slider::textBoxOutlineColourId,edge);
    s.setColour(juce::Slider::textBoxTextColourId,text);
}
// Fine machined-metal grooves, not a photographic or fabric pattern.
// Cached opaque tiles in logical canvas coordinates; no per-repaint pixel
// generation or resource I/O. Fixed pitch follows the existing GUI zoom.
juce::Image metalTile(juce::Colour base){
    constexpr int pitch=12;
    constexpr int profile[pitch]={-5,-3,-2,-1,0,1,2,3,5,7,0,-6};
    juce::Image tile(juce::Image::RGB,pitch,pitch,false);
    for(int y=0;y<pitch;++y)for(int x=0;x<pitch;++x){
        const int d=profile[(x+y)%pitch];
        const auto channel=[d](int c){return static_cast<juce::uint8>(juce::jlimit(0,255,c+d));};
        tile.setPixelAt(x,y,juce::Colour(channel(base.getRed()),channel(base.getGreen()),channel(base.getBlue())));
    }
    return tile;
}
const juce::Image& metalSurface(bool faceplate){
    static const auto body=metalTile(juce::Colour(0xff17191c));
    static const auto face=metalTile(juce::Colour(0xff242629));
    return faceplate?face:body;
}
void metalFill(juce::Graphics& g,bool faceplate){
    g.setTiledImageFill(metalSurface(faceplate),0,0,1.f);
}
juce::String formatted(double v,std::string_view unit,bool fixed=false){return juce::String::fromUTF8(presentation::formatValue(v,unit,fixed).c_str());}
}
class Editor::KnobLook final:public juce::LookAndFeel_V4 {
public:
    KnobLook(){setColour(juce::Slider::textBoxTextColourId,text);setColour(juce::Slider::textBoxBackgroundColourId,juce::Colour(0xff111315));setColour(juce::Slider::textBoxOutlineColourId,edge);setColour(juce::TextButton::buttonColourId,panel);setColour(juce::TextButton::buttonOnColourId,accent);setColour(juce::TextButton::textColourOffId,text);setColour(juce::ComboBox::backgroundColourId,fieldBg);setColour(juce::ComboBox::outlineColourId,edge);setColour(juce::ComboBox::textColourId,text);}
    juce::Font getComboBoxFont(juce::ComboBox&) override{return juce::Font(juce::FontOptions(13.f));}
    juce::Label* createSliderTextBox(juce::Slider& s)override{
        auto* l=juce::LookAndFeel_V4::createSliderTextBox(s);
        l->setFont(juce::Font(juce::FontOptions(13.f)));
        l->setColour(juce::Label::backgroundColourId,fieldBg);
        l->setColour(juce::Label::outlineColourId,edge);
        return l;
    }
    void positionComboBoxText(juce::ComboBox& box,juce::Label& label)override{
        label.setBounds(2,1,std::max(1,box.getWidth()-23),std::max(1,box.getHeight()-2));
        label.setFont(getComboBoxFont(box));
        label.setJustificationType(juce::Justification::centred);
    }
    void drawComboBox(juce::Graphics& g,int w,int h,bool,int,int,int,int,juce::ComboBox& box)override{
        g.fillAll(fieldBg);g.setColour(box.hasKeyboardFocus(false)?text:edge);g.drawRect(0,0,w,h);
        const float x=static_cast<float>(w)-11.f,y=static_cast<float>(h)*.5f;
        juce::Path arrow;arrow.startNewSubPath(x-5.f,y-2.f);arrow.lineTo(x,y+3.f);arrow.lineTo(x+5.f,y-2.f);
        g.setColour(text.withAlpha(box.isEnabled()?1.f:.35f));g.strokePath(arrow,juce::PathStrokeType(1.5f));
    }
    void drawButtonBackground(juce::Graphics& g,juce::Button& b,const juce::Colour& colour,bool hovered,bool down)override{
        if(!b.getComponentID().startsWith("rr-control-")){juce::LookAndFeel_V4::drawButtonBackground(g,b,colour,hovered,down);return;}
        // Parameter action buttons are momentary, not switches; retain
        // their flash colour but give them the same field geometry.
        g.fillAll(b.isColourSpecified(juce::TextButton::buttonColourId)?colour:fieldBg);
        g.setColour((hovered||down||b.hasKeyboardFocus(false))?text:edge);g.drawRect(b.getLocalBounds());
    }
    void drawButtonText(juce::Graphics& g,juce::TextButton& b,bool hovered,bool down) override{
        if(b.getComponentID()!="rr-grip"){juce::LookAndFeel_V4::drawButtonText(g,b,hovered,down);return;}
        const auto c=b.getLocalBounds().toFloat().getCentre();g.setColour(hovered?text:juce::Colour(0xffa0a8ae));
        for(int y=-1;y<=1;++y)for(int x=0;x<2;++x)g.fillEllipse(c.x-4.f+static_cast<float>(x)*5.f,c.y-1.5f+static_cast<float>(y)*5.f,3.f,3.f);
    }
    void drawRotarySlider(juce::Graphics& g,int x,int y,int w,int h,float pos,float start,float end,juce::Slider&) override{
        auto r=juce::Rectangle<float>(static_cast<float>(x),static_cast<float>(y),static_cast<float>(w),static_cast<float>(h)).reduced(5);float d=std::min(r.getWidth(),r.getHeight());r=r.withSizeKeepingCentre(d,d);const auto c=r.getCentre();const auto rad=d*.5f;
        g.setColour(juce::Colours::black.withAlpha(.18f));g.fillEllipse(r.expanded(2.f).translated(0.f,3.f));
        g.setColour(juce::Colours::black.withAlpha(.34f));g.fillEllipse(r.expanded(1.f).translated(0.f,2.f));
        g.setColour(juce::Colour(0xff111315));g.fillEllipse(r);
        auto face=r.reduced(4.f);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff747c82),face.getX(),face.getY(),juce::Colour(0xff1a1e22),face.getRight(),face.getBottom(),false));g.fillEllipse(face);
        g.setColour(juce::Colour(0xff111417));g.drawEllipse(face,1.f);
        auto highlight=face.reduced(2.f);juce::Path rim;rim.addCentredArc(c.x,c.y,highlight.getWidth()*.5f,highlight.getHeight()*.5f,0.f,-2.1f,-.2f,true);
        g.setColour(juce::Colours::white.withAlpha(.24f));g.strokePath(rim,juce::PathStrokeType(1.f));
        juce::Path arc;arc.addCentredArc(c.x,c.y,rad-1,rad-1,0,start,start+(end-start)*pos,true);g.setColour(accent);g.strokePath(arc,juce::PathStrokeType(2));
        const float angle=start+(end-start)*pos;g.setColour(text);g.drawLine(c.x+std::sin(angle)*rad*.45f,c.y-std::cos(angle)*rad*.45f,c.x+std::sin(angle)*rad*.75f,c.y-std::cos(angle)*rad*.75f,2);
    }
};
namespace {class AutomationLabel final:public juce::Label {
public:
    std::function<void()> onPopup;
    void mouseDown(const juce::MouseEvent& event)override{
        if(event.mods.isPopupMenu()&&onPopup){onPopup();return;}
        juce::Label::mouseDown(event);
    }
};
class ResetCombo final:public juce::ComboBox{
    int defaultId_;
public:
    explicit ResetCombo(int id):defaultId_(id){}
    void mouseDown(const juce::MouseEvent& e)override{if(e.mods.isCtrlDown()&&e.mods.isLeftButtonDown()){setSelectedId(defaultId_,juce::sendNotificationSync);return;}juce::ComboBox::mouseDown(e);}
};
class PulseButton final:public juce::TextButton,private juce::Timer {
public:
    PulseButton():juce::TextButton("Sync"){
        setTooltip("Momentary LFO phase sync; flash acknowledges request, not an on/off state");
    }
    void flash(){setColour(buttonColourId,juce::Colour(0xffbf792b));startTimer(300);repaint();}
private:
    void timerCallback()override{stopTimer();removeColour(buttonColourId);repaint();}
};}
class Editor::Row final:public juce::Component,public juce::DragAndDropTarget {
    Editor& editor_;Processor& proc_;ModuleState state_;const EffectDescription& desc_;const unsigned epoch_;
    juce::TextButton handle_{""},collapse_{"-"},bypass_{"Bypass"},remove_{"X"},prevPreset_{"<"},nextPreset_{">"};juce::ComboBox preset_;
    int shownPresetId_=0;
    juce::String shownPreset_; // do not overwrite a pending async ComboBox selection
    struct Control {std::uint32_t key;const ParameterDescription* desc;std::unique_ptr<AutomationLabel> label;std::unique_ptr<juce::Slider> slider;std::unique_ptr<juce::ComboBox> choice;std::unique_ptr<PulseButton> trigger;juce::AudioProcessorParameter* gesture{};};
    std::vector<Control> controls_;
    Control* control(std::uint32_t key)noexcept{for(auto& c:controls_)if(c.key==key)return &c;return nullptr;}
    void beginGesture(std::uint32_t key){if(auto* c=control(key);c&&!c->gesture){c->gesture=proc_.automationParameter(state_,key,epoch_);if(c->gesture)c->gesture->beginChangeGesture();}}
    void endGesture(std::uint32_t key){if(auto* c=control(key);c&&c->gesture){auto* p=std::exchange(c->gesture,nullptr);p->endChangeGesture();}}
    void automationMenu(std::uint32_t key,juce::Component* target){
        juce::PopupMenu menu;
        if(auto lane=proc_.automationLane(state_,key,epoch_))menu.addItem(1,"Assigned: Automation "+juce::String(static_cast<int>(*lane+1)).paddedLeft('0',3),false);
        else menu.addItem(2,"Assign DAW automation");
        juce::Component::SafePointer<Row> safe(this);
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(target),[safe,key](int selection){if(safe&&selection==2)safe->proc_.bindAutomation(safe->state_,key,safe->epoch_);});
    }
    struct Handle final:juce::MouseListener {Row& row;explicit Handle(Row& r):row(r){}void mouseDrag(const juce::MouseEvent& e) override {if(e.getDistanceFromDragStart()>4&&!row.editor_.isDragAndDropActive())row.editor_.startDragging(juce::String(std::to_string(row.state_.id)),&row);}} drag_{*this};
public:
    Row(Editor& ed,Processor& proc,const ModuleState& m,const EffectDescription& desc,unsigned epoch):editor_(ed),proc_(proc),state_(m),desc_(desc),epoch_(epoch){
        for(auto* b:{&handle_,&collapse_,&bypass_,&remove_,&prevPreset_,&nextPreset_})addAndMakeVisible(*b);
        setComponentID("rr-module-"+juce::String(std::to_string(m.id)));
        handle_.setComponentID("rr-grip");handle_.setTooltip("Drag to reorder effect");handle_.setMouseCursor(juce::MouseCursor::DraggingHandCursor);handle_.addMouseListener(&drag_,false);
        collapse_.onClick=[this]{proc_.edit([&](HostRuntime& h){return h.collapse(state_.id,!state_.collapsed);},epoch_);};
        bypass_.onClick=[this]{proc_.edit([&](HostRuntime& h){return h.bypass(state_.id,!state_.bypass);},epoch_);};
        remove_.onClick=[this]{proc_.edit([&](HostRuntime& h){return h.remove(state_.id);},epoch_);};
        addAndMakeVisible(preset_);preset_.setComponentID("rr-preset");preset_.setTextWhenNothingSelected("Factory Preset");
        for(std::size_t i=0;i<desc_.presets.size();++i)preset_.addItem(juce::String::fromUTF8(desc_.presets[i].name.c_str()),static_cast<int>(i+1));
        preset_.setEnabled(!desc_.presets.empty());
        preset_.onChange=[this]{
            const auto id=preset_.getSelectedId();
            shownPreset_=preset_.getText();shownPresetId_=preset_.getSelectedId(); // release the timer's pending-selection guard
            if(id>0)proc_.edit([&](HostRuntime& h){return h.preset(state_.id,static_cast<std::size_t>(id-1));},epoch_);
        };
        prevPreset_.setComponentID("rr-preset-prev");nextPreset_.setComponentID("rr-preset-next");
        prevPreset_.setTooltip("Previous factory preset");nextPreset_.setTooltip("Next factory preset");
        prevPreset_.setEnabled(!desc_.presets.empty());nextPreset_.setEnabled(!desc_.presets.empty());
        prevPreset_.onClick=[this]{proc_.edit([&](HostRuntime& h){return h.stepPreset(state_.id,-1);},epoch_);};
        nextPreset_.onClick=[this]{proc_.edit([&](HostRuntime& h){return h.stepPreset(state_.id,1);},epoch_);};
        for(const auto& p:desc_.parameters){
            Control c{};c.key=p.domain.key;c.desc=&p;c.label=std::make_unique<AutomationLabel>();c.label->setText(juce::String::fromUTF8(p.name.c_str()),juce::dontSendNotification);c.label->setJustificationType(juce::Justification::centred);c.label->setFont(juce::Font(juce::FontOptions(13.f)));c.label->setMinimumHorizontalScale(.9f);c.label->setComponentID("rr-label-"+juce::String(static_cast<juce::int64>(p.domain.key)));c.label->setColour(juce::Label::textColourId,text);addAndMakeVisible(*c.label);const auto key=c.key;
            if(p.domain.kind!=ParameterKind::trigger){auto* label=c.label.get();label->setInterceptsMouseClicks(true,false);label->setTooltip("Right-click to assign DAW automation");label->onPopup=[this,key,label]{automationMenu(key,label);};}
            if(p.domain.kind==ParameterKind::trigger){c.trigger=std::make_unique<PulseButton>();auto* button=c.trigger.get();button->setComponentID("rr-control-"+juce::String(static_cast<juce::int64>(key)));button->onClick=[this,key,button]{
                juce::Component::SafePointer<PulseButton> safe(button);
                if(proc_.edit([&](HostRuntime& h){return h.trigger(state_.id,key);},epoch_,false)==Processor::Result::accepted&&safe)safe->flash();
            };addAndMakeVisible(*c.trigger);}
            else if(p.domain.kind==ParameterKind::choice){c.choice=std::make_unique<ResetCombo>(static_cast<int>(p.domain.initial)+1);for(std::uint32_t i=0;i<p.domain.choices;++i)c.choice->addItem(i<p.choices.size()?juce::String::fromUTF8(p.choices[i].c_str()):juce::String(static_cast<int>(i)),static_cast<int>(i+1));auto* box=c.choice.get();box->setComponentID("rr-control-"+juce::String(static_cast<juce::int64>(key)));box->onChange=[this,key,box]{if(box->getSelectedId()>0)proc_.setModuleParameter(state_,key,static_cast<float>(box->getSelectedId()-1),nullptr,epoch_);};addAndMakeVisible(*box);}
            else{c.slider=std::make_unique<juce::Slider>();auto* s=c.slider.get();s->setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);s->setComponentID("rr-control-"+juce::String(static_cast<juce::int64>(key)));styleValueSlider(*s);s->setTextBoxStyle(juce::Slider::TextBoxBelow,false,presentation::fieldWidth,presentation::fieldHeight);s->setRange(p.domain.minimum,p.domain.maximum,0);
                const auto fixed=presentation::fractionalUnitless(p.unit,p.domain.minimum,p.domain.maximum,p.domain.step);
                s->textFromValueFunction=[unit=p.unit,fixed](double v){return formatted(v,unit,fixed);};
                s->valueFromTextFunction=[s,unit=p.unit](const juce::String& v){if(v.trim()==s->getTextFromValue(s->getValue()))return s->getValue();auto parsed=presentation::parseValue(v.toStdString(),unit,s->getMinimum(),s->getMaximum());return parsed.value_or(s->getValue());};s->updateText();s->setDoubleClickReturnValue(true,p.domain.initial,juce::ModifierKeys::ctrlModifier);s->onDragStart=[this,key]{beginGesture(key);};s->onDragEnd=[this,key]{endGesture(key);};
                s->onValueChange=[this,key,s]{auto* c=control(key);proc_.setModuleParameter(state_,key,static_cast<float>(s->getValue()),c?c->gesture:nullptr,epoch_);};addAndMakeVisible(*s);}
            controls_.push_back(std::move(c));
        }
        sync(m);
    }
    ~Row() override {for(auto& c:controls_)if(c.gesture)c.gesture->endChangeGesture();handle_.removeMouseListener(&drag_);}
    std::uint64_t id()const{return state_.id;}
    int wantedHeight(int)const {constexpr auto columns=static_cast<std::size_t>(presentation::columns);return state_.collapsed?43:48+static_cast<int>((controls_.size()+columns-1)/columns)*presentation::cellHeight;}
    void sync(const ModuleState& m){
        state_=m;collapse_.setButtonText(m.collapsed?"+":"-");bypass_.setToggleState(m.bypass,juce::dontSendNotification);
        const auto origin=desc_.displayedPreset(m);
        // JUCE's popup/keyboard change is asynchronous. Do not replace a new
        // user selection with the old model before its callback runs.
        if(preset_.getText()==shownPreset_&&preset_.getSelectedId()==shownPresetId_){
            preset_.setTextWhenNothingSelected(desc_.presets.empty()?"No Factory Presets":"Custom / Factory Preset");
            if(origin&&origin<=desc_.presets.size()){
                const auto& original=desc_.presets[origin-1];
                if(original.values==m.parameters)preset_.setSelectedId(static_cast<int>(origin),juce::dontSendNotification);
                else preset_.setText(juce::String::fromUTF8(original.name.c_str())+" *",juce::dontSendNotification);
            }else preset_.setSelectedId(0,juce::dontSendNotification);
            shownPreset_=preset_.getText();shownPresetId_=preset_.getSelectedId();preset_.setTooltip(shownPreset_);
        }
        for(auto& c:controls_){
            auto labelText=juce::String::fromUTF8(c.desc->name.c_str());
            if(c.desc->domain.kind!=ParameterKind::trigger){
                if(auto lane=proc_.automationLane(m,c.key,epoch_)){auto number=juce::String(static_cast<int>(*lane+1)).paddedLeft('0',3);labelText+=" [A"+number+"]";c.label->setTooltip("DAW Automation "+number);}
                else c.label->setTooltip("Right-click to assign DAW automation");
            }
            c.label->setText(labelText,juce::dontSendNotification);c.label->setVisible(!m.collapsed);if(c.slider)c.slider->setVisible(!m.collapsed);if(c.choice)c.choice->setVisible(!m.collapsed);if(c.trigger)c.trigger->setVisible(!m.collapsed);for(const auto& v:m.parameters)if(v.key==c.key){if(c.slider&&!c.slider->isMouseButtonDown())c.slider->setValue(v.value,juce::dontSendNotification);if(c.choice){c.choice->setSelectedId(static_cast<int>(v.value)+1,juce::dontSendNotification);c.choice->setTooltip(c.choice->getText());}}}repaint();
    }
    void paint(juce::Graphics& g)override{auto r=getLocalBounds().toFloat().reduced(1);metalFill(g,true);g.fillRoundedRectangle(r,4);g.setColour(edge);g.drawRoundedRectangle(r,4,1);g.setColour(juce::Colour(0xff3b4146));g.drawHorizontalLine(42,8.f,static_cast<float>(getWidth()-8));g.setColour(text);g.setFont(juce::FontOptions(15.f,juce::Font::bold));g.drawFittedText(juce::String::fromUTF8(desc_.name.c_str()),juce::Rectangle<int>(40,4,std::max(1,prevPreset_.getX()-46),34),juce::Justification::centredLeft,1);g.setColour(state_.bypass?edge:accent);g.fillEllipse(30,18,5,5);}
    void resized()override{auto head=getLocalBounds().removeFromTop(42).reduced(5);handle_.setBounds(head.removeFromLeft(22));remove_.setBounds(head.removeFromRight(32));head.removeFromRight(4);collapse_.setBounds(head.removeFromRight(32));head.removeFromRight(4);bypass_.setBounds(head.removeFromRight(76));head.removeFromRight(4);auto presetArea=head.removeFromRight(232);prevPreset_.setBounds(presetArea.removeFromLeft(26));presetArea.removeFromLeft(3);nextPreset_.setBounds(presetArea.removeFromRight(26));presetArea.removeFromRight(3);preset_.setBounds(presetArea);if(state_.collapsed)return;constexpr int columns=presentation::columns;const int cell=(getWidth()-20)/columns;for(std::size_t i=0;i<controls_.size();++i){auto& c=controls_[i];auto area=juce::Rectangle<int>(10+static_cast<int>(i%static_cast<std::size_t>(columns))*cell,44+static_cast<int>(i/static_cast<std::size_t>(columns))*presentation::cellHeight,cell,presentation::cellHeight-2).reduced(3);c.label->setBounds(area.removeFromTop(presentation::labelHeight));const int fw=std::min(presentation::fieldWidth,area.getWidth());const auto field=juce::Rectangle<int>(area.getX()+(area.getWidth()-fw)/2,area.getBottom()-presentation::fieldHeight,fw,presentation::fieldHeight);if(c.slider)c.slider->setBounds(area);if(c.choice)c.choice->setBounds(field);if(c.trigger)c.trigger->setBounds(field);}}
    bool isInterestedInDragSource(const SourceDetails& d)override{auto id=presentation::parseId(d.description.toString().toStdString());if(!id||epoch_!=proc_.uiEpoch())return false;for(auto& row:editor_.rows_)if(row->epoch_==epoch_&&row->id()==*id&&d.sourceComponent.get()==row.get())return true;return false;}
    void itemDropped(const SourceDetails& d)override{if(!isInterestedInDragSource(d))return;const auto id=*presentation::parseId(d.description.toString().toStdString());for(std::size_t i=0;i<editor_.rows_.size();++i)if(editor_.rows_[i].get()==this){proc_.edit([&](HostRuntime& h){return h.reorder(id,i);},epoch_);break;}}
};
Editor::Editor(Processor& p):AudioProcessorEditor(p),proc_(p),look_(std::make_unique<KnobLook>()){
    setLookAndFeel(look_.get());
#if RETRO_EXTERNAL_BACKEND
    try {const auto path=resourceDirectory()/L"125A_Logo_Master_FINAL.svg";juce::File file(juce::String(path.c_str()));if(file.existsAsFile()&&file.getSize()==30602)logo_=juce::Drawable::createFromSVGFile(file);}catch(...){}
#else
    logo_=juce::Drawable::createFromImageData(BinaryData::RetroRackLogo_svg,BinaryData::RetroRackLogo_svgSize);
#endif
    content_.setComponentID("rr-canvas");content_.setSize(presentation::baseWidth,presentation::baseHeight);addAndMakeVisible(content_);
    content_.addAndMakeVisible(viewport_);viewport_.setComponentID("rr-viewport");viewport_.setViewedComponent(&list_,false);viewport_.setScrollBarsShown(true,false);list_.addAndMakeVisible(add_);add_.onClick=[this]{addMenu();};content_.addAndMakeVisible(save_);content_.addAndMakeVisible(load_);save_.onClick=[this]{chooseFile(true);};load_.onClick=[this]{chooseFile(false);};
    content_.addAndMakeVisible(master_);master_.setComponentID("rr-master");master_.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);styleValueSlider(master_);master_.setTextBoxStyle(juce::Slider::TextBoxBelow,false,96,presentation::fieldHeight);master_.setDoubleClickReturnValue(true,100,juce::ModifierKeys::ctrlModifier);master_.setRange(0,100);master_.setValue(proc_.masterParameter().convertFrom0to1(proc_.masterParameter().getValue()),juce::dontSendNotification);master_.onDragStart=[this]{if(!masterGestureEpoch_){masterGestureEpoch_=visibleEpoch_;proc_.masterParameter().beginChangeGesture();}};master_.onDragEnd=[this]{if(masterGestureEpoch_){proc_.masterParameter().endChangeGesture();masterGestureEpoch_.reset();}};master_.onSynchronousChange=[this]{proc_.setMasterFromGui(proc_.masterParameter().convertTo0to1(static_cast<float>(master_.getValue())),masterGestureEpoch_.value_or(visibleEpoch_),masterGestureEpoch_.has_value());};master_.setTextValueSuffix({});master_.textFromValueFunction=[](double v){return formatted(v,"%");};master_.valueFromTextFunction=[this](const juce::String& v){if(v.trim()==master_.getTextFromValue(master_.getValue()))return master_.getValue();return presentation::parseValue(v.toStdString(),"%",0,100).value_or(master_.getValue());};master_.updateText();
    content_.addAndMakeVisible(status_);status_.setColour(juce::Label::textColourId,text);status_.setJustificationType(juce::Justification::centredLeft);
    // Width from the old v0.1.0 state is authoritative for migrating free-form
    // rectangles to the fixed canvas. Capture it before any size callback.
    seenRecallEpoch_=proc_.recallEpoch.load(std::memory_order_acquire);
    content_.addAndMakeVisible(recover_);recover_.setVisible(false);recover_.onClick=[this]{proc_.retryRecovery();};
    const auto w=juce::jlimit(presentation::minWidth,presentation::maxWidth,proc_.width.load());
    setResizable(true,true);setResizeLimits(presentation::minWidth,presentation::scaledHeight(presentation::minWidth),presentation::maxWidth,presentation::scaledHeight(presentation::maxWidth));
    if(auto* c=getConstrainer())c->setFixedAspectRatio(static_cast<double>(presentation::baseWidth)/presentation::baseHeight);
    setSize(w,presentation::scaledHeight(w));suppressResizeDirty_=false;proc_.projectChanges.addChangeListener(this);timerCallback();startTimerHz(20);
}
Editor::~Editor(){proc_.projectChanges.removeChangeListener(this);stopTimer();chooser_.reset();if(masterGestureEpoch_){proc_.masterParameter().endChangeGesture();masterGestureEpoch_.reset();}rows_.clear();viewport_.setViewedComponent(nullptr,false);setLookAndFeel(nullptr);}
void Editor::paint(juce::Graphics& g){g.fillAll(bg);}
void Editor::paintCanvas(juce::Graphics& g){
    constexpr int w=presentation::baseWidth;
    metalFill(g,false);g.fillRect(0,0,w,presentation::baseHeight);metalFill(g,true);g.fillRect(0,0,w,presentation::headerHeight);g.setColour(edge);g.drawHorizontalLine(presentation::headerHeight,0.f,static_cast<float>(w));
    if(logo_)logo_->drawWithin(g,juce::Rectangle<float>(14,10,110,84),juce::RectanglePlacement::centred,1);
    g.setColour(text);g.setFont(juce::FontOptions(27.f,juce::Font::bold));g.drawText("RETRORACK",w/2-220,8,440,34,juce::Justification::centred);
    g.setFont(juce::FontOptions(13.f));
#if RETRO_SYNTHETIC_BACKEND
    g.drawText("SYNTHETIC TEST ONLY",w/2-180,43,360,18,juce::Justification::centred);
#else
    g.drawText("Original E-MU Effects",w/2-180,43,360,18,juce::Justification::centred);
#endif
    g.drawText("MASTER MIX",w-126,7,116,18,juce::Justification::centred);
}
void Editor::resized(){
    proc_.setEditorSize(getWidth(),getHeight(),seenRecallEpoch_,!suppressResizeDirty_);
    constexpr int w=presentation::baseWidth,h=presentation::baseHeight;
    const auto scale=std::min(static_cast<float>(getWidth())/static_cast<float>(w),static_cast<float>(getHeight())/static_cast<float>(h));
    if(scale<=0.f)return;
    const auto dx=(static_cast<float>(getWidth())-w*scale)*.5f,dy=(static_cast<float>(getHeight())-h*scale)*.5f;
    content_.setTransform(juce::AffineTransform::scale(scale).translated(dx,dy));
    // All bounds are logical. Host zoom only changes the ancestor transform.
    master_.setBounds(w-120,25,108,76);save_.setBounds(w/2-110,68,106,28);load_.setBounds(w/2+4,68,106,28);
    status_.setBounds(9,h-26,w-120,24);recover_.setBounds(w-108,h-27,96,23);viewport_.setBounds(7,presentation::headerHeight+7,w-14,h-presentation::headerHeight-37);layoutRows();
}
void Editor::layoutRows(){int y=0;const int w=std::max(1,viewport_.getWidth()-viewport_.getScrollBarThickness()-2);for(auto& row:rows_){int h=row->wantedHeight(w);row->setBounds(0,y,w,h);y+=h+5;}add_.setBounds(0,y,w,33);list_.setSize(w,y+38);}
void Editor::rebuild(const RackState& s,unsigned epoch){rows_.clear();for(auto& m:s.modules)if(const auto* d=proc_.description(m)){auto row=std::make_unique<Row>(*this,proc_,m,*d,epoch);list_.addAndMakeVisible(*row);rows_.push_back(std::move(row));}layoutRows();}
void Editor::applyPendingZoom(){const auto epoch=proc_.recallEpoch.load(std::memory_order_acquire);if(epoch!=seenRecallEpoch_){seenRecallEpoch_=epoch;const auto w=juce::jlimit(presentation::minWidth,presentation::maxWidth,proc_.recalledWidth.load());suppressResizeDirty_=true;setSize(w,presentation::scaledHeight(w));suppressResizeDirty_=false;}}
void Editor::changeListenerCallback(juce::ChangeBroadcaster*){timerCallback();}
void Editor::timerCallback(){if(proc_.uiEpoch()!=visibleEpoch_)master_.hideTextBox(true);applyPendingZoom();recover_.setVisible(proc_.needsRecovery());const bool pending=proc_.projectRecoveryPending();master_.setEnabled(!pending);save_.setEnabled(!pending);load_.setEnabled(!pending);add_.setEnabled(!pending);RackState s;juce::String msg;unsigned epoch=0;if(!proc_.snapshot(s,msg,&epoch))return;if(epoch!=visibleEpoch_)master_.hideTextBox(true);if(!master_.isMouseButtonDown())master_.setValue(proc_.masterParameter().convertFrom0to1(s.masterWet),juce::dontSendNotification);bool topology=epoch!=visibleEpoch_||s.modules.size()!=visible_.modules.size();if(!topology)for(std::size_t i=0;i<s.modules.size();++i)if(s.modules[i].id!=visible_.modules[i].id||s.modules[i].type!=visible_.modules[i].type||s.modules[i].imageHash!=visible_.modules[i].imageHash){topology=true;break;}if(topology)rebuild(s,epoch);else{bool layout=false;for(std::size_t i=0;i<rows_.size();++i){layout|=s.modules[i].collapsed!=visible_.modules[i].collapsed;rows_[i]->sync(s.modules[i]);}if(layout)layoutRows();}status_.setText(msg.isEmpty()?juce::String(static_cast<int>(s.modules.size()))+" active modules":msg,juce::dontSendNotification);for(auto& row:rows_)row->setEnabled(!pending);visible_=std::move(s);visibleEpoch_=epoch;}
void Editor::addMenu(){juce::PopupMenu menu;std::map<std::string,juce::PopupMenu> categories;for(std::size_t i=0;i<proc_.effects().size();++i){const auto& e=proc_.effects()[i];categories[e.category].addItem(static_cast<int>(i+1),juce::String::fromUTF8(e.name.c_str()));}for(auto& [name,sub]:categories)menu.addSubMenu(juce::String::fromUTF8(name.c_str()),sub);menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&add_),[safe=juce::Component::SafePointer<Editor>(this),epoch=visibleEpoch_](int id){if(safe&&id>0)safe->proc_.edit([&](HostRuntime& h){return h.append(static_cast<std::size_t>(id-1));},epoch);});}
void Editor::chooseFile(bool saving){chooser_=std::make_unique<juce::FileChooser>(saving?"Save RetroRack chain":"Open RetroRack chain",juce::File{},"*.rrchain");chooser_->launchAsync(saving?(juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::canSelectFiles|juce::FileBrowserComponent::warnAboutOverwriting):(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles),[safe=juce::Component::SafePointer<Editor>(this),saving,epoch=visibleEpoch_](const juce::FileChooser& f){if(!safe||safe->proc_.uiEpoch()!=epoch)return;auto file=f.getResult();if(file==juce::File{})return;juce::MemoryBlock data;if(saving){file=file.withFileExtension("rrchain");if(!safe->proc_.chainSave(data,epoch)||!file.replaceWithData(data.getData(),data.getSize()))juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,"RetroRack","Chain could not be saved.");}else if(file.getSize()<=0||file.getSize()>65536||!file.loadFileAsData(data)||!safe->proc_.chainLoad(data.getData(),data.getSize(),epoch))juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,"RetroRack","Chain could not be loaded. Previous state retained.");});}
}
