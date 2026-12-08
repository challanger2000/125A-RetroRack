#include "Processor.hpp"
#include "RackPresetFile.hpp"
#include "../ParameterText.hpp"

namespace mda_rack::plugin {
namespace {
const auto canvas=juce::Colour(0xff17191c), panel=juce::Colour(0xff24282d);
const auto edge=juce::Colour(0xff54585e), text=juce::Colour(0xffe6e5e3), red=juce::Colour(0xffde4435);
constexpr int fieldWidth=64, fieldHeight=18, rowActionWidth=80, actionHeight=28, actionGap=6;
constexpr int headerActionWidth=104, headerActionHeight=34;
void styleAction(juce::TextButton& b) {
    b.setColour(juce::TextButton::buttonColourId,panel);
    b.setColour(juce::TextButton::buttonOnColourId,red.darker(.35f));
    b.setColour(juce::TextButton::textColourOffId,text);
    b.setColour(juce::TextButton::textColourOnId,text);
}
void styleBypass(juce::TextButton& b) {
    styleAction(b);
    b.setClickingTogglesState(true);
}

juce::String string(std::string_view value) {
    return juce::String::fromUTF8(value.data(),static_cast<int>(value.size()));
}

class Control final : public juce::Slider {
    Processor& processor;
    const unsigned index, epoch;
    bool gesture{};
    float defaultValue{};

