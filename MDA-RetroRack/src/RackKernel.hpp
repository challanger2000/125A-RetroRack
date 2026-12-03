#pragma once
#include "../research/portable-pilot/Pilot.hpp"
#include "../research/portable-pilot/RackExtraDSP.hpp"
#include <variant>
#include <type_traits>
namespace mda_rack {
enum class Fx { Overdrive, RingMod, Envelope, Transient, Image, Limiter, DeEss, RoundPan };
class RackKernel {
    using Pilot=mda_pilot::Kernel;
    using DeEss=extra_dsp::DeEss;
    using RoundPan=extra_dsp::RoundPan;
    std::variant<Pilot,DeEss,RoundPan> dsp;
    float rate=44100;
    bool edited=false;
    void rebuildExtra() noexcept {
        if(fx==Fx::DeEss)dsp.emplace<DeEss>(rate);else dsp.emplace<RoundPan>(rate);
        if(edited)for(size_t k=0;k<count();++k)set(k,p[k]);
    }
public:
    Fx fx;
    std::array<float,6> p{};
    explicit RackKernel(Fx type):dsp(Pilot(mda_pilot::Fx::Overdrive)),fx(type){
        if(fx==Fx::DeEss){dsp.emplace<DeEss>(rate);p={.5f,.6f,.5f};}
        else if(fx==Fx::RoundPan){dsp.emplace<RoundPan>(rate);p={.5f,.8f};}
        else{dsp.emplace<Pilot>(static_cast<mda_pilot::Fx>(fx));p=std::get<Pilot>(dsp).p;}
    }
    size_t count() const noexcept {
        if(auto* d=std::get_if<Pilot>(&dsp))return d->count();
        return fx==Fx::DeEss?3:2;
    }
    bool set(size_t index,float val) noexcept {
        if(index>=count()||!std::isfinite(val)||val<0||val>1)return false;
        std::visit([&](auto& d){using T=std::decay_t<decltype(d)>;if constexpr(std::is_same_v<T,Pilot>)d.set(index,val);else d.setParameter(int(index),val);},dsp);
        p[index]=val;edited=true;return true;
    }
    bool prepare(float sr) noexcept {
        if(!std::isfinite(sr)||sr<44100||sr>96000)return false;
        rate=sr;if(auto* d=std::get_if<Pilot>(&dsp))return d->prepare(sr);rebuildExtra();return true;
    }
    void reset() noexcept {if(auto* d=std::get_if<Pilot>(&dsp))d->reset();else rebuildExtra();}
    bool finite() const noexcept {
        return std::visit([](const auto& d){using T=std::decay_t<decltype(d)>;
            if constexpr(std::is_same_v<T,Pilot>){for(float v:d.s)if(!std::isfinite(v))return false;return true;}
            else if constexpr(std::is_same_v<T,DeEss>)return std::isfinite(d.fbuf1)&&std::isfinite(d.fbuf2)&&std::isfinite(d.env);
            else return std::isfinite(d.phi);},dsp);
    }
    bool process(std::span<const float> l,std::span<const float> r,std::span<float> a,std::span<float> b) noexcept {
        if(l.size()!=r.size()||l.size()!=a.size()||l.size()!=b.size()||l.size()>8192)return false;
        if(l.empty())return true;
        return std::visit([&](auto& d){using T=std::decay_t<decltype(d)>;
            if constexpr(std::is_same_v<T,Pilot>)return d.process(l,r,a,b);
            else {const float* in[]{l.data(),r.data()};float* out[]{a.data(),b.data()};d.processReplacing(in,out,int(l.size()));return true;}},dsp);
    }
};
}
