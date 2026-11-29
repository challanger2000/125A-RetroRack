#pragma once
#include "RackCore.hpp"
#include <algorithm>

namespace retrorack {
// Single audio owner. A tempo arriving within a partially accumulated quantum
// applies at the NEXT input quantum boundary. Missing/invalid host context
// retains the latest valid tempo, including valid zero-frame updates.
class RackStream final {
    RackCore& rack_;
    QuantumStream stream_;
    double latestBpm_=120, quantumBpm_=120;
    std::optional<float> quantumMaster_;
public:
    explicit RackStream(RackCore& rack) noexcept : rack_(rack) {}
    void reset() noexcept { stream_.reset();latestBpm_=quantumBpm_=120;quantumMaster_.reset(); }
    bool process(std::span<float> stereo, std::optional<double> bpm={}, std::optional<float> master={}) noexcept {
        if(stereo.size()%2) return false;
        if(bpm&&RackCore::validTempo(*bpm))latestBpm_=*bpm;
        std::size_t pos=0;
        while(pos<stereo.size()) {
            auto remaining=stream_.remainingFrames();
            if(remaining==QuantumStream::frames){quantumBpm_=latestBpm_;quantumMaster_=master;}
            const auto samples=std::min(remaining*2,stereo.size()-pos);
            if(!stream_.process(stereo.subspan(pos,samples),[this](QuantumStream::Block& b) noexcept {
                rack_.renderQuantum(b,{},quantumBpm_,quantumMaster_);
            })) return false;
            pos+=samples;
        }
        return true;
    }
};
} // namespace retrorack
