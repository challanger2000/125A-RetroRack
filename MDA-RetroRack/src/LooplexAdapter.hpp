#pragma once
#include "../research/portable-pilot/LooplexSnapshotDSP.hpp"
#include <array>
#include <new>

namespace mda_rack {
class LooplexAdapter {
    std::array<float, 7> parameters{0.f, 0.f, 0.f, 1.f, .5f, 1.f, 1.f};
    mda_loop_snapshot::Loop loop;
    unsigned allocatedRate{};
    bool good{true};
    unsigned seconds() const noexcept {
        return static_cast<unsigned>(10.5f + 190.f * parameters[0]);
    }

public:
    using Snapshot = mda_loop_snapshot::Loop::Snapshot;
    explicit LooplexAdapter(float) noexcept {}

    // Called only during non-audio preparation of a replacement instance.
    bool prepare(float rate) {
        if (!std::isfinite(rate) || rate < 44100.f || rate > 96000.f || !loop.readyForExclusiveOperation())
            return false;
        const auto requested = static_cast<unsigned>(rate);
        if (allocatedRate != requested) {
            if (!loop.prepare(requested, 200))
                return false;
            allocatedRate = requested;
        }
        reset();
        return good;
    }

    void reset() noexcept {
        good = loop.clear(seconds());
        loop.controls(parameters[3], parameters[4], parameters[5], parameters[6]);
        // No record edge is replayed here. Project PCM is imported separately.
    }

    void finishRecall() noexcept { reset(); }
    // Same-rate host reactivation, exclusively owned by the lifecycle caller.
    // Unlike Reset or a new project, this does not erase the recording.
    void restartPlayback() noexcept { loop.restartPlayback(); good = true; }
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

    // Serialized control reader; service only by audio owner at a boundary
    // or an exclusive quiescent owner. All require a retained instance.
    bool requestSnapshot() noexcept { return loop.requestSnapshot(); }
    bool cancelSnapshot() noexcept { return loop.cancelSnapshot(); }
    bool serviceSnapshot() noexcept { return loop.serviceSnapshot(); }
    bool describeSnapshot(unsigned& rate,unsigned& seconds,std::size_t& frames) const noexcept {
        return loop.describeSnapshot(rate,seconds,frames);
    }
    bool writeSnapshotLE(unsigned rate,unsigned seconds,std::span<uint8_t> dest) const noexcept {
        return loop.writeSnapshotLE(rate,seconds,dest);
    }
    bool writeLiveLE(unsigned rate,unsigned seconds,std::span<uint8_t> dest) const noexcept {
        return loop.writeLiveLE(rate,seconds,dest);
    }
    bool copySnapshot(Snapshot& saved) const { return loop.copySnapshot(saved); }
    bool releaseSnapshot() noexcept { return loop.releaseSnapshot(); }
    bool describeLive(unsigned& rate,unsigned& seconds,std::size_t& frames) const noexcept {
        return loop.describeLive(rate,seconds,frames);
    }
    bool copyLive(unsigned rate,unsigned seconds,std::size_t frames,Snapshot& saved) const {
        return loop.copyLive(rate,seconds,frames,saved);
    }
    // Exclusive non-audio ownership only, after applying configuration.
    bool restoreRecordedPcm(mda_loop::RecordedPcm saved) noexcept {
        if (!loop.restoreRecordedPcm(saved)) return false;
        good = true;
        return true;
    }

    unsigned recordingRate() const noexcept { return allocatedRate; }
    bool finite() const noexcept { return good; }
    std::size_t length() const noexcept { return loop.length(); }
    void processReplacing(const float** in, float** out, int frames) noexcept {
        const auto n = static_cast<std::size_t>(frames);
        good = loop.render({in[0], n}, {in[1], n}, {out[0], n}, {out[1], n});
    }
};
}
