#pragma once
#include "LooplexAdapter.hpp"
#include "ProjectPcmRecords.hpp"
#include "RecordedPcmRate.hpp"

namespace mda_rack::project_loops {
struct Entry { unsigned bank{}; LooplexAdapter* loop{}; BeatBoxCapture* box{}; };
// Single writer marks every audio callback, including setters and graph adoption.
// SC ordering is intentional: live words and shape are also SC. An unchanged
// even sequence brackets one interval with no audio mutations. Never read
// non-atomic mutable DSP fields in an optimistic copy.
class AudioEpoch {
    static_assert(std::atomic<uint64_t>::is_always_lock_free);
    std::atomic<uint64_t> sequence{};
public:
    void begin() noexcept {sequence.fetch_add(1);}
    void end() noexcept {sequence.fetch_add(1);}
    uint64_t read() const noexcept {return sequence.load();}
    bool unchanged(uint64_t expected) const noexcept {return !(expected&1)&&read()==expected;}
};
struct Shape { unsigned rate{}, seconds{};std::size_t frames{}; };
// Shared size preflight for frozen and optimistic live snapshots.
// The caller retains all adapters; Consistent verifies the optimistic epoch.
template<class Describe,class Copy,class Consistent>
bool encodeRows(project_pcm::Bytes config,std::span<const Entry> rows,std::size_t budget,
                Describe describe,Copy copy,Consistent consistent,std::vector<std::uint8_t>& out,bool frozen=false) {
    if(!consistent()||rows.size()>project_pcm::banks)return false;
    std::uint32_t loops=0,boxes=0,seenBoxes=0;
    if(!project_pcm::legacyLayout(config,loops,&boxes))return false;
    std::array<Shape,project_pcm::banks> shapes{};
    std::array<project_pcm::Descriptor,project_pcm::banks> descriptors{};
    for(std::size_t i=0;i<rows.size();++i){
        const auto& e=rows[i];auto& shape=shapes[i];
        if(bool(e.loop)==bool(e.box))return false;
        if(e.box){
            if(e.bank>=project_pcm::banks)return false;
            seenBoxes|=std::uint32_t(1)<<e.bank;
            descriptors[i].bank=e.bank;descriptors[i].beatbox=true;
            if(!beatbox_wire::describeCapture(*e.box,frozen,descriptors[i].kit))return false;
        }else{
            if(!describe(*e.loop,shape))return false;
            descriptors[i]={e.bank,shape.rate,shape.seconds,shape.frames};
        }
    }
    if(seenBoxes!=boxes)return false;
    return project_pcm::encodeDescriptors(config,std::span(descriptors).first(rows.size()),budget,
        [&](std::size_t i,std::span<uint8_t> dest){
            if(rows[i].box)return beatbox_wire::writeCapture(*rows[i].box,frozen,descriptors[i].kit,dest);
            return copy(*rows[i].loop,shapes[i],dest);
        },consistent,out);
}
inline bool encodeLiveIfUnchanged(project_pcm::Bytes config,std::span<const Entry> rows,std::size_t budget,
                                 const AudioEpoch& epoch,uint64_t expected,std::vector<std::uint8_t>& out) {
    return encodeRows(config,rows,budget,
        [](const LooplexAdapter& loop,Shape& s){return loop.describeLive(s.rate,s.seconds,s.frames);},
        [](const LooplexAdapter& loop,const Shape& s,std::span<uint8_t> dest){return loop.writeLiveLE(s.rate,s.seconds,dest);},
        [&]{return epoch.unchanged(expected);},out);
}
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
        while(count){auto& e=entries[--count];if(e.loop)e.loop->cancelSnapshot();else e.box->cancel();e={};}
    }
    bool captureAtBoundary(std::span<const Entry> rows) noexcept {
        if(count||rows.size()>entries.size())return false;
        std::uint32_t seen=0;
        for(std::size_t i=0;i<rows.size();++i){
            const auto& e=rows[i];
            if(bool(e.loop)==bool(e.box)||e.bank>=entries.size())return false;
            const auto bit=std::uint32_t(1)<<e.bank;
            if(seen&bit)return false;
            for(std::size_t j=0;j<i;++j)if((e.loop&&rows[j].loop==e.loop)||(e.box&&rows[j].box==e.box))return false;
            seen|=bit;
        }
        for(const auto& e:rows){
            if(!(e.loop?e.loop->requestSnapshot():e.box->request())){release();return false;}
            entries[count++]=e;
            if(!(e.loop?e.loop->serviceSnapshot():e.box->service())){release();return false;}
        }
        return true;
    }
    // Control thread only. Preflight the encoded size before PCM allocation.
    // The caller must separately budget retained DSP and temporary buffers.
    bool encode(project_pcm::Bytes config,std::size_t budget,std::vector<std::uint8_t>& out) const {
        return encodeRows(config,std::span(entries).first(count),budget,
            [](const LooplexAdapter& loop,Shape& s){return loop.describeSnapshot(s.rate,s.seconds,s.frames);},
            [](const LooplexAdapter& loop,const Shape& s,std::span<uint8_t> dest){return loop.writeSnapshotLE(s.rate,s.seconds,dest);},
            []{return true;},out,true);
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
// Legacy MDR1/MDR2 contains no BeatBox samples. Preserve the existing
// factory initialization. A cold MDR3 recall stages at the saved rate;
// different-rate custom kits require the not-yet-integrated rate converter.
inline bool beatBoxPreparationRate(const project_pcm::View& view,unsigned bank,float hostRate,bool hostPrepared,float& result) noexcept {
    std::uint32_t loops=0,boxes=0;
    if(!std::isfinite(hostRate)||hostRate<44100.f||hostRate>96000.f||bank>=project_pcm::banks||
       !project_pcm::legacyLayout(view.configuration,loops,&boxes)||!(boxes&(std::uint32_t(1)<<bank)))return false;
    if(!view.mixed){if(!view.payloads[bank].empty())return false;result=hostRate;return true;}
    beatbox_wire::Shape kit;
    if(!beatbox_wire::inspect(view.payloads[bank],kit))return false;
    if(hostPrepared&&hostRate!=kit.rate&&kit.mask)return false;
    result=hostPrepared?hostRate:kit.rate;return true;
}
inline bool restoreBeatBoxStaged(const project_pcm::View& view,unsigned bank,BeatBoxDSP& box) {
    std::uint32_t loops=0,boxes=0;
    if(bank>=project_pcm::banks||!project_pcm::legacyLayout(view.configuration,loops,&boxes)||!(boxes&(std::uint32_t(1)<<bank)))return false;
    if(!view.mixed)return view.payloads[bank].empty();
    beatbox_wire::Owned kit;
    if(!beatbox_wire::decode(view.payloads[bank],kit))return false;
    if(kit.rate!=box.kit().rate)return kit.recorded==0;
    return box.restoreKit(kit.view());
}

}
