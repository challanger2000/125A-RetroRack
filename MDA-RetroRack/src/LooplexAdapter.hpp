#pragma once
#include "../research/portable-pilot/LooplexDSP.hpp"
#include <array>
#include <new>

namespace mda_rack {
class LooplexAdapter {
    std::array<float, 7> parameters{0.f, 0.f, 0.f, 1.f, .5f, 1.f, 1.f};
    mda_loop::Loop loop;
    unsigned allocatedRate{};
    bool good{true};
    unsigned seconds() const noexcept {
        return static_cast<unsigned>(10.5f + 190.f * parameters[0]);
    }

public:
    explicit LooplexAdapter(float) noexcept {}

    // Called only during non-audio preparation of a replacement instance.
    bool prepare(float rate) {
        const auto requested = static_cast<unsigned>(rate);
        if (allocatedRate != requested) {
            if (!loop.prepare(requested, 200))
                return false;
            allocatedRate = requested;
        }
        reset();
        return true;
    }

    void reset() noexcept {
        good = loop.clear(seconds());
        loop.controls(parameters[3], parameters[4], parameters[5], parameters[6]);
        // Allocated loop audio is session runtime state. No record edge is replayed here.
    }

    void finishRecall() noexcept { reset(); }
    void setParameter(int index, float value) noexcept {
        const auto i = static_cast<std::size_t>(index);
        const auto past = parameters[i];
        parameters[i] = value;
        if (i == 1 && std::abs(value - past) > .1f)
            reset();
        if (i == 2 && (past > .5f) != (value > .5f))
            loop.record(value > .5f);
        if (i >= 3)
            loop.controls(parameters[3], parameters[4], parameters[5], parameters[6]);
    }

    // Exclusive non-audio ownership only. The caller must copy the view
    // before allowing rendering, and restore after applying configuration.
    mda_loop::RecordedPcm recordedPcm() const noexcept { return loop.recordedPcm(); }
    bool restoreRecordedPcm(mda_loop::RecordedPcm saved) noexcept {
        if (!loop.restoreRecordedPcm(saved)) return false;
        good = true;
        return true;
    }

    bool finite() const noexcept { return good; }
    std::size_t length() const noexcept { return loop.length(); }
    void processReplacing(const float** in, float** out, int frames) noexcept {
        const auto n = static_cast<std::size_t>(frames);
        good = loop.render({in[0], n}, {in[1], n}, {out[0], n}, {out[1], n});
    }
};
}