    void begin() {
        if(gesture)return;
        gesture=true;
        processor.parameter(index).beginChangeGesture();
    }
    void end() {
        if(!gesture)return;
        gesture=false;
        processor.parameter(index).endChangeGesture();
    }

public:
    Control(Processor& p,unsigned hostIndex,unsigned expected,float initial)
        :Slider(SliderStyle::RotaryHorizontalVerticalDrag,TextEntryBoxPosition::TextBoxBelow),
         processor(p),index(hostIndex),epoch(expected),defaultValue(initial) {
        setRange(0.,100.,.1);
        setTextValueSuffix("%");
        setTextBoxStyle(TextBoxBelow,false,fieldWidth,fieldHeight);
        setColour(textBoxBackgroundColourId,canvas);
        setColour(textBoxOutlineColourId,edge);
        setColour(textBoxHighlightColourId,red.darker(.35f));
        setColour(rotarySliderFillColourId,red);
        setColour(textBoxTextColourId,text);
        setComponentID("mda-param-"+juce::String(index));
        onDragStart=[this]{begin();};
        onDragEnd=[this]{end();};
        onValueChange=[this]{
            const bool standalone=!gesture;
            if(standalone)begin();
            if(!processor.editParameter(index,epoch,static_cast<float>(getValue()*.01)))
                setValue(processor.parameter(index).getValue()*100.f,juce::dontSendNotification);
            if(standalone)end();
        };
        sync();
    }
    ~Control() override { end(); }
    void mouseDown(const juce::MouseEvent& event) override {
        if(event.mods.isCtrlDown()&&event.mods.isLeftButtonDown()) {
            // The displayed slider grid is not the stored parameter grid.
            // Reset the exact original value even if both share a display bin.
            if(processor.parameterEpoch()==epoch&&processor.parameter(index).getValue()!=defaultValue){
                const bool standalone=!gesture;
                if(standalone)begin();
                processor.editParameter(index,epoch,defaultValue);
                if(standalone)end();
            }
            setValue(processor.parameter(index).getValue()*100.f,juce::dontSendNotification);
            return;
        }
        Slider::mouseDown(event);
    }
    double getValueFromText(const juce::String& text) override {
        if(index==trimIndex)return Slider::getValueFromText(text);
        // Inspect the complete original input, before JUCE strips a suffix.
        const auto parsed=parameter_text::percent(text.toStdString());
        return parsed?*parsed:getValue();
    }
    void sync() {
        if(!isMouseButtonDown())
            setValue(processor.parameter(index).getValue()*100.f,juce::dontSendNotification);
    }
};

class Row final : public juce::Component {
    Processor& processor;
    RowInfo info;
    const unsigned epoch;
    juce::Label title;
    juce::TextButton up{"Up"},down{"Down"},remove{"Remove"};
    juce::TextButton bypass{"Bypass"};
    struct Cell { std::unique_ptr<juce::Label> label; std::unique_ptr<Control> control; };
    std::vector<Cell> cells;
    std::array<float,26> meter{};
public:
    Row(Processor& p,RowInfo row,unsigned expected,bool first,bool last)
        :processor(p),info(row),epoch(expected) {
        const auto* definition=describe(info.type);
        title.setText(string(definition->name)+"  ·  "+juce::String(info.bank+1),
                      juce::dontSendNotification);
        title.setFont(juce::FontOptions(15.f,juce::Font::bold));
        title.setColour(juce::Label::textColourId,text);
        addAndMakeVisible(title);
        const auto prefix="mda-row-"+juce::String(info.bank)+"-";
        up.setComponentID(prefix+"up");down.setComponentID(prefix+"down");
        remove.setComponentID(prefix+"remove");bypass.setComponentID(prefix+"bypass");
        for(auto* button : {&up,&down,&remove,&bypass}) {styleAction(*button);addAndMakeVisible(button);}
        styleBypass(bypass);
        up.setEnabled(!first);
        down.setEnabled(!last);
        up.onClick=[this]{processor.move(info.bank,-1,epoch);};
        down.onClick=[this]{processor.move(info.bank,1,epoch);};
        remove.onClick=[this]{processor.remove(info.bank,epoch);};
        bypass.onClick=[this]{
            const auto idx=parameterIndex(info.bank,controls);
            auto& target=processor.parameter(idx);
            target.beginChangeGesture();
            if(!processor.editParameter(idx,epoch,bypass.getToggleState()?1.f:0.f))
                bypass.setToggleState(target.getValue()>=.5f,juce::dontSendNotification);
            target.endChangeGesture();
        };
        for(unsigned k=0;k<definition->parameters.size()&&!definition->parameters[k].empty();++k) {
            Cell cell{std::make_unique<juce::Label>(),
                      std::make_unique<Control>(processor,parameterIndex(info.bank,k),epoch,info.defaults[k])};
            cell.label->setText(string(definition->parameters[k]),juce::dontSendNotification);
            cell.label->setJustificationType(juce::Justification::centred);
            cell.label->setColour(juce::Label::textColourId,text);
            cell.control->setTitle(string(definition->parameters[k]));
            addAndMakeVisible(*cell.label);
            addAndMakeVisible(*cell.control);
            cells.push_back(std::move(cell));
        }
        sync();
    }
    int preferredHeight() const noexcept {
        if(info.type==Fx::SpecMeter)return 104;
        return 36+88*static_cast<int>((cells.size()+8)/9);
    }
    void sync() {
        bypass.setToggleState(processor.parameter(parameterIndex(info.bank,controls)).getValue()>=.5f,
                              juce::dontSendNotification);
        for(auto& cell:cells)cell.control->sync();
        if(info.type==Fx::SpecMeter) {
            meter=processor.meter(info.bank);
            repaint();
        }
        const auto* definition=describe(info.type);
        title.setText(string(definition->name)+"  ·  "+juce::String(info.bank+1)
                      +(processor.failed(info.bank)?"  ·  DSP fault (dry)":""),
                      juce::dontSendNotification);
    }
    void paint(juce::Graphics& g) override {
        auto body=getLocalBounds().toFloat().reduced(.5f);
        g.setColour(panel);
        g.fillRoundedRectangle(body,5.f);
        g.setColour(edge);
        g.drawRoundedRectangle(body,5.f,1.f);
        if(info.type!=Fx::SpecMeter)return;
        const float bar=float(getWidth()-40)/26.f;
        for(unsigned i=0;i<26;++i) {
            const float db=juce::Decibels::gainToDecibels(meter[i],-70.f);
            const float value=std::clamp((db+70.f)/70.f,0.f,1.f);
            g.setColour(i<13?red:juce::Colour(0xffd69a60));
            g.fillRect(20.f+float(i)*bar,96.f-53.f*value,bar-3.f,53.f*value);
        }
    }
    void resized() override {
        auto header=getLocalBounds().removeFromTop(34).reduced(6,3);
        for(auto* action:{&remove,&bypass,&down,&up}){
            action->setBounds(header.removeFromRight(rowActionWidth).withHeight(actionHeight));
            header.removeFromRight(actionGap);
        }
        title.setBounds(header);
        constexpr int perRow=9;
        const auto cellWidth=(getWidth()-12)/perRow;
        for(std::size_t n=0;n<cells.size();++n) {
            auto rect=juce::Rectangle<int>(6+int(n%perRow)*cellWidth,35+int(n/perRow)*88,cellWidth,86);
            cells[n].label->setBounds(rect.removeFromTop(17));
            cells[n].control->setBounds(rect.reduced(3,0));
        }
    }
};

class Canvas final : public juce::Component {
    std::unique_ptr<juce::Drawable> logo;
public:
    Canvas() {
        const auto module=juce::File::getSpecialLocation(juce::File::currentExecutableFile);
        const auto path=module.getParentDirectory().getParentDirectory()
            .getChildFile("Resources").getChildFile("125A_Logo_Master_FINAL.svg");
        if(path.existsAsFile()&&path.getSize()<=1024*1024)
            logo=juce::Drawable::createFromImageFile(path);
    }
    void paint(juce::Graphics& g) override {
        g.fillAll(canvas);
        g.setColour(juce::Colour(0xff22252a));
        for(int y=0;y<getHeight();y+=4)
            for(int x=(y%8);x<getWidth();x+=8)
                g.fillRect(x,y,5,2);
        g.setColour(panel);
        g.fillRoundedRectangle(12.f,10.f,896.f,68.f,7.f);
        g.setColour(edge);
        g.drawRoundedRectangle(12.f,10.f,896.f,68.f,7.f,1.f);
        if(logo)logo->drawWithin(g,{24.f,21.f,84.f,44.f},juce::RectanglePlacement::centred,1.f);
        g.setColour(text);
        g.setFont(juce::FontOptions(22.f,juce::Font::bold));
        g.drawText("MDA RetroRack",117,18,190,43,juce::Justification::centredLeft);
        g.setFont(juce::FontOptions(13.f));
        g.drawText("Master Mix",832,12,76,15,juce::Justification::centred);
        g.drawText("Output Trim",750,12,76,15,juce::Justification::centred);
    }
};

class Editor final : public juce::AudioProcessorEditor, private juce::Timer {
    Processor& processor;
    Canvas content;
    juce::Viewport viewport;
    juce::Component list;
    juce::TextButton add{"Add Effect"},load{"Load Rack"},save{"Save Rack"};
    juce::TextButton bypass{"Bypass"};
    juce::TextButton output{"OUT --"};
    juce::Label status;
    std::unique_ptr<Control> master,trim;
    std::vector<std::unique_ptr<Row>> rows;
    std::unique_ptr<juce::FileChooser> chooser;
    unsigned revision=std::numeric_limits<unsigned>::max(), epoch{};
    bool applySize{};

