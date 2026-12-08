#include "Processor.hpp"
#include "RackPresetFile.hpp"
#include "../ParameterText.hpp"
#include "MdaVisualAssets.h"
#include <cstring>
#include <algorithm>

namespace mda_rack::plugin {
namespace {
const auto canvas=juce::Colour(0xff17191c), panel=juce::Colour(0xff22252a);
const auto edge=juce::Colour(0xff54585e), text=juce::Colour(0xffe6e5e3), red=juce::Colour(0xffde4435);
const auto muted=juce::Colour(0xffb5b8bc);
constexpr int fieldWidth=64, fieldHeight=18, actionWidth=104, actionHeight=28, actionGap=6;
constexpr int cellWidth=90, cellGap=4, cellStride=cellWidth+cellGap, controlWidth=84, controlHeight=68;
constexpr int labelHeight=18, cellTop=42, cellRowHeight=90, cellsPerRow=9, rowInset=12;
constexpr int globalTrimX=688, globalMasterX=788, globalLabelY=16, headerButtonY=66;
// Neutral graphite dials, resolution-independent, no bitmap allocations.
class RackLook final : public juce::LookAndFeel_V4 {
public:
    RackLook() {
        setColour(juce::ScrollBar::thumbColourId,juce::Colour(0xff535960));
        setColour(juce::ScrollBar::trackColourId,juce::Colour(0xff111316));
    }
    int getDefaultScrollbarWidth() override {return 14;}
    void drawButtonBackground(juce::Graphics& g,juce::Button& button,const juce::Colour& colour,
                              bool highlighted,bool down) override {
        auto r=button.getLocalBounds().toFloat().reduced(.5f);
        auto fill=button.getToggleState()?juce::Colour(0xff77342f):colour;
        if(!button.isEnabled())fill=fill.darker(.3f);
        else if(down)fill=fill.brighter(.16f);
        else if(highlighted)fill=fill.brighter(.08f);
        g.setColour(fill);g.fillRoundedRectangle(r,3.f);
        g.setColour(juce::Colour(0xff4b5057));g.drawRoundedRectangle(r,3.f,1.f);
    }
    void drawButtonText(juce::Graphics& g,juce::TextButton& b,bool hovered,bool down) override {
        if(!b.getComponentID().endsWith("-grip")){juce::LookAndFeel_V4::drawButtonText(g,b,hovered,down);return;}
        const auto c=b.getLocalBounds().toFloat().getCentre();g.setColour(hovered?text:juce::Colour(0xffa0a8ae));
        for(int y=-1;y<=1;++y)for(int x=0;x<2;++x)g.fillEllipse(c.x-4.f+float(x)*5.f,c.y-1.5f+float(y)*5.f,3.f,3.f);
    }
    void drawRotarySlider(juce::Graphics& g,int x,int y,int w,int h,float pos,
                          float start,float end,juce::Slider&) override {
        const float side=float(juce::jmin(w,h))-6.f;
        if(side<=4.f)return;
        const juce::Point<float> c{float(x)+float(w)*.5f,float(y)+float(h)*.5f};
        const float angle=start+juce::jlimit(0.f,1.f,pos)*(end-start);
        auto circle=[&](float radius){return juce::Rectangle<float>{c.x-radius,c.y-radius,2*radius,2*radius};};
        const float radius=side*.47f;
        juce::Path track;track.addCentredArc(c.x,c.y,radius,radius,0.f,start,end,true);
        g.setColour(juce::Colour(0xff444a50));g.strokePath(track,juce::PathStrokeType(1.5f));
        if(pos>0.f){
            juce::Path active;active.addCentredArc(c.x,c.y,radius,radius,0.f,start,angle,true);
            g.setColour(juce::Colour(0xffaeb9c4));g.strokePath(active,juce::PathStrokeType(1.5f));
        }
        const float body=side*.37f;
        g.setColour(juce::Colour(0xff08090a));g.fillEllipse(circle(body+1.5f));
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff626970),c.x,c.y-body,
                                              juce::Colour(0xff24282d),c.x,c.y+body,false));
        g.fillEllipse(circle(body));
        g.setColour(juce::Colour(0xff838a92));g.drawEllipse(circle(body),.8f);
        g.setColour(juce::Colour(0xff383e45));g.fillEllipse(circle(body*.77f));
        const auto at=[&](float r){return juce::Point<float>{c.x+std::sin(angle)*r,c.y-std::cos(angle)*r};};
        g.setColour(juce::Colour(0xffe6edf2));g.drawLine(juce::Line<float>{at(body*.24f),at(body*.82f)},2.f);
    }
};
void styleLabel(juce::Label& label) {
    label.setFont(juce::FontOptions(12.5f));
    label.setJustificationType(juce::Justification::centred);
    label.setColour(juce::Label::textColourId,muted);
    label.setBorderSize(juce::BorderSize<int>(0));
}
void placeControl(juce::Label& label,juce::Slider& control,int x,int y) {
    label.setBounds(x,y,cellWidth,labelHeight);
    control.setBounds(x+(cellWidth-controlWidth)/2,y+labelHeight,controlWidth,controlHeight);
}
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

