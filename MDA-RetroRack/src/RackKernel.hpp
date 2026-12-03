#pragma once
#include "../research/portable-pilot/Pilot.hpp"
#include "../research/portable-pilot/ExtraDSP.hpp"
#include "../research/portable-pilot/Batch3DSP.hpp"
#include "../research/portable-pilot/RackBatch4DSP.hpp"
#include <memory>
#include <variant>
#include <type_traits>
namespace mda_rack {
enum class Fx { Overdrive, RingMod, Envelope, Transient, Image, Limiter, DeEss, RoundPan, Bandisto, Loudness, SubSynth, Stereo, Splitter, Delay, ThruZero, DubDelay };
class RackKernel {
    using Pilot=mda_pilot::Kernel;
    using DeEss=extra_dsp::DeEss;
    using RoundPan=extra_dsp::RoundPan;
    using Bandisto=extra_dsp::Bandisto;
    using Loudness=extra_dsp::Loudness;
    using SubSynth=batch3_dsp::SubSynth;
    using Stereo=batch3_dsp::Stereo;
    using Splitter=batch3_dsp::Splitter;
    using Delay=batch4_dsp::Delay;
    using DelayPtr=std::unique_ptr<Delay>;
    using ThruZero=batch4_dsp::ThruZero;
    using DubDelay=batch4_dsp::DubDelay;
    using DubDelayPtr=std::unique_ptr<DubDelay>;
    std::variant<Pilot,DeEss,RoundPan,Bandisto,Loudness,SubSynth,Stereo,Splitter,DelayPtr,ThruZero,DubDelayPtr> dsp;
    float rate=44100;
    bool edited=false;
    void rebuildExtra() noexcept {
        if(fx==Fx::DeEss)dsp.emplace<DeEss>(rate);else if(fx==Fx::RoundPan)dsp.emplace<RoundPan>(rate);else if(fx==Fx::Bandisto)dsp.emplace<Bandisto>(rate);else if(fx==Fx::Loudness)dsp.emplace<Loudness>(rate);else if(fx==Fx::SubSynth)dsp.emplace<SubSynth>(rate);else if(fx==Fx::Stereo)dsp.emplace<Stereo>(rate);else if(fx==Fx::Splitter)dsp.emplace<Splitter>(rate);else if(fx==Fx::ThruZero)dsp.emplace<ThruZero>(rate);else if(fx==Fx::DubDelay){auto* d=std::get<DubDelayPtr>(dsp).get();std::destroy_at(d);std::construct_at(d,rate);}else {auto* d=std::get<DelayPtr>(dsp).get();std::destroy_at(d);std::construct_at(d,rate);}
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
        else if(fx==Fx::Delay){dsp.emplace<DelayPtr>(std::make_unique<Delay>(rate));p={.5f,.27f,.7f,.5f,.33f,.5f};}
        else if(fx==Fx::ThruZero){dsp.emplace<ThruZero>(rate);p={.3f,.43f,.47f,.3f,1.f};}
        else if(fx==Fx::DubDelay){dsp.emplace<DubDelayPtr>(std::make_unique<DubDelay>(rate));p={.5f,.7f,.4f,0.f,.5f,.33f,.5f};}
        else{dsp.emplace<Pilot>(static_cast<mda_pilot::Fx>(fx));const auto& v=std::get<Pilot>(dsp).p;std::copy(v.begin(),v.end(),p.begin());}
    }
    size_t count() const noexcept {
        if(auto* d=std::get_if<Pilot>(&dsp))return d->count();
        switch(fx){case Fx::Bandisto:return 10;case Fx::RoundPan:return 2;case Fx::SubSynth:return 6;case Fx::Stereo:return 5;case Fx::Splitter:return 7;case Fx::Delay:return 6;case Fx::ThruZero:return 5;case Fx::DubDelay:return 7;default:return 3;}
    }
    bool set(size_t index,float val) noexcept {
        if(index>=p.size()||index>=count()||!std::isfinite(val)||val<0||val>1)return false;
        std::visit([&](auto& d){using T=std::decay_t<decltype(d)>;if constexpr(std::is_same_v<T,Pilot>)d.set(index,val);else if constexpr((std::is_same_v<T,DelayPtr>||std::is_same_v<T,DubDelayPtr>))d->setParameter(int(index),val);else d.setParameter(int(index),val);},dsp);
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
            else if constexpr(std::is_same_v<T,DelayPtr>){if(!std::isfinite(d->fil0)||d->ipos<0||d->ipos>d->size)return false;for(float v:d->buffer)if(!std::isfinite(v))return false;return true;}
            else if constexpr(std::is_same_v<T,DubDelayPtr>){if(!std::isfinite(d->fil0)||!std::isfinite(d->env)||!std::isfinite(d->phi)||!std::isfinite(d->dlbuf)||d->dlbuf<0||d->dlbuf>d->size+1.f||d->ipos<0||d->ipos>d->size)return false;for(float v:d->buffer)if(!std::isfinite(v))return false;return true;}
            else if constexpr(std::is_same_v<T,ThruZero>){if(!std::isfinite(d.phi)||!std::isfinite(d.fb1)||!std::isfinite(d.fb2)||!std::isfinite(d.deps)||d.bufpos<0||d.bufpos>2047)return false;for(float v:d.buffer)if(!std::isfinite(v))return false;for(float v:d.buffer2)if(!std::isfinite(v))return false;return true;}
            else {if(!std::isfinite(d.phi)||d.bufpos<0||d.bufpos>4410)return false;for(float v:d.buffer)if(!std::isfinite(v))return false;return true;}},dsp);
    }
    bool process(std::span<const float> l,std::span<const float> r,std::span<float> a,std::span<float> b) noexcept {
        if(l.size()!=r.size()||l.size()!=a.size()||l.size()!=b.size()||l.size()>8192)return false;
        if(l.empty())return true;
        return std::visit([&](auto& d){using T=std::decay_t<decltype(d)>;
            if constexpr(std::is_same_v<T,Pilot>)return d.process(l,r,a,b);
            else {const float* in[]{l.data(),r.data()};float* out[]{a.data(),b.data()};if constexpr((std::is_same_v<T,DelayPtr>||std::is_same_v<T,DubDelayPtr>))d->processReplacing(in,out,int(l.size()));else d.processReplacing(in,out,int(l.size()));return true;}},dsp);
    }
};
}
