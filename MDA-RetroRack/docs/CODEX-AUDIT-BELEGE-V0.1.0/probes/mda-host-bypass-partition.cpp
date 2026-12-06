#include "mda-host-loader-audit.hpp"
namespace {
constexpr int disengage = 512, reengage = 1536, total = 2048;
using Pcm = std::array<float, 2 * total>;
Stream ringProject() {
    Stream s;
    encode32(s, magic);
    encode32(s, 920);
    encodeFloat(s, 1.f);
    encodeFloat(s, 0.f);
    encode32(s, 1);
    encode32(s, 1);
    s.data.push_back(1); // RingMod
    s.data.push_back(0);
    for (unsigned k = 0; k < 14; ++k)
        encodeFloat(s, k == 0 ? .0625f : 0.f);
    encode32(s, crc32(s.data));
    return s;
}
Pcm render(const char* module, double rate, int32 mode, int32 blockLength, bool useBypass) {
    Host host(module);
    const auto restored = ringProject();
    require(host.recall(restored), "RingMod project restore");
    host.start(rate, mode);
    Queue gate;
    bool found = false;
    for (const auto& entry : host.metadata)
        if (std::u16string_view(entry.title) == u"Slot 1 Bypass") {
            gate.id = entry.id;
            found = true;
        }
    require(found, "bank bypass lane exposed");
    Changes changes;
    changes.queues = {&gate};
    Pcm pcm{};
    std::array<float, 512> left{}, right{}, resultLeft{}, resultRight{};
    left.fill(.25f);
    right.fill(-.125f);
    float* inputs[] = {left.data(), right.data()};
    float* outputs[] = {resultLeft.data(), resultRight.data()};
    AudioBusBuffers from{}, to{};
    from.numChannels = to.numChannels = 2;
    from.channelBuffers32 = inputs;
    to.channelBuffers32 = outputs;
    ProcessContext context{};
    context.state = ProcessContext::kPlaying;
    context.sampleRate = rate;
    for (int32 at = 0; at < total; at += blockLength) {
        resultLeft.fill(std::numeric_limits<float>::quiet_NaN());
        resultRight.fill(std::numeric_limits<float>::quiet_NaN());
        context.projectTimeSamples = at;
        ProcessData d{};
        d.numSamples = blockLength;
        d.numInputs = d.numOutputs = 1;
        d.inputs = &from;
        d.outputs = &to;
        d.processMode = mode;
        d.processContext = &context;
        if (useBypass && (at == disengage || at == reengage)) {
            gate.points = {{0, at == disengage ? 1. : 0.}};
            d.inputParameterChanges = &changes;
        }
        require(host.audio->process(d) == kResultOk, "realtime/offline RingMod block");
        for (int i = 0; i < blockLength; ++i) {
            require(std::isfinite(resultLeft[i]) && std::isfinite(resultRight[i]), "RingMod must write finite PCM");
            pcm[2 * (at + i)] = resultLeft[i];
            pcm[2 * (at + i) + 1] = resultRight[i];
        }
    }
    require(host.state().data == restored.data, "final project equals initial");
    host.close();
    return pcm;
}
}
int main(int argc, char** argv) {
    try {
        require(argc == 2, "usage: mda-host-bypass-partition /path/to/125A MDA RetroRack.so");
        unsigned failed = 0;
        for (const double rate : {44100., 48000., 88200., 96000.}) {
            const auto realtime64 = render(argv[1], rate, kRealtime, 64, true);
            const auto offline512 = render(argv[1], rate, kOffline, 512, true);
            const auto offline64 = render(argv[1], rate, kOffline, 64, true);
            const auto realtime512 = render(argv[1], rate, kRealtime, 512, true);
            const auto active64 = render(argv[1], rate, kRealtime, 64, false);
            const auto active512 = render(argv[1], rate, kOffline, 512, false);
            require(realtime64 == offline64 && realtime512 == offline512,
                    "same-block mode controls should be bit-identical");
            require(active64 == active512, "without bypass, partition control should be bit-identical");
            require(std::equal(realtime64.begin(), realtime64.begin() + 2 * reengage, offline512.begin()),
                    "PCM must agree through the disengaged interval");
            for (int at = disengage + 512; at < reengage; ++at)
                require(realtime64[at * 2] == .25f && realtime64[at * 2 + 1] == -.125f,
                        "unconditional unity dry after bypass ramp");
            int unequal = 0;
            float peak = 0.f;
            for (int at = 2 * reengage; at < 2 * total; ++at) {
                unequal += realtime64[at] != offline512[at];
                peak = std::max(peak, std::abs(realtime64[at] - offline512[at]));
            }
            const auto zeroStep = int(std::floor(rate * .005));
            std::printf("RingMod rate=%.0f bypass slew=%d short-block DSP advances=%d long-block advances=512; reenable differing words=%d/1024 peak_fs=%.9g %s\n",
                        rate, zeroStep, ((zeroStep + 63) / 64) * 64, unequal, peak, unequal ? "FAIL" : "PASS");
            failed += unequal != 0;
        }
        return failed ? 1 : 0;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "fixture error: %s\n", e.what());
        return 2;
    }
}
