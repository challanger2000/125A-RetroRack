#pragma once
#include "Plugin.hpp"
namespace retrorack::plugin {
class Editor final : public juce::AudioProcessorEditor, private juce::Timer, private juce::ChangeListener, public juce::DragAndDropContainer {
    class KnobLook;
    class Row;
    class Canvas final : public juce::Component {
        Editor& owner_;
    public:
        explicit Canvas(Editor& owner):owner_(owner){}
        void paint(juce::Graphics& g) override {owner_.paintCanvas(g);}
    };
    Processor& proc_;
    // Owned by this editor, destroyed after its child components and before
    // JUCE's window system is released. Never retain a process-static image.
    const juce::Image bodyTile_,faceTile_;
    void fillMetal(juce::Graphics&,bool faceplate) const;
    Canvas content_{*this};
    void paintCanvas(juce::Graphics&);
    std::unique_ptr<KnobLook> look_;
    std::unique_ptr<juce::Drawable> logo_;
    juce::Component list_;
    juce::Viewport viewport_;
    juce::TextButton add_{"+ Add Effect"},save_{"Save Chain"},load_{"Load Chain"};
    class MasterSlider final:public juce::Slider {
    public:
        std::function<void()> onSynchronousChange;
        void valueChanged()override{if(onSynchronousChange)onSynchronousChange();}
    } master_;
    std::optional<unsigned> masterGestureEpoch_;
    juce::Label status_;
    juce::TextButton recover_{"Recover"};
    unsigned seenRecallEpoch_=0,visibleEpoch_=0;
    bool suppressResizeDirty_=true;
    std::vector<std::unique_ptr<Row>> rows_;
    RackState visible_;
    std::unique_ptr<juce::FileChooser> chooser_;
    void rebuild(const RackState&,unsigned epoch);
    void layoutRows();
    void timerCallback() override;
    void changeListenerCallback(juce::ChangeBroadcaster*) override;
    void applyPendingZoom();
    void addMenu();
    void chooseFile(bool save);
public:
    explicit Editor(Processor&);
    ~Editor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
};
}
