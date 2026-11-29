#pragma once
#include "Plugin.hpp"
namespace retrorack::plugin {
class Editor final : public juce::AudioProcessorEditor, private juce::Timer, public juce::DragAndDropContainer {
    class KnobLook;
    class Row;
    Processor& proc_;
    std::unique_ptr<KnobLook> look_;
    std::unique_ptr<juce::Drawable> logo_;
    juce::Component list_;
    juce::Viewport viewport_;
    juce::TextButton add_{"+ Add Effect"},save_{"Save Chain"},load_{"Load Chain"};
    juce::Slider master_;
    std::unique_ptr<juce::SliderParameterAttachment> masterAttachment_;
    juce::Label status_;
    std::vector<std::unique_ptr<Row>> rows_;
    RackState visible_;
    std::unique_ptr<juce::FileChooser> chooser_;
    void rebuild(const RackState&);
    void layoutRows();
    void timerCallback() override;
    void addMenu();
    void chooseFile(bool save);
public:
    explicit Editor(Processor&);
    ~Editor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
};
}