class Row final : public juce::Component, public juce::DragAndDropTarget {
    Processor& processor;
    RowInfo info;
    const unsigned epoch, layoutRevision;
    juce::Viewport& viewport;
    bool dropHover=false;
    juce::Label title;
    juce::TextButton grip{""},remove{"Remove"};
    juce::TextButton bypass{"Bypass"},preset{"Preset"};
    std::unique_ptr<juce::FileChooser> presetChooser;
    struct Cell { std::unique_ptr<juce::Label> label; std::unique_ptr<Control> control; };
    std::vector<Cell> cells;
    std::array<float,26> meter{};
    void presetError(const juce::String& message){
        juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,"Effect preset",message);
    }
    void choosePresetFile(bool saving){
        presetChooser=std::make_unique<juce::FileChooser>(saving?"Save effect preset":"Load effect preset",juce::File{},"*.mdafx");
        presetChooser->launchAsync(juce::FileBrowserComponent::canSelectFiles|
            (saving?juce::FileBrowserComponent::saveMode:juce::FileBrowserComponent::openMode),
            [safe=juce::Component::SafePointer<Row>(this),saving](const auto& chooser){
            if(!safe||safe->processor.parameterEpoch()!=safe->epoch)return;
            const auto path=chooser.getResult();
            if(path==juce::File{})return;
            if(!path.hasFileExtension("mdafx")){safe->presetError("Choose a filename ending in .mdafx.");return;}
            effect_preset::Values values{};
            bool ok=false;
            try {
                if(saving){
                    if(safe->processor.captureEffectPreset(safe->info.type,safe->info.bank,safe->epoch,values)){
                        const auto bytes=effect_preset::encode(safe->info.type,values);
                        detail::RackFileTransaction io(path,RackSaveMode::createOnly);
                        ok=!bytes.empty()&&rack_file::replaceVerified(io,std::span<const std::uint8_t>(bytes));
                    }
                }else{
                    std::vector<std::uint8_t> bytes;
                    ok=detail::readSelectedRackBytes(path,60,bytes)&&effect_preset::decode(safe->info.type,bytes,values)
                        &&safe->processor.applyEffectPreset(safe->info.type,safe->info.bank,safe->epoch,values);
                }
            }catch(const std::bad_alloc&){}
            if(safe&&!ok)safe->presetError(saving?"Preset not saved. Choose a new filename; existing files are never overwritten.":"Invalid or incompatible effect preset, or effect no longer available.");
        });
    }
    void showPresets(){
        juce::PopupMenu menu;
        menu.addItem(1,"Default");
        juce::PopupMenu factory;
        for(std::size_t i=0;i<std::size(effect_preset::factory);++i)
            if(effect_preset::factory[i].type==info.type)factory.addItem(int(i+10),string(effect_preset::factory[i].name));
        if(factory.getNumItems()>0)menu.addSubMenu("Factory Presets",factory);
        menu.addSeparator();menu.addItem(2,"Save Preset...");menu.addItem(3,"Load Preset...");
        menu.showMenuAsync(juce::PopupMenu::Options{}.withTargetComponent(&preset),
            [safe=juce::Component::SafePointer<Row>(this)](int id){
                if(!safe||id==0||safe->processor.parameterEpoch()!=safe->epoch)return;
                if(id==2||id==3){safe->choosePresetFile(id==2);return;}
                auto values=safe->info.defaults;
                if(id>=10&&std::size_t(id-10)<std::size(effect_preset::factory)){
                    const auto& entry=effect_preset::factory[id-10];
                    if(entry.type!=safe->info.type)return;
                    values=entry.values;
                }else if(id!=1)return;
                if(!safe->processor.applyEffectPreset(safe->info.type,safe->info.bank,safe->epoch,values)&&safe)
                    safe->presetError("Effect preset could not be applied.");
            });
    }
