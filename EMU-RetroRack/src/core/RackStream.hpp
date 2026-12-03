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
    std::optional<bool> quantumBypass_;
    std::array<AutomationPoint,RackCore::maxAutomationPoints> pending_{}, current_{};
    std::size_t pendingCount_=0,currentCount_=0;
    ControlReport automationReport_{};
    HostLaneBus* hostBus_{};
    HostLaneBus::Batch hostEvents_{};
public:
    explicit RackStream(RackCore& rack,HostLaneBus* hostBus=nullptr) noexcept : rack_(rack),hostBus_(hostBus) {}
    std::size_t remainingFrames()const noexcept{return stream_.remainingFrames();}
    void reset() noexcept {
        stream_.reset();rack_.resetAudioTimeline();latestBpm_=quantumBpm_=120;
        quantumMaster_.reset();quantumBypass_.reset();pendingCount_=currentCount_=0;
        automationReport_={};hostEvents_={};
    }
    // Audio owner only. Host block-start events enter the next input quantum;
    // events arriving in a partial quantum never affect its earlier samples.
    // Reject a whole incoming batch on overflow or malformed data.
    bool queueAutomation(std::span<const AutomationPoint> points) noexcept {
        if (points.size()>pending_.size()-pendingCount_) return false;
        for (const auto& p:points)
            if (!p.target.epoch || p.target.epoch!=rack_.automationEpoch() || !p.target.moduleId || !p.target.incarnation || !std::isfinite(p.value)) return false;
        std::copy(points.begin(),points.end(),pending_.begin()+static_cast<std::ptrdiff_t>(pendingCount_));
        pendingCount_+=points.size();return true;
    }
    ControlReport takeAutomationReport() noexcept { return std::exchange(automationReport_,{}); }
    bool process(std::span<float> stereo, std::optional<double> bpm={}, std::optional<float> master={},const HostLaneBus::Batch* captured=nullptr,std::optional<bool> bypass={}) noexcept {
        if(stereo.size()%2) return false;
        if(bpm&&RackCore::validTempo(*bpm))latestBpm_=*bpm;
        std::size_t pos=0;
        while(pos<stereo.size()) {
            auto remaining=stream_.remainingFrames();
            if(remaining==QuantumStream::frames){
                quantumBpm_=latestBpm_;quantumMaster_=master;quantumBypass_=bypass;
                currentCount_=pendingCount_;pendingCount_=0;
                std::copy_n(pending_.begin(),currentCount_,current_.begin());
                if(hostBus_){if(captured){hostEvents_=*captured;captured=nullptr;}else if(!hostBus_->capture(hostEvents_))return false;}
                rack_.beginQuantum(hostEvents_.graph);
            }
            const auto samples=std::min(remaining*2,stereo.size()-pos);
            if(!stream_.process(stereo.subspan(pos,samples),[this](QuantumStream::Block& b) noexcept {
                ControlReport report;
                rack_.renderQuantum(b,{},quantumBpm_,quantumMaster_,std::span(current_).first(currentCount_),&report,hostBus_,&hostEvents_,quantumBypass_);
                automationReport_.accepted+=report.accepted;automationReport_.rejected+=report.rejected;
                automationReport_.overBudget|=report.overBudget;currentCount_=0;
            })) return false;
            pos+=samples;
        }
        return true;
    }
};
} // namespace retrorack
