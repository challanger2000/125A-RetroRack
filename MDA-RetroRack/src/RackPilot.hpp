#pragma once
#include "RackKernel.hpp"
#include <array>
#include <cstdint>
#include <limits>
#include <optional>
#include <functional>
// Exclusive-owner research rack. No host adapter or concurrent edits.
namespace mda_rack {
using Id=std::uint64_t;
enum class Render { ok, invalidBlock, numericalFault };
struct SlotState { Fx type=Fx::Overdrive; bool bypass=false; std::array<float,13> values{}; bool edited=false; float seed=-1.f; };
struct RackState { std::uint32_t version=1; size_t count=0; std::array<SlotState,32> slots{}; };
class Rack {
public:
    static constexpr size_t capacity=32,maxFrames=8192;
private:
    struct Slot { Id id; bool bypass=false; RackKernel dsp; bool edited=false; };
    std::array<std::optional<Slot>,capacity> slots{};
    std::array<size_t,capacity> order{};
    std::array<float,maxFrames> left{},right{};
    size_t used=0;
    Id next=1;
    float rate=44100;
    bool ready=false,failed=false;
    float peak=0;
    Slot* find(Id id) noexcept {for(auto& s:slots)if(s&&s->id==id)return &*s;return nullptr;}
    size_t position(Id id) const noexcept {for(size_t i=0;i<used;++i)if(slots[order[i]]->id==id)return i;return used;}
    static bool valid(Fx type) noexcept {switch(type){case Fx::Overdrive:case Fx::RingMod:case Fx::Envelope:case Fx::Transient:case Fx::Image:case Fx::Limiter:case Fx::DeEss:case Fx::RoundPan:case Fx::Bandisto:case Fx::Loudness:case Fx::SubSynth:case Fx::Stereo:case Fx::Splitter:case Fx::Delay:case Fx::ThruZero:case Fx::DubDelay:case Fx::MultiBand:case Fx::Ambience:case Fx::RePsycho:case Fx::Detune:case Fx::Tracker:case Fx::Vocoder:case Fx::Combo:case Fx::Leslie:case Fx::Shepard:case Fx::Dither:case Fx::VocInput:case Fx::TalkBox:case Fx::TestTone:case Fx::Degrade:case Fx::BeatBox:case Fx::SpecMeter:case Fx::Looplex:case Fx::Dynamics:case Fx::RezFilter:return true;}return false;}
    static bool overlap(std::span<float> a,std::span<float> b) noexcept {
        if(a.empty()||b.empty())return false;
        std::less<const float*> less;
        return less(a.data(),b.data()+b.size())&&less(b.data(),a.data()+a.size());
    }
    Render fault(std::span<float> a,std::span<float> b) noexcept {
        failed=true;std::fill(a.begin(),a.end(),0.f);std::fill(b.begin(),b.end(),0.f);return Render::numericalFault;
    }
public:
    Rack()=default;Rack(const Rack&)=delete;Rack& operator=(const Rack&)=delete;
    // All editing, setup and reset operations require exclusive access.
    bool prepare(float sr) noexcept {
        if(!std::isfinite(sr)||sr<44100||sr>96000)return false;
        rate=sr;for(auto& s:slots)if(s&&!s->dsp.prepare(sr)){ready=false;return false;}ready=true;failed=false;peak=0;return true;
    }
    void reset() noexcept {for(auto& s:slots)if(s)s->dsp.reset();failed=false;peak=0;}
    size_t size() const noexcept{return used;}
    Id at(size_t i) const noexcept{return i<used?slots[order[i]]->id:0;}
    float lastPeak() const noexcept{return peak;}
    Id add(Fx type) noexcept {
        if(!ready||used==capacity||!valid(type)||next==std::numeric_limits<Id>::max())return 0;
        for(size_t i=0;i<capacity;++i)if(!slots[i]){try{slots[i].emplace(Slot{next,false,RackKernel(type)});}catch(const std::bad_alloc&){return 0;}if(!slots[i]->dsp.prepare(rate)){slots[i].reset();return 0;}order[used++]=i;return next++;}
        return 0;
    }
    bool remove(Id id) noexcept {
        const auto i=position(id);if(i==used)return false;
        slots[order[i]].reset();for(size_t j=i+1;j<used;++j)order[j-1]=order[j];--used;return true;
    }
    bool move(Id id,size_t destination) noexcept {
        const auto i=position(id);if(i==used||destination>=used)return false;
        const auto index=order[i];if(i<destination)for(size_t j=i;j<destination;++j)order[j]=order[j+1];else for(size_t j=i;j>destination;--j)order[j]=order[j-1];order[destination]=index;return true;
    }
    bool set(Id id,size_t param,float value) noexcept {auto* s=find(id);if(!s||!s->dsp.set(param,value))return false;s->edited=true;return true;}
    bool bypass(Id id,bool value) noexcept {auto* s=find(id);if(!s)return false;s->bypass=value;return true;}
    RackState snapshot() const noexcept {
        RackState state;state.count=used;
        for(size_t j=0;j<used;++j){const auto& s=*slots[order[j]];state.slots[j]={s.dsp.fx,s.bypass,s.dsp.p,s.edited,s.dsp.configurationSeed()};}
        return state;
    }
    // Exclusive restore; validate all data before changing live state. DSP history is reset.
    // Fresh runtime IDs invalidate commands addressed to the previous graph.
    bool restore(const RackState& state) noexcept {
        if(!ready||state.version!=1||state.count>capacity||state.count>std::numeric_limits<Id>::max()-next)return false;
        // Stage the replacement graph, including all delay allocations, before commit.
        std::unique_ptr<Rack> staged;
        try{staged=std::make_unique<Rack>();}catch(const std::bad_alloc&){return false;}
        auto& candidate=*staged;candidate.prepare(rate);candidate.next=next;
        for(size_t j=0;j<state.count;++j){
            const auto& s=state.slots[j];const auto id=candidate.add(s.type);if(!id)return false;
            auto* slot=candidate.find(id);const auto& d=slot->dsp;
            for(size_t k=0;k<s.values.size();++k){const auto v=s.values[k];
                if(!std::isfinite(v)||v<0||v>1||((!s.edited||k>=d.count())&&v!=d.p[k]))return false;}
            slot->bypass=s.bypass;
            if(s.edited)for(size_t k=0;k<d.count();++k)if(!candidate.set(id,k,s.values[k]))return false;
            if(!slot->dsp.applySeed(s.seed))return false;
            slot->dsp.finishRecall();
        }
        slots.swap(candidate.slots);order=candidate.order;used=candidate.used;next=candidate.next;
        failed=false;peak=0;return true;
    }
    Render render(std::span<const float> l,std::span<const float> r,std::span<float> a,std::span<float> b) noexcept {
        const size_t n=l.size();if(!ready||n>maxFrames||r.size()!=n||a.size()!=n||b.size()!=n||overlap(a,b))return Render::invalidBlock;
        if(n==0)return Render::ok;
        if(failed)return fault(a,b);
        peak=0;
        for(size_t k=0;k<n;++k){if(!std::isfinite(l[k])||!std::isfinite(r[k]))return fault(a,b);left[k]=l[k];right[k]=r[k];}
        auto x=std::span(left).first(n),y=std::span(right).first(n);
        for(size_t j=0;j<used;++j){auto& s=*slots[order[j]];if(s.bypass)continue;
            if(!s.dsp.process(x,y,x,y))return fault(a,b);
            for(size_t k=0;k<n;++k)if(!std::isfinite(x[k])||!std::isfinite(y[k]))return fault(a,b);
            if(!s.dsp.finite())return fault(a,b);
        }
        for(size_t k=0;k<n;++k)peak=std::max({peak,std::abs(x[k]),std::abs(y[k])});
        std::copy(x.begin(),x.end(),a.begin());std::copy(y.begin(),y.end(),b.begin());return Render::ok;
    }
};
}
