#include "Processor.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <thread>
#include <X11/Xlib.h>
#include <cmath>
#include <cstdio>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string>

using namespace mda_rack;
using namespace mda_rack::plugin;

static void require(bool condition, const char* message) {
    if (!condition)
        throw std::runtime_error(message);
}

template <class T, class Match>
static T* find(juce::Component& component, Match matches) {
    if (auto* typed = dynamic_cast<T*>(&component); typed && matches(*typed))
        return typed;
    for (auto* child : component.getChildren())
        if (auto* result = find<T>(*child, matches))
            return result;
    return nullptr;
}

static juce::Slider& slider(juce::Component& root, unsigned index) {
    auto* value = find<juce::Slider>(root, [&](auto& c) {
        return c.getComponentID() == "mda-param-" + juce::String(index);
    });
    require(value, "slider component absent");
    return *value;
}

static juce::Button& button(juce::Component& root, const juce::String& text) {
    auto* value = find<juce::Button>(root, [&](auto& c) { return c.getButtonText() == text; });
    require(value, "button component absent");
    return *value;
}

static void ctrlClick(juce::Slider& control) {
    const auto now = juce::Time::getCurrentTime();
    const auto location = control.getLocalBounds().getCentre().toFloat();
    juce::MouseEvent event(juce::Desktop::getInstance().getMainMouseSource(), location,
        juce::ModifierKeys(juce::ModifierKeys::ctrlModifier | juce::ModifierKeys::leftButtonModifier),
        0.f, 0.f, 0.f, 0.f, 0.f, &control, &control, now, location, now, 1, false);
    control.mouseDown(event);
}

struct Changes final : juce::AudioProcessorParameter::Listener {
    unsigned started{}, finished{}, edits{};
    void parameterValueChanged(int, float) override { ++edits; }
    void parameterGestureChanged(int, bool start) override {
        if (start) ++started;
        else ++finished;
    }
};

static void verifyResets() {
    unsigned resets = 0;
    for (const auto& effect : effects) {
        auto processor = std::make_unique<Processor>();
        require(processor->add(effect.type, processor->parameterEpoch()), "default test add");
        const auto initial = processor->view().rows[0].defaults;
        auto editor = std::unique_ptr<juce::AudioProcessorEditor>(processor->createEditorAndMakeActive());
        editor->setVisible(true);
        for (unsigned k = 0; k < effect.parameters.size() && !effect.parameters[k].empty(); ++k) {
            const auto idx = parameterIndex(0, k);
            auto& lane = processor->parameter(idx);
            const auto substitute = initial[k] == .25f ? .75f : .25f;
            require(processor->editParameter(idx, processor->parameterEpoch(), substitute), "default test alternate");
            Changes notification;
            lane.addListener(&notification);
            ctrlClick(slider(*editor, idx));
            lane.removeListener(&notification);
            require(lane.getValue() == initial[k], "Ctrl-click exact stored default");
            require(notification.started == 1 && notification.finished == 1 && notification.edits == 1,
                    "Ctrl-click exactly one completed change gesture");
            ++resets;
        }
    }
    require(resets == 211, "default reset fixture coverage");
    std::printf("GUI_EXACT_CTRL_RESET controls=%u source_declared_defaults\n", resets);
}

static void checkHit(juce::AudioProcessorEditor& editor, juce::Component& target) {
    const auto position = editor.getLocalPoint(&target, target.getLocalBounds().getCentre());
    for (auto* hit = editor.getComponentAt(position); hit; hit = hit->getParentComponent())
        if (hit == &target)
            return;
    throw std::runtime_error("scaled child hit test resolved elsewhere");
}

static void verifyResize() {
    Processor processor;
    require(processor.add(Fx::Vocoder, processor.parameterEpoch()), "resize test add");
    auto editor = std::unique_ptr<juce::AudioProcessorEditor>(processor.createEditorAndMakeActive());
    editor->setVisible(true);
    juce::MemoryBlock preset;
    for (const int width : {552, 920, 1380}) {
        editor->setSize(width, juce::roundToInt(width * 600. / 920.));
        checkHit(*editor, slider(*editor, parameterIndex(0, 0)));
        checkHit(*editor, button(*editor, "Save Rack"));
        checkHit(*editor, button(*editor, "Add Effect"));
        require(processor.view().width == width, "width persisted");
        if (width == 552)
            require(processor.saveProjectState(preset), "save narrow preset");
    }
    juce::MemoryBlock state;
    require(processor.saveProjectState(state), "save resized project");
    const auto ticket = processor.beginPresetRecall(processor.parameterEpoch());
    require(ticket && processor.loadPreset(preset, ticket) && processor.view().width == 1380,
            "narrow preset keeps current wide editor size");
    editor.reset();
    Processor fresh;
    require(fresh.restoreProjectState(state.getData(), int(state.getSize())), "resized project recall");
    auto reopened = std::unique_ptr<juce::AudioProcessorEditor>(fresh.createEditorAndMakeActive());
    reopened->setVisible(true);
    require(reopened->getWidth() == 1380 && reopened->getHeight() == 900, "reopen exact recalled dimensions");
    checkHit(*reopened, slider(*reopened, parameterIndex(0, 0)));
    std::printf("GUI_RESIZE_GEOMETRY widths=552,920,1380 transformed_hits=10 recalled=1380x900 preset_kept_width=1\n");
}