    void choose(bool saving) {
        const auto expected=epoch;
        chooser=std::make_unique<juce::FileChooser>(saving?"Save MDA rack":"Open MDA rack",
                                                   juce::File{},"*.mdarack");
        chooser->launchAsync(juce::FileBrowserComponent::canSelectFiles|
                             (saving?juce::FileBrowserComponent::saveMode
                                    :juce::FileBrowserComponent::openMode),
                             [safe=juce::Component::SafePointer<Editor>(this),expected,saving](const auto& file){
            if(!safe||safe->processor.view().epoch!=expected)return;
            const auto path=file.getResult();
            if(path==juce::File{})return;
            bool ok;
            if(saving) {
                // The exact selected path is immutable. Explicit replacement
                // consent is separate from the chooser and only for this path.
                if(!path.hasFileExtension("mdarack")){
                    safe->status.setText("Choose a filename ending in .mdarack.",juce::dontSendNotification);
                    return;
                }
                if(path.existsAsFile()){
                    juce::AlertWindow::showOkCancelBox(
                        juce::MessageBoxIconType::WarningIcon,"Replace rack?",
                        "Replace the existing rack file?\n"+path.getFullPathName(),
                        "Replace","Cancel",safe.getComponent(),
                        juce::ModalCallbackFunction::create([safe,expected,path](int result){
                            if(result!=1||!safe||safe->processor.view().epoch!=expected)return;
                            const bool saved=saveSelectedRackFile(safe->processor,path,RackSaveMode::replaceConfirmed);
                            safe->status.setText(saved?juce::String{}:juce::String("The rack could not be saved."),
                                                 juce::dontSendNotification);
                        }));
                    return;
                }
                // A file that appears after this decision is a conflict,
                // never implicit replacement authorization.
                ok=saveSelectedRackFile(safe->processor,path,RackSaveMode::createOnly);
                safe->status.setText(ok?juce::String{}:juce::String("Save failed or target now exists. Choose Save Rack again."),
                                     juce::dontSendNotification);
                return;
            } else {
                const auto ticket=safe->processor.beginPresetRecall(expected);
                ok=loadSelectedRackFile(safe->processor,path,ticket);
            }
            safe->status.setText(ok?juce::String{}:juce::String("The rack could not be saved or loaded."),
                                 juce::dontSendNotification);
        });
    }