public:
    Row(Processor& p,RowInfo row,unsigned expected,unsigned rev,juce::Viewport& v)
        :processor(p),info(row),epoch(expected),layoutRevision(rev),viewport(v) {
        const auto* definition=describe(info.type);
        title.setText(string(definition->name)+"  ·  "+juce::String(info.bank+1),
                      juce::dontSendNotification);
        title.setFont(juce::FontOptions(15.f,juce::Font::bold));
        title.setBorderSize(juce::BorderSize<int>(0));
        title.setJustificationType(juce::Justification::centredLeft);
        title.setColour(juce::Label::textColourId,text);
        addAndMakeVisible(title);
        grip.setMouseCursor(juce::MouseCursor::DraggingHandCursor);
        grip.addMouseListener(this,false);
        grip.setTooltip("Drag to reorder effect");
        const auto prefix="mda-row-"+juce::String(info.bank)+"-";
        title.setComponentID(prefix+"title");
        grip.setComponentID(prefix+"grip");
        remove.setComponentID(prefix+"remove");bypass.setComponentID(prefix+"bypass");preset.setComponentID(prefix+"preset");
        for(auto* button : {&grip,&remove,&bypass,&preset}) {styleAction(*button);addAndMakeVisible(button);}
        styleBypass(bypass);
        preset.setEnabled(effect_preset::count(info.type)>0);
        preset.onClick=[this]{showPresets();};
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
            styleLabel(*cell.label);
            cell.label->setComponentID("mda-label-"+juce::String(parameterIndex(info.bank,k)));
            cell.control->setTitle(string(definition->parameters[k]));
            addAndMakeVisible(*cell.label);
            addAndMakeVisible(*cell.control);
            cells.push_back(std::move(cell));
        }
        sync();
    }
    ~Row() override { grip.removeMouseListener(this); }
    void mouseDrag(const juce::MouseEvent& event) override {
        if(event.originalComponent!=&grip||!event.mods.isLeftButtonDown()
           ||event.getDistanceFromDragStart()<=4)return;
        if(auto* container=juce::DragAndDropContainer::findParentDragContainerFor(this))
            if(!container->isDragAndDropActive())
                container->startDragging("mda-row-"+juce::String(info.bank),this);
    }
    bool isInterestedInDragSource(const SourceDetails& details) override {
        const auto* source=dynamic_cast<Row*>(details.sourceComponent.get());
        return source&&source->getParentComponent()==getParentComponent()
            && &source->processor==&processor&&source->epoch==epoch
            && source->layoutRevision==layoutRevision&&processor.parameterEpoch()==epoch
            &&details.description.toString()=="mda-row-"+juce::String(source->info.bank);
    }
    void itemDragEnter(const SourceDetails& details) override {
        dropHover=isInterestedInDragSource(details)&&details.sourceComponent.get()!=this;repaint();
    }
    void itemDragMove(const SourceDetails& details) override {
        if(!isInterestedInDragSource(details))return;
        const auto point=viewport.getLocalPoint(this,details.localPosition);
        viewport.autoScroll(point.x,point.y,36,14);
    }
    void itemDragExit(const SourceDetails&) override {dropHover=false;repaint();}
    void itemDropped(const SourceDetails& details) override {
        dropHover=false;repaint();
        if(!isInterestedInDragSource(details))return;
        const auto* source=static_cast<Row*>(details.sourceComponent.get());
        processor.moveTo(source->info.bank,info.bank,epoch,layoutRevision);
    }
    int preferredHeight() const noexcept {
        if(info.type==Fx::SpecMeter)return 116;
        return cellTop+cellRowHeight*static_cast<int>((cells.size()+cellsPerRow-1)/cellsPerRow)+4;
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
        g.setColour(dropHover?red:edge);
        g.drawRoundedRectangle(body,5.f,dropHover?2.f:1.f);
        g.setColour(edge.withAlpha(.55f));
        g.drawHorizontalLine(36,float(rowInset),float(getWidth()-rowInset));
        if(info.type!=Fx::SpecMeter)return;
        g.setColour(canvas);
        g.fillRoundedRectangle(12.f,42.f,float(getWidth()-24),62.f,3.f);
        g.setColour(edge.withAlpha(.45f));
        for(int y:{52,77,102})g.drawHorizontalLine(y,20.f,float(getWidth()-20));
        const float bar=float(getWidth()-40)/26.f;
        for(unsigned i=0;i<26;++i) {
            const float db=juce::Decibels::gainToDecibels(meter[i],-70.f);
            const float value=std::clamp((db+70.f)/70.f,0.f,1.f);
            g.setColour(i<13?red:juce::Colour(0xffd69a60));
            g.fillRect(20.f+float(i)*bar,102.f-53.f*value,bar-3.f,53.f*value);
        }
    }
    void resized() override {
        auto header=getLocalBounds().removeFromTop(38).reduced(rowInset,5);
        for(auto* action:{&remove,&bypass,&preset}){
            action->setBounds(header.removeFromRight(actionWidth).withHeight(actionHeight));
            header.removeFromRight(actionGap);
        }
        grip.setBounds(header.removeFromLeft(22).withHeight(actionHeight));
        header.removeFromLeft(actionGap);
        title.setBounds(header);
        for(std::size_t n=0;n<cells.size();++n)
            placeControl(*cells[n].label,*cells[n].control,
                         rowInset+int(n%cellsPerRow)*cellStride,
                         cellTop+int(n/cellsPerRow)*cellRowHeight);
    }
};