static void tickEditor() {
    std::this_thread::sleep_for(std::chrono::milliseconds(65));
    juce::Timer::callPendingTimersSynchronously();
}

static void verifyGraphActions() {
    Processor processor;
    require(processor.add(Fx::Vocoder, processor.parameterEpoch()), "graph test first add");
    require(processor.add(Fx::Overdrive, processor.parameterEpoch()), "graph test second add");
    auto editor = std::unique_ptr<juce::AudioProcessorEditor>(processor.createEditorAndMakeActive());
    editor->setVisible(true);
    auto& first = *slider(*editor, parameterIndex(0, 0)).getParentComponent();
    require(!button(first, "Up").isEnabled(), "first row upward command disabled");
    button(first, "Down").onClick();
    auto current = processor.view();
    require(current.count == 2 && current.rows[0].bank == 1 && current.rows[1].bank == 0,
            "down moves first module, preserving bank IDs");
    tickEditor();
    auto& moved = *slider(*editor, parameterIndex(0, 0)).getParentComponent();
    require(!button(moved, "Down").isEnabled(), "last row downward command disabled");
    auto* bypass = dynamic_cast<juce::ToggleButton*>(&button(moved, "Bypass"));
    require(bypass, "module bypass toggle");
    const auto lane = parameterIndex(0, controls);
    bypass->setToggleState(true, juce::sendNotificationSync);
    require(processor.parameter(lane).getValue() == 1.f && processor.parameter(bypassIndex).getValue() == 0.f,
            "module bypass modifies only intended bypass lane");
    button(moved, "Remove").onClick();
    current = processor.view();
    require(current.count == 1 && current.rows[0].bank == 1, "remove uses stable id, not display position");
    tickEditor();
    require(!find<juce::Slider>(*editor, [](auto& c) { return c.getComponentID() == "mda-param-2"; }),
            "removed row gone on refresh");
    std::printf("GUI_GRAPH_ACTIONS reorder=1 remove=1 module_bypass=1 boundary_guards=2\n");
}

static void verifyPeak() {
    Processor processor;
    auto editor = std::unique_ptr<juce::AudioProcessorEditor>(processor.createEditorAndMakeActive());
    editor->setVisible(true);
    processor.prepareToPlay(48000., 128);
    require(processor.readyForAudio(), "peak test prepared");
    juce::AudioBuffer<float> buffer(2, 128);
    juce::MidiBuffer midi;
    for (int i = 0; i < 128; ++i) {
        buffer.setSample(0, i, 1.25f);
        buffer.setSample(1, i, -1.5f);
    }
    processor.processBlock(buffer, midi);
    for (int i = 0; i < 128; ++i)
        require(buffer.getSample(0, i) == 1.25f && buffer.getSample(1, i) == -1.5f,
                "output warning does not limit actual samples");
    tickEditor();
    button(*editor, "OUT 3.5 dBFS  OVER").onClick();
    require(processor.outputWarnings() == 0, "button clears actual overload latch");
    tickEditor();
    button(*editor, "OUT 3.5 dBFS");
    processor.releaseResources();
    std::printf("GUI_OUTPUT_WARNING exact_pcm_words=256 max_abs=1.5 displayed_db=3.5 cleared=1\n");
}

class DialogTrial final : private juce::Timer {
public:
    DialogTrial() : editor(processor.createEditorAndMakeActive()) {
        editor->setVisible(true);
        fixture = juce::File::getSpecialLocation(juce::File::tempDirectory)
            .getNonexistentChildFile("mda-gui-audit", "", true);
        require(fixture.createDirectory().wasOk(), "temporary dialog data directory");
        original = fixture.getChildFile("song.mdarack");
        selected = fixture.getChildFile("song.txt");
        constexpr std::string_view contents = "independent existing rack\n";
        require(original.replaceWithData(contents.data(), contents.size()), "seed same-stem file");
        require(original.loadFileAsString() == juce::String(contents.data()), "verify exact initial bytes");
        require(!selected.exists(), "selected original-extension file should be new");
        checkOverwriteControl = true;
        startTimer(100);
        button(*editor, "Save Rack").triggerClick();
    }
    ~DialogTrial() override {
        stopTimer();
        editor.reset();
        fixture.deleteRecursively();
    }
    int result = 2;

private:
    Processor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor;
    juce::File fixture, original, selected;
    unsigned ticks = 0;
    bool submitted = false;
    bool checkOverwriteControl = false;