    void timerCallback() override {
        const auto view=processor.view();
        if(epoch!=view.epoch||!master) {
            epoch=view.epoch;
            master=std::make_unique<Control>(processor,masterIndex,epoch,1.f);
            master->setTitle("Master Mix");
            content.addAndMakeVisible(*master);
            master->setBounds(832,24,76,54);
            trim=std::make_unique<Control>(processor,trimIndex,epoch,1.f);
            trim->setTitle("Output Trim");
            trim->setTooltip("Output attenuation: 100% unity, 0% mute; not a limiter.");
            trim->textFromValueFunction=[](double percent){return percent==0.?juce::String("Mute"):juce::String(output_trim::decibels(float(percent*.01)),1)+" dB";};
            trim->valueFromTextFunction=[this](const juce::String& s){
                const auto parsed=output_trim::parseDecibels(s.toStdString());
                return parsed?double(*parsed)*100.:trim->getValue();
            };
            trim->setTextValueSuffix({});
            content.addAndMakeVisible(*trim);
            trim->setBounds(750,24,76,54);
            const juce::ScopedValueSetter scoped(applySize,true);
            setSize(view.width,juce::roundToInt(float(view.width)*initialHeight/initialWidth));
        }
        if(revision!=view.revision) {
            revision=view.revision;
            rows.clear();
            int y=0;
            const int w=viewport.getWidth()-viewport.getScrollBarThickness()-2;
            for(std::size_t i=0;i<view.count;++i) {
                auto row=std::make_unique<Row>(processor,view.rows[i],epoch,i==0,i+1==view.count);
                const auto h=row->preferredHeight();
                row->setBounds(0,y,w,h);
                list.addAndMakeVisible(*row);
                rows.push_back(std::move(row));
                y+=h+5;
            }
            add.setBounds(0,y,w,34);
            list.setSize(w,y+40);
        }
        master->sync();
        trim->sync();
        const auto warnings=processor.outputWarnings();
        const float peak=processor.outputSamplePeak();
        const auto db=peak>0.f?juce::String(20.0*std::log10(double(peak)),1):juce::String("-inf");
        const auto label=(warnings&OutputPeak::invalid)?juce::String("OUT INVALID"):juce::String((warnings&OutputPeak::overload)?"OVER ":"OUT ")+db+" dBFS";
        output.setButtonText(label);
        output.setColour(juce::TextButton::buttonColourId,warnings?red:panel);
        bypass.setToggleState(processor.parameter(bypassIndex).getValue()>=.5f,juce::dontSendNotification);
        for(auto& row:rows)row->sync();
    }

public:
    explicit Editor(Processor& p):AudioProcessorEditor(p),processor(p) {
        addAndMakeVisible(content);
        content.setSize(initialWidth,initialHeight);
        load.setComponentID("mda-header-load");save.setComponentID("mda-header-save");
        output.setComponentID("mda-header-output");bypass.setComponentID("mda-header-bypass");
        for(auto* button : {&load,&save,&bypass}){styleAction(*button);content.addAndMakeVisible(button);}
        styleBypass(bypass);styleAction(output);styleAction(add);
        content.addAndMakeVisible(status);
        content.addAndMakeVisible(output);
        output.setBounds(530,27,headerActionWidth,headerActionHeight);
        output.setTooltip("Last callback sample peak. OVER is latched until clicked. No output limiting.");
        output.onClick=[this]{processor.acknowledgeOutputWarnings();};
        content.addAndMakeVisible(viewport);
        status.setBounds(16,570,880,24);
        viewport.setBounds(15,86,890,483);
        viewport.setViewedComponent(&list,false);
        viewport.setScrollBarsShown(true,false);
        list.addAndMakeVisible(add);
        load.setBounds(310,27,headerActionWidth,headerActionHeight);
        save.setBounds(420,27,headerActionWidth,headerActionHeight);
        bypass.setBounds(640,27,headerActionWidth,headerActionHeight);
        load.onClick=[this]{choose(false);};
        save.onClick=[this]{choose(true);};
        bypass.onClick=[this]{
            auto& p=processor.parameter(bypassIndex);
            p.beginChangeGesture();
            if(!processor.editParameter(bypassIndex,epoch,bypass.getToggleState()?1.f:0.f))
                bypass.setToggleState(p.getValue()>=.5f,juce::dontSendNotification);
            p.endChangeGesture();
        };
        add.onClick=[this]{
            juce::PopupMenu menu;
            for(std::size_t i=0;i<std::size(effects);++i)
                menu.addItem(int(i+1),string(effects[i].name));
            menu.showMenuAsync(juce::PopupMenu::Options{}.withTargetComponent(&add),
                               [safe=juce::Component::SafePointer<Editor>(this),expected=epoch](int id){
                if(safe&&id>0&&static_cast<std::size_t>(id)<=std::size(effects)
                   &&!safe->processor.add(effects[static_cast<std::size_t>(id-1)].type,expected))
                    safe->status.setText("The rack could not add this effect.",juce::dontSendNotification);
            });
        };
        setResizable(true,true);
        setResizeLimits(minWidth,360,maxWidth,900);
        getConstrainer()->setFixedAspectRatio(double(initialWidth)/initialHeight);
        timerCallback();
        startTimerHz(20);
    }
    ~Editor() override { stopTimer(); viewport.setViewedComponent(nullptr,false); }

    void resized() override {
        const auto w=getWidth();
        if(w<=0)return;
        content.setTransform(juce::AffineTransform::scale(float(w)/initialWidth));
        if(!applySize)processor.setSizeFromEditor(w,epoch);
    }
};
}

juce::AudioProcessorEditor* Processor::createEditor(){return new Editor(*this);}
}