class Canvas final : public juce::Component {
    std::unique_ptr<juce::Drawable> logo;
public:
    Canvas() {
        logo=juce::Drawable::createFromImageData(MdaVisualAssets::mda_logo_svg,
                                                  MdaVisualAssets::mda_logo_svgSize);
        setComponentID(logo?"mda-canvas-branded":"mda-canvas-logo-missing");
    }
    void paint(juce::Graphics& g) override {
        // Subtle diagonal brushed-metal treatment; vector-only, no bitmap
        // allocation or reflection competing with the controls.
        g.fillAll(juce::Colour(0xff111316));
        g.setColour(juce::Colour(0xff191b1e));
        for(int x=-getHeight();x<getWidth();x+=7)
            g.drawLine(float(x),0.f,float(x+getHeight()),float(getHeight()),1.f);
        g.setColour(panel);
        g.fillRoundedRectangle(12.f,10.f,880.f,104.f,5.f);
        g.setColour(edge);
        g.drawRoundedRectangle(12.f,10.f,880.f,104.f,5.f,1.f);
        g.setColour(edge.withAlpha(.55f));
        g.drawVerticalLine(674,18.f,106.f);
        if(logo)logo->drawWithin(g,{24.f,17.f,84.f,42.f},juce::RectanglePlacement::centred,1.f);
        g.setColour(text);
        g.setFont(juce::FontOptions(23.f,juce::Font::bold));
        g.drawText("MDA RetroRack",118,15,550,30,juce::Justification::centred);
        g.setColour(muted);
        g.setFont(juce::FontOptions(12.f));
        g.drawText("35 EFFECTS  /  STEREO RACK",118,44,550,16,juce::Justification::centred);
    }
};

