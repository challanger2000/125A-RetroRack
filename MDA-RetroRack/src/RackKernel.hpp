#pragma once
#include "../research/portable-pilot/Pilot.hpp"
#include "../research/portable-pilot/ExtraDSP.hpp"
#include "../research/portable-pilot/Batch3DSP.hpp"
#include <variant>
#include <type_traits>
namespace mda_rack {
enum class Fx { Overdrive, RingMod, Envelope, Transient, Image, Limiter, DeEss, RoundPan, Bandisto, Loudness, SubSynth, Stereo, Splitter };
class RackKernel {
    using Pilot=mda_pilot::Kernel;
    using DeEss=extra_dsp::DeEss;
    using RoundPan=extra_dsp::RoundPan;
    using Bandisto=extra_dsp::Bandisto;
    using Loudness=extra_dsp::Loudness;
    using SubSynth=batch3_dsp::SubSynth;
    using Stereo=batch3_dsp::Stereo;
    using Splitter=batch3_dsp::Splitter;
    std::variant<Pilot,DeEss,RoundPan,Bandisto,Loudness,SubSynth,Stereo,Splitter> dsp;
    float rate=44100;
    bool edited=false;
    void rebuildExtra() noexcept {
        if(fx==Fx::DeEss)dsp.emplace<DeEss>(rate);else if(fx==Fx::RoundPan)dsp.emplace<RoundPan>(rate);else if(fx==Fx::Bandisto)dsp.emplace<Bandisto>(rate);else if(fx==Fx::Loudness)dsp.emplace<Loudness>(rate);else if(fx==Fx::SubSynth)dsp.emplace<SubSynth>(rate);else if(fx==Fx::Stereo)dsp.emplace<Stereo>(rate);else dsp.emplace<Splitter>(rate);
        if(edited)for(size_t k=0;k<count();++k)set(k,p[k]);
    }
public:
    Fx fx;
    std::array<float,10> p{};
    explicit RackKernel(Fx type):dsp(Pilot(mda_pilot::Fx::Overdrive)),fx(type){
        if(fx==Fx::DeEss){dsp.emplace<DeEss>(rate);p={.5f,.6f,.5f};}
        else if(fx==Fx::RoundPan){dsp.emplace<RoundPan>(rate);p={.5f,.8f};}
        else if(fx==Fx::Bandisto){dsp.emplace<Bandisto>(rate);p={1.f,.4f,.5f,.5f,.5f,.5f,.5f,.5f,.5f,.4f};}
        else if(fx==Fx::Loudness){dsp.emplace<Loudness>(rate);p={.7f,.5f,.35f};}
        else if(fx==Fx::SubSynth){dsp.emplace<SubSynth>(rate);p={0.f,.3f,.6f,1.f,.6f,.65f};}
        else if(fx==Fx::Stereo){dsp.emplace<Stereo>(rate);p={.78f,.43f,.5f,0.f,.5f};}
        else if(fx==Fx::Splitter){dsp.emplace<Splitter>(rate);p={.1f,.5f,.25f,.5f,.5f,.5f,.5f};}
        else{dsp.emplace<Pilot>(static_cast<mda_pilot::Fx>(fx));const auto& v=std::get<Pilot>(dsp).p;std::copy(v.begin(),v.end(),p.begin());}
    }
    size_t count() const noexcept {
        if(auto* d=std::get_if<Pilot>(&dsp))return d->count();
        switch(fx){case Fx::Bandisto:return 10;case Fx::RoundPan:return 2;case Fx::SubSynth:return 6;case Fx::Stereo:return 5;case Fx::Splitter:return 7;default:return 3;}
    }
    bool set(size_t index,float val) noexcept {
        if(index>=p.size()||index>=count()||!std::isfinite(val)||val<0||val>1)return false;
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
            else if constexpr(std::is_same_v<T,RoundPan>)return std::isfinite(d.phi);
            else if constexpr(std::is_same_v<T,Bandisto>)return std::isfinite(d.fb1)&&std::isfinite(d.fb2)&&std::isfinite(d.fb3);
            else if constexpr(std::is_same_v<T,Loudness>)return std::isfinite(d.Z0)&&std::isfinite(d.Z1)&&std::isfinite(d.Z2)&&std::isfinite(d.Z3);
            else if constexpr(std::is_same_v<T,SubSynth>)return std::isfinite(d.filt1)&&std::isfinite(d.filt2)&&std::isfinite(d.filt3)&&std::isfinite(d.filt4)&&std::isfinite(d.dvd)&&std::isfinite(d.phs)&&std::isfinite(d.osc)&&std::isfinite(d.phi)&&std::isfinite(d.env);
            else if constexpr(std::is_same_v<T,Splitter>)return std::isfinite(d.buf0)&&std::isfinite(d.buf1)&&std::isfinite(d.buf2)&&std::isfinite(d.buf3)&&std::isfinite(d.env);
            else {if(!std::isfinite(d.phi)||d.bufpos<0||d.bufpos>4410)return false;for(float v:d.buffer)if(!std::isfinite(v))return false;return true;}},dsp);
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
