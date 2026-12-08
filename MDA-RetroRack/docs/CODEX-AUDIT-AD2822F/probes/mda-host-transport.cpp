#include "mda-host-loader-audit.hpp"

struct Render {
    std::array<float, 128> left{}, right{}, outLeft{}, outRight{};
    float* inputs[2] = {left.data(), right.data()};
    float* outputs[2] = {outLeft.data(), outRight.data()};
    AudioBusBuffers from{}, to{};
    ProcessData data{};

    explicit Render(ProcessContext* context, IParameterChanges* edits = nullptr) {
        left.fill(.25f);
        right.fill(-.5f);
        outLeft.fill(321.f);
        outRight.fill(321.f);
        from.numChannels = to.numChannels = 2;
        from.channelBuffers32 = inputs;
        to.channelBuffers32 = outputs;
        data.numSamples = int32(left.size());
        data.numInputs = data.numOutputs = 1;
        data.inputs = &from;
        data.outputs = &to;
        data.processContext = context;
        data.inputParameterChanges = edits;
    }

    bool gain(double expected) const {
        for (std::size_t i = 0; i < left.size(); ++i)
            if (!std::isfinite(outLeft[i]) || !std::isfinite(outRight[i])
                || std::abs(outLeft[i] - .25 * expected) > 2.e-6
                || std::abs(outRight[i] + .5 * expected) > 2.e-6)
                return false;
        return true;
    }
};

enum class Transition { samePlaying, missingFlush, missingAudio, rejectedStop, explicitStop, lifecycleStop };

bool transportCase(const char* module, double rate, Transition transition) {
    Host host(module);
    require(host.recall(project(.5f, .5f)), "original unity gain project");
    host.start(rate);
    ProcessContext playing{};
    playing.sampleRate = rate;
    playing.state = ProcessContext::kPlaying;
    Render initial(&playing);
    require(host.audio->process(initial.data) == kResultOk && initial.gain(1.), "playing unity PCM");
    require(host.controller->setParamNormalized(host.lane, .25) == kResultOk
            && host.state().data == project(.5f, .5f).data,
            "playing controller write must remain cache-only before transition");

    ProcessContext stopped{};
    stopped.sampleRate = rate;
    const char* name = nullptr;
    Queue q;
    q.id = host.second;
    q.points = {{0, .5}};
    Changes edits;
    edits.queues = {&q};
    ProcessData flush{};
    flush.inputParameterChanges = &edits;
    bool expectProcessorEdit = false;
    switch (transition) {
        case Transition::samePlaying:
            name = "explicit-playing-flush";
            flush.processContext = &playing;
            require(host.audio->process(flush) == kResultOk, "valid playing flush accepted");
            break;
        case Transition::missingFlush:
            name = "optional-contextless-flush";
            require(host.audio->process(flush) == kResultOk, "valid contextless flush accepted");
            break;
        case Transition::missingAudio: {
            name = "optional-contextless-audio";
            Render audio(nullptr);
            require(host.audio->process(audio.data) == kResultOk && audio.gain(1.), "valid contextless audio accepted");
            break;
        }
        case Transition::rejectedStop: {
            name = "rejected-queue-with-stop-context";
            q.points = {{128, .75}};
            Render rejected(&stopped, &edits);
            require(host.audio->process(rejected.data) == kResultFalse && rejected.outLeft[0] == 321.f
                    && rejected.outRight[0] == 321.f,
                    "malformed queue rejected without remapping output");
            break;
        }
        case Transition::explicitStop:
            name = "valid-stopped-context";
            flush.processContext = &stopped;
            require(host.audio->process(flush) == kResultOk, "valid stopped flush accepted");
            expectProcessorEdit = true;
            break;
        case Transition::lifecycleStop:
            name = "setProcessing(false)";
            require(host.audio->setProcessing(false) == kResultOk, "lifecycle stop accepted");
            expectProcessorEdit = true;
            break;
    }
    require(host.controller->setParamNormalized(host.lane, .75) == kResultOk,
            "controller must accept later scalar update");
    const auto saved = host.state();
    const bool unityState = saved.data == project(.5f, .5f).data;
    const bool changedState = saved.data == project(.75f, .5f).data;
    require(unityState || changedState, "unrelated state changes");
    if (transition == Transition::lifecycleStop)
        require(host.audio->setProcessing(true) == kResultOk, "lifecycle resume accepted");
    Render resumed(&playing);
    require(host.audio->process(resumed.data) == kResultOk, "resumption callback accepted");
    const double expected = expectProcessorEdit ? std::sqrt(10.) : 1.;
    const bool ok = resumed.gain(expected) && (expectProcessorEdit ? changedState : unityState);
    std::printf("transport rate=%.0f transition=%s expected_L0=%.9g actual_L0=%.9g actual_R0=%.9g saved=%s %s\n",
                rate, name, .25 * expected, resumed.outLeft[0], resumed.outRight[0],
                unityState ? "original" : "mutated", ok ? "PASS" : "FAIL");
    host.close();
    return ok;
}

bool busFlushCase(const char* module) {
    Host host(module);
    require(host.recall(project(.5f, .5f)), "bus flush baseline");
    host.start();
    AudioBusBuffers input{}, output{};
    Queue q;
    q.id = host.lane;
    q.points = {{0, .75}};
    Changes changes;
    changes.queues = {&q};
    ProcessData flush{};
    flush.numInputs = flush.numOutputs = 1;
    flush.inputs = &input;
    flush.outputs = &output;
    flush.inputParameterChanges = &changes;
    const auto result = host.audio->process(flush);
    const bool saved = host.state().data == project(.75f, .5f).data;
    Render resumed(nullptr);
    require(host.audio->process(resumed.data) == kResultOk, "callback after zero-channel bus flush");
    const bool wetPcm = resumed.gain(std::sqrt(10.));
    bool ok = result == kResultOk && saved && wetPcm;
    std::printf("zero-channel bus-descriptor flush result=%d saved=%d left=%.9g %s\n",
                result, saved, resumed.outLeft[0], ok ? "PASS" : "FAIL");
    host.close();
    return ok;
}

int main(int argc, char** argv) {
    try {
        require(argc == 2, "usage: mda-host-transport /path/to/125A MDA RetroRack.so");
        unsigned passed = 0;
        unsigned failed = 0;
        const auto count = [&](bool ok) { if (ok) ++passed; else ++failed; };
        for (double rate : {44100., 48000., 88200., 96000.})
            for (auto scene : {Transition::samePlaying, Transition::missingFlush, Transition::missingAudio,
                               Transition::rejectedStop, Transition::explicitStop, Transition::lifecycleStop})
                count(transportCase(argv[1], rate, scene));
        count(busFlushCase(argv[1]));
        std::printf("independent host probe passed=%u failed=%u\n", passed, failed);
        return failed ? 1 : 0;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "fixture error: %s\n", e.what());
        return 2;
    }
}