    void stop(int code) {
        result = code;
        stopTimer();
        juce::MessageManager::getInstance()->stopDispatchLoop();
    }

    void timerCallback() override {
        try {
            if (++ticks > 80)
                throw std::runtime_error("file chooser response timeout");
            auto* modal = juce::Component::getCurrentlyModalComponent();
            if (submitted) {
                if (auto* warning = dynamic_cast<juce::AlertWindow*>(modal)) {
                    require(checkOverwriteControl, "unexpected overwrite warning for different extension");
                    require(original.loadFileAsString() == "independent existing rack\n",
                        "same-extension test must preserve file before approval");
                    button(*warning, "Cancel").triggerClick();
                    submitted = false;
                    checkOverwriteControl = false;
                    std::printf("GUI_FILE_DIALOG_CONTROL existing_selected_file=confirmation\n");
                    return;
                }
                if (!modal && !checkOverwriteControl) {
                    const bool originalPreserved = original.loadFileAsString() == "independent existing rack\n";
                    juce::MemoryBlock actual, expected;
                    require(original.loadFileAsData(actual) && processor.saveProjectState(expected), "read saved fixture");
                    const bool overwrittenByProductState = actual == expected;
                    std::printf("GUI_FILE_DIALOG selected=song.txt selected_exists=%d confirmed_path=song.txt actual_path=song.mdarack existing_preserved=%d matches_rack_state=%d\n",
                        selected.exists(), originalPreserved, overwrittenByProductState);
                    require(originalPreserved || overwrittenByProductState, "unexpected different-extension outcome");
                    stop(originalPreserved ? 0 : 1);
                }
                return;
            }
            auto* dialog = dynamic_cast<juce::FileChooserDialogBox*>(modal);
            if (!dialog)
                return;
            auto* browser = find<juce::FileBrowserComponent>(*dialog, [](auto&) { return true; });
            require(browser, "JUCE browser child");
            browser->setRoot(fixture);
            browser->setFileName(checkOverwriteControl ? "song.mdarack" : "song.txt");
            require(browser->getSelectedFile(0) == (checkOverwriteControl ? original : selected),
                "chooser exposes intended exact path");
            require(browser->currentFileIsValid(), "chooser accepts typed extension");
            button(*dialog, browser->getActionVerb()).triggerClick();
            submitted = true;
        } catch (const std::exception& error) {
            std::fprintf(stderr, "GUI_DIALOG_HARNESS_ERROR %s\n", error.what());
            stop(2);
        }
    }
};

int main(int argc, char** argv) {
    auto display = std::unique_ptr<Display, decltype(&XCloseDisplay)>(XOpenDisplay(nullptr), XCloseDisplay);
    if (!display) {
        std::fprintf(stderr, "GUI_HARNESS_ERROR missing X11 display\n");
        return 2;
    }
    for (const char* name : {"WM_PROTOCOLS", "WM_TAKE_FOCUS", "WM_DELETE_WINDOW", "WM_CHANGE_STATE", "WM_STATE",
        "_NET_WM_PING", "_NET_WM_WINDOW_TYPE", "_NET_WM_STATE", "_NET_WM_STATE_HIDDEN",
        "_NET_WM_STATE_MAXIMIZED_HORZ", "_NET_WM_STATE_MAXIMIZED_VERT", "_NET_FRAME_EXTENTS",
        "_NET_WORKAREA", "_MOTIF_WM_HINTS", "_WIN_HINTS", "KWM_WIN_DECORATION",
        "_KDE_NET_WM_WINDOW_TYPE_OVERRIDE", "_NET_WM_ALLOWED_ACTIONS",
        "_NET_WM_WINDOW_TYPE_NORMAL", "_NET_WM_WINDOW_TYPE_COMBO"})
        XInternAtom(display.get(), name, False);
    juce::ScopedJuceInitialiser_GUI gui;
    try {
        if (argc == 2 && std::string(argv[1]) == "file") {
            DialogTrial trial;
            juce::MessageManager::getInstance()->runDispatchLoop();
            return trial.result;
        }
        verifyResets();
        verifyResize();
        verifyGraphActions();
        verifyPeak();
        return 0;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "GUI_INDEPENDENT_FAIL %s\n", error.what());
        return 2;
    }
}
