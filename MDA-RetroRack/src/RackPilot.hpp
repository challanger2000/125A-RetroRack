#pragma once
#include "../research/portable-pilot/Pilot.hpp"
#include <array>
#include <cstdint>
#include <limits>
#include <optional>
#include <functional>
// Exclusive-owner research rack. No host adapter or concurrent edits.
namespace mda_rack {
using mda_pilot::Fx;
using Id=std::uint64_t;
enum class Render { ok, invalidBlock, numericalFault };
class Rack {
public:
    static constexpr size_t capacity=32,maxFrames=8192;
private:
    struct Slot { Id id; bool bypass=false; mda_pilot::Kernel dsp; };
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
    static bool valid(Fx type) noexcept {switch(type){case Fx::Overdrive:case Fx::RingMod:case Fx::Envelope:case Fx::Transient:case Fx::Image:case Fx::Limiter:return true;}return false;}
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
        rate=sr;for(auto& s:slots)if(s)s->dsp.prepare(sr);ready=true;failed=false;peak=0;return true;
    }
    void reset() noexcept {for(auto& s:slots)if(s)s->dsp.reset();failed=false;peak=0;}
    size_t size() const noexcept{return used;}
    Id at(size_t i) const noexcept{return i<used?slots[order[i]]->id:0;}
    float lastPeak() const noexcept{return peak;}
    Id add(Fx type) noexcept {
        if(!ready||used==capacity||!valid(type)||next==std::numeric_limits<Id>::max())return 0;
        for(size_t i=0;i<capacity;++i)if(!slots[i]){slots[i].emplace(Slot{next,false,mda_pilot::Kernel(type)});slots[i]->dsp.prepare(rate);order[used++]=i;return next++;}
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
    bool set(Id id,size_t param,float value) noexcept {auto* s=find(id);return s&&s->dsp.set(param,value);}
    bool bypass(Id id,bool value) noexcept {auto* s=find(id);if(!s)return false;s->bypass=value;return true;}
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
            for(float v:s.dsp.s)if(!std::isfinite(v))return fault(a,b);
        }
        for(size_t k=0;k<n;++k)peak=std::max({peak,std::abs(x[k]),std::abs(y[k])});
        std::copy(x.begin(),x.end(),a.begin());std::copy(y.begin(),y.end(),b.begin());return Render::ok;
    }
};
}