class Editor final : public juce::AudioProcessorEditor, private juce::Timer, public juce::DragAndDropContainer {
    Processor& processor;
    RackLook look;
    Canvas content;
    juce::Viewport viewport;
    juce::Component list;
    juce::TextButton add{"Add Effect"},load{"Load Rack"},save{"Save Rack"};
    juce::TextButton bypass{"Bypass"};
    juce::TextButton output{"OUT --"};
    juce::Label status,masterLabel,trimLabel;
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
            placeControl(masterLabel,*master,globalMasterX,globalLabelY);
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
            placeControl(trimLabel,*trim,globalTrimX,globalLabelY);
            const juce::ScopedValueSetter scoped(applySize,true);
            setSize(view.width,juce::roundToInt(float(view.width)*initialHeight/initialWidth));
        }
        if(revision!=view.revision) {
            revision=view.revision;
            rows.clear();
            int y=0;
            const int w=viewport.getWidth()-viewport.getScrollBarThickness()-2;
            for(std::size_t i=0;i<view.count;++i) {
                auto row=std::make_unique<Row>(processor,view.rows[i],epoch,view.revision,viewport);
                const auto h=row->preferredHeight();
                row->setBounds(0,y,w,h);
                list.addAndMakeVisible(*row);
                rows.push_back(std::move(row));
                y+=h+8;
            }
            list.setSize(w,juce::jmax(1,y));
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
        setLookAndFeel(&look);
        setComponentID("mda-editor-graphite");
        addAndMakeVisible(content);
        content.setSize(initialWidth,initialHeight);
        load.setComponentID("mda-header-load");save.setComponentID("mda-header-save");
        output.setComponentID("mda-header-output");bypass.setComponentID("mda-header-bypass");
        for(auto* button : {&load,&save,&bypass}){styleAction(*button);content.addAndMakeVisible(button);}
        styleBypass(bypass);styleAction(output);styleAction(add);
        styleLabel(masterLabel);styleLabel(trimLabel);
        masterLabel.setComponentID("mda-label-"+juce::String(masterIndex));
        trimLabel.setComponentID("mda-label-"+juce::String(trimIndex));
        masterLabel.setText("Master Mix",juce::dontSendNotification);
        trimLabel.setText("Output Trim",juce::dontSendNotification);
        content.addAndMakeVisible(masterLabel);content.addAndMakeVisible(trimLabel);
        content.addAndMakeVisible(status);
        status.setFont(juce::FontOptions(12.5f));
        status.setColour(juce::Label::textColourId,text);
        content.addAndMakeVisible(output);
        output.setBounds(244,headerButtonY,actionWidth,actionHeight);
        output.setTooltip("Last callback sample peak. OVER is latched until clicked. No output limiting.");
        output.onClick=[this]{processor.acknowledgeOutputWarnings();};
        content.addAndMakeVisible(viewport);
        status.setBounds(16,570,880,24);
        viewport.setBounds(12,124,896,445);
        viewport.setViewedComponent(&list,false);
        viewport.setScrollBarThickness(14);
        viewport.setScrollBarsShown(true,false);
        add.setComponentID("mda-add-effect");
        content.addAndMakeVisible(add);
        add.setBounds(464,headerButtonY,actionWidth,actionHeight);
        load.setBounds(24,headerButtonY,actionWidth,actionHeight);
        save.setBounds(134,headerButtonY,actionWidth,actionHeight);
        bypass.setBounds(354,headerButtonY,actionWidth,actionHeight);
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
                menu.addItem(int(i+1),effects[i].type==Fx::Ambience?juce::String("Ambience (Reverb)"):string(effects[i].name));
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
    ~Editor() override { stopTimer(); viewport.setViewedComponent(nullptr,false); setLookAndFeel(nullptr); }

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
