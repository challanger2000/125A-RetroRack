#pragma once
#include "LooplexAdapter.hpp"
#include "ProjectPcmRecords.hpp"
#include "RecordedPcmRate.hpp"

namespace mda_rack::project_loops {
struct Entry { unsigned bank{}; LooplexAdapter* loop{}; };
// Callers retain every instance and provide exclusive boundary ownership for
// capture. Publish success to the serialized control reader before encode.
// This object is not a host handoff or a synchronization primitive.
class Capture {
    std::array<Entry,project_pcm::banks> entries{};
    std::size_t count{};
public:
    Capture()=default;
    Capture(const Capture&)=delete;
    Capture& operator=(const Capture&)=delete;
    ~Capture(){release();}
    void release() noexcept {
        while(count){auto& e=entries[--count];e.loop->cancelSnapshot();e={};}
    }
    bool captureAtBoundary(std::span<const Entry> rows) noexcept {
        if(count||rows.size()>entries.size())return false;
        std::uint32_t seen=0;
        for(std::size_t i=0;i<rows.size();++i){
            const auto& e=rows[i];
            if(!e.loop||e.bank>=entries.size())return false;
            const auto bit=std::uint32_t(1)<<e.bank;
            if(seen&bit)return false;
            for(std::size_t j=0;j<i;++j)if(rows[j].loop==e.loop)return false;
            seen|=bit;
        }
        for(const auto& e:rows){
            if(!e.loop->requestSnapshot()){release();return false;}
            entries[count++]=e;
            if(!e.loop->serviceSnapshot()){release();return false;}
        }
        return true;
    }
    // Control thread only. Preflight the encoded size before PCM allocation.
    // The caller must separately budget retained DSP and temporary buffers.
    bool encode(project_pcm::Bytes config,std::size_t budget,std::vector<std::uint8_t>& out) const {
        std::uint32_t loops=0,seen=0;
        if(!project_pcm::legacyLayout(config,loops))return false;
        budget=std::min(budget,project_pcm::hostLimit);
        auto bytes=project_pcm::envelopeHeader+config.size()+4;
        if(bytes>budget)return false;
        for(std::size_t i=0;i<count;++i){
            const auto& e=entries[i];unsigned rate=0,seconds=0;std::size_t frames=0;
            const auto bit=std::uint32_t(1)<<e.bank;
            if(!(loops&bit)||!e.loop->describeSnapshot(rate,seconds,frames)||!project_pcm::validPcm(rate,seconds,frames))return false;
            const auto extra=8+recorded_pcm::headerBytes+frames*4;
            if(extra>budget-bytes)return false;
            bytes+=extra;seen|=bit;
        }
        if(seen!=loops)return false;
        std::array<LooplexAdapter::Snapshot,project_pcm::banks> snapshots;
        std::array<project_pcm::Record,project_pcm::banks> records{};
        for(std::size_t i=0;i<count;++i){
            if(!entries[i].loop->copySnapshot(snapshots[i]))return false;
            records[i]={entries[i].bank,snapshots[i].view()};
        }
        return project_pcm::encode(config,std::span(records).first(count),budget,out);
    }
};
// Choose a staging rate from an already inspected project. An inactive
// processor must retain the native recording rate until host setup is known.
inline bool preparationRate(const project_pcm::View& view,unsigned bank,float hostRate,bool hostPrepared,float& result) noexcept {
    std::uint32_t loops=0;
    if(!std::isfinite(hostRate)||hostRate<44100.f||hostRate>96000.f||bank>=project_pcm::banks||
       !project_pcm::legacyLayout(view.configuration,loops)||!(loops&(std::uint32_t(1)<<bank)))return false;
    if(view.legacy){if(!view.payloads[bank].empty())return false;result=hostRate;return true;}
    const auto payload=view.payloads[bank];
    if(payload.size()<recorded_pcm::headerBytes)return false;
    const auto rate=recorded_pcm::get32(payload.data()),seconds=recorded_pcm::get32(payload.data()+4),frames=recorded_pcm::get32(payload.data()+8);
    if(!project_pcm::validPcm(rate,seconds,frames)||payload.size()-recorded_pcm::headerBytes!=std::size_t(frames)*4)return false;
    result=hostPrepared?hostRate:static_cast<float>(rate);return true;
}
// Control-thread migration into a newly prepared, unpublished adapter.
inline bool restoreAtRate(mda_loop::RecordedPcm pcm,LooplexAdapter& loop) {
    if(pcm.rate==loop.recordingRate())return loop.restoreRecordedPcm(pcm);
    recorded_pcm::Owned converted;
    return recorded_pcm::convertRate(pcm,loop.recordingRate(),converted)&&loop.restoreRecordedPcm(converted.view());
}
// Caller has exclusive ownership of the source for this entire operation.
inline bool migrateQuiescent(LooplexAdapter& source,LooplexAdapter& target) {
    if(&source==&target||!source.requestSnapshot())return false;
    struct Release { LooplexAdapter& loop; ~Release(){loop.cancelSnapshot();} } release{source};
    LooplexAdapter::Snapshot saved;
    return source.serviceSnapshot()&&source.copySnapshot(saved)&&restoreAtRate(saved.view(),target);
}
// Restore only into a newly prepared, unpublished instance after its controls
// and finishRecall were applied. Legacy config has no recorded audio.
// The caller discards the entire staged graph on any failure.
inline bool restoreStaged(const project_pcm::View& view,unsigned bank,LooplexAdapter& loop) {
    std::uint32_t loops=0;
    if(bank>=project_pcm::banks||!project_pcm::legacyLayout(view.configuration,loops)||!(loops&(std::uint32_t(1)<<bank)))return false;
    if(view.legacy)return view.payloads[bank].empty();
    recorded_pcm::Owned pcm;
    return recorded_pcm::decode(view.payloads[bank],pcm)&&restoreAtRate(pcm.view(),loop);
}
}
