#pragma once
#include "../research/portable-pilot/Pilot.hpp"
#include "../research/portable-pilot/ExtraDSP.hpp"
#include "../research/portable-pilot/Batch3DSP.hpp"
#include "../research/portable-pilot/RackBatch4DSP.hpp"
#include "../research/portable-pilot/Batch5DSP.hpp"
#include "../research/portable-pilot/RackDetuneDSP.hpp"
#include "../research/portable-pilot/Batch6DSP.hpp"
#include "../research/portable-pilot/Batch7DSP.hpp"
#include "../research/portable-pilot/RackDitherDSP.hpp"
#include "../research/portable-pilot/Batch8DSP.hpp"
#include "../research/portable-pilot/TestToneDSP.hpp"
#include "../research/portable-pilot/RackDegradeDSP.hpp"
#include "BeatBoxDSP.hpp"
#include "DynamicsDSP.hpp"
#include "SpecMeterDSP.hpp"
#include "LooplexAdapter.hpp"
#include "RezFilterDSP.hpp"
#include <memory>
#include <variant>
#include <type_traits>
namespace mda_rack {
enum class Fx { Overdrive, RingMod, Envelope, Transient, Image, Limiter, DeEss, RoundPan, Bandisto, Loudness, SubSynth, Stereo, Splitter, Delay, ThruZero, DubDelay, MultiBand, Ambience, RePsycho, Detune, Tracker, Vocoder, Combo, Leslie, Shepard, Dither, VocInput, TalkBox, TestTone, Degrade, BeatBox, SpecMeter, Looplex, Dynamics, RezFilter };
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
    using MultiBand=batch5_dsp::MultiBand;
    using Ambience=batch5_dsp::Ambience;
    using RePsychoPtr=std::unique_ptr<batch5_dsp::RePsycho>;
    using DetunePtr=std::unique_ptr<rack_detune_dsp::Detune>;
    using Tracker=batch6_dsp::Tracker;
    using Vocoder=batch6_dsp::Vocoder;
    using Combo=batch7_dsp::Combo;
    using Leslie=batch7_dsp::Leslie;
    using Shepard=batch7_dsp::Shepard;
    using Dither=rack_dither_dsp::Dither;
    using VocInput=batch8_dsp::VocInput;
    using TalkBoxPtr=std::unique_ptr<batch8_dsp::TalkBox>;
    using TestTone=tone_dsp::TestTone;
    using Degrade=rack_degrade_dsp::Degrade;
    using BeatBoxPtr=std::unique_ptr<BeatBoxDSP>;
    using LooplexPtr=std::unique_ptr<LooplexAdapter>;
    template<class T> static constexpr bool owned=std::is_same_v<T,DelayPtr>||std::is_same_v<T,DubDelayPtr>||std::is_same_v<T,RePsychoPtr>||std::is_same_v<T,DetunePtr>||std::is_same_v<T,TalkBoxPtr>||std::is_same_v<T,BeatBoxPtr>||std::is_same_v<T,LooplexPtr>;
    std::variant<Pilot,DeEss,RoundPan,Bandisto,Loudness,SubSynth,Stereo,Splitter,DelayPtr,ThruZero,DubDelayPtr,MultiBand,Ambience,RePsychoPtr,DetunePtr,Tracker,Vocoder,Combo,Leslie,Shepard,Dither,VocInput,TalkBoxPtr,TestTone,Degrade,BeatBoxPtr,SpecMeterDSP,LooplexPtr,DynamicsDSP,RezFilterDSP> dsp;
    float rate=44100;
    bool edited=false;
    float coldPitch=-1.f;
    void rebuildExtra() noexcept {
        const float seed=coldPitch;
        if (auto* loop=std::get_if<LooplexPtr>(&dsp)) {
            (*loop)->reset();
            return;
        }
        if(fx==Fx::DeEss)dsp.emplace<DeEss>(rate);else if(fx==Fx::RoundPan)dsp.emplace<RoundPan>(rate);else if(fx==Fx::Bandisto)dsp.emplace<Bandisto>(rate);else if(fx==Fx::Loudness)dsp.emplace<Loudness>(rate);else if(fx==Fx::SubSynth)dsp.emplace<SubSynth>(rate);else if(fx==Fx::Stereo)dsp.emplace<Stereo>(rate);else if(fx==Fx::Splitter)dsp.emplace<Splitter>(rate);else if(fx==Fx::ThruZero)dsp.emplace<ThruZero>(rate);else if(fx==Fx::MultiBand)dsp.emplace<MultiBand>(rate);else if(fx==Fx::Ambience)dsp.emplace<Ambience>(rate);else if(fx==Fx::Tracker)dsp.emplace<Tracker>(rate);else if(fx==Fx::Vocoder)dsp.emplace<Vocoder>(rate);else if(fx==Fx::Combo)dsp.emplace<Combo>(rate);else if(fx==Fx::Leslie)dsp.emplace<Leslie>(rate);else if(fx==Fx::Shepard)dsp.emplace<Shepard>(rate);else if(fx==Fx::Dither)dsp.emplace<Dither>(rate);else if(fx==Fx::VocInput)dsp.emplace<VocInput>(rate);else if(fx==Fx::TestTone)dsp.emplace<TestTone>(rate);else if(fx==Fx::Degrade)dsp.emplace<Degrade>(rate);else if(fx==Fx::SpecMeter)dsp.emplace<SpecMeterDSP>(rate);else if(fx==Fx::Dynamics)dsp.emplace<DynamicsDSP>(rate);else if(fx==Fx::RezFilter)dsp.emplace<RezFilterDSP>(rate);else std::visit([&](auto& ptr){using T=std::decay_t<decltype(ptr)>;if constexpr(owned<T>){auto* d=ptr.get();std::destroy_at(d);std::construct_at(d,rate);}},dsp);
        if(edited)for(size_t k=0;k<count();++k)set(k,p[k]);
        if(auto* box=std::get_if<BeatBoxPtr>(&dsp))(*box)->finishRecall();
        if(fx==Fx::VocInput)applySeed(seed);
    }
public:
    Fx fx;
    std::array<float,13> p{};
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
        else if(fx==Fx::MultiBand){dsp.emplace<MultiBand>(rate);p={1.f,.103f,.878f,.54f,0.f,.60f,.45f,.50f,.50f,.22f,.602f,.55f,.40f};}
        else if(fx==Fx::Ambience){dsp.emplace<Ambience>(rate);p={.7f,.7f,.9f,.5f};}
        else if(fx==Fx::RePsycho){dsp.emplace<RePsychoPtr>(std::make_unique<batch5_dsp::RePsycho>(rate));p={1.f,1.f,.5f,.6f,.45f,1.f,.4f};}
        else if(fx==Fx::Detune){dsp.emplace<DetunePtr>(std::make_unique<rack_detune_dsp::Detune>(rate));p={.2f,.9f,.5f,.5f};}
        else if(fx==Fx::Tracker){dsp.emplace<Tracker>(rate);p={0.f,1.f,1.f,.97f,.5f,.8f,.5f,.5f};}
        else if(fx==Fx::Vocoder){dsp.emplace<Vocoder>(rate);p={.33f,.5f,.4f,.4f,.16f,.55f,.6667f,.33f};}
        else if(fx==Fx::Combo){dsp.emplace<Combo>(rate);p={0.f,.5f,.5f,.5f,.4f,0.f,.5f};}
        else if(fx==Fx::Leslie){dsp.emplace<Leslie>(rate);p={.66f,.5f,.6f,.7f,.6f,.7f,.48f,.5f,.5f};}
        else if(fx==Fx::Shepard){dsp.emplace<Shepard>(rate);p={.2f,.7f,.5f};}
        else if(fx==Fx::Dither){dsp.emplace<Dither>(rate);p={.5f,.88f,.5f,.5f,0.f};}
        else if(fx==Fx::VocInput){dsp.emplace<VocInput>(rate);p={.25f,.5f,.2f,.5f,.35f};}
        else if(fx==Fx::TalkBox){dsp.emplace<TalkBoxPtr>(std::make_unique<batch8_dsp::TalkBox>(rate));p={.5f,0.f,0.f,1.f};}
        else if(fx==Fx::TestTone){dsp.emplace<TestTone>(rate);p={.47f,.71f,.5f,.57f,.5f,.3f,0.f,1.f};}
        else if(fx==Fx::Degrade){dsp.emplace<Degrade>(rate);p={.8f,.5f,.65f,.9f,.58f,.5f};}
        else if(fx==Fx::BeatBox){dsp.emplace<BeatBoxPtr>(std::make_unique<BeatBoxDSP>(rate));p={.30f,.45f,.50f,.46f,.15f,.50f,.50f,.70f,.50f,0.f,0.f,0.f};}
        else if(fx==Fx::SpecMeter){dsp.emplace<SpecMeterDSP>(rate);}
        else if(fx==Fx::Looplex){dsp.emplace<LooplexPtr>(std::make_unique<LooplexAdapter>(rate));p={0.f,0.f,0.f,1.f,.50f,1.f,1.f};}
        else if(fx==Fx::Dynamics){dsp.emplace<DynamicsDSP>(rate);p={.60f,.40f,.10f,.18f,.55f,1.f,0.f,.10f,.50f,1.f};}
        else if(fx==Fx::RezFilter){dsp.emplace<RezFilterDSP>(rate);p={.33f,.70f,.50f,.85f,0.f,.50f,.70f,.40f,0.f,.75f};}
        else{dsp.emplace<Pilot>(static_cast<mda_pilot::Fx>(fx));const auto& v=std::get<Pilot>(dsp).p;std::copy(v.begin(),v.end(),p.begin());}
    }
    size_t count() const noexcept {
        if(auto* d=std::get_if<Pilot>(&dsp))return d->count();
        switch(fx){case Fx::Bandisto:return 10;case Fx::RoundPan:return 2;case Fx::SubSynth:return 6;case Fx::Stereo:return 5;case Fx::Splitter:return 7;case Fx::Delay:return 6;case Fx::ThruZero:return 5;case Fx::DubDelay:return 7;case Fx::MultiBand:return 13;case Fx::Ambience:case Fx::Detune:return 4;case Fx::RePsycho:return 7;case Fx::Tracker:case Fx::Vocoder:return 8;case Fx::Combo:return 7;case Fx::Leslie:return 9;case Fx::Dither:case Fx::VocInput:return 5;case Fx::TalkBox:return 4;case Fx::TestTone:return 8;case Fx::Degrade:return 6;case Fx::BeatBox:return 12;case Fx::SpecMeter:return 0;case Fx::Looplex:return 7;case Fx::Dynamics:case Fx::RezFilter:return 10;default:return 3;}
    }
    bool set(size_t index,float val) noexcept {
        if(index>=p.size()||index>=count()||!std::isfinite(val)||val<0||val>1)return false;
        std::visit([&](auto& d){using T=std::decay_t<decltype(d)>;if constexpr(std::is_same_v<T,Pilot>)d.set(index,val);else if constexpr(owned<T>)d->setParameter(int(index),val);else d.setParameter(int(index),val);},dsp);
        p[index]=val;edited=true;if(auto* v=std::get_if<VocInput>(&dsp);v&&v->track==0)coldPitch=p[1];return true;
    }
    float configurationSeed() const noexcept {return coldPitch;}
    // Configuration-only seed: last fixed-pitch setter, not tracked live DSP history.
    bool applySeed(float seed) noexcept {
        if(fx!=Fx::VocInput)return seed==-1.f;
        if(!std::isfinite(seed)||(seed!=-1.f&&(seed<0||seed>1)))return false;
        auto& v=std::get<VocInput>(dsp);if(!edited&&seed!=-1.f)return false;
        if(edited&&v.track==0&&seed!=p[1])return false;
        if(v.track!=0){if(seed<0)v.pstep=0;else{VocInput fixed(rate);fixed.setParameter(1,seed);v.pstep=fixed.pstep;}}
        coldPitch=seed;return true;
    }
    bool prepare(float sr) noexcept {
        if(!std::isfinite(sr)||sr<44100||sr>96000)return false;
        if(auto* loop=std::get_if<LooplexPtr>(&dsp)){if(!(*loop)->prepare(sr))return false;rate=sr;return true;}
        rate=sr;if(auto* d=std::get_if<Pilot>(&dsp))return d->prepare(sr);rebuildExtra();return true;
    }
    void reset() noexcept {if(auto* d=std::get_if<Pilot>(&dsp))d->reset();else rebuildExtra();}
    void finishRecall() noexcept {
        if(auto* box=std::get_if<BeatBoxPtr>(&dsp))(*box)->finishRecall();
        if(auto* loop=std::get_if<LooplexPtr>(&dsp))(*loop)->finishRecall();
    }
    const Spectrum* spectrum() const noexcept {
        const auto* meter=std::get_if<SpecMeterDSP>(&dsp);
        return meter?&meter->spectrum():nullptr;
    }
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
            else if constexpr(std::is_same_v<T,MultiBand>)return std::isfinite(d.gain1)&&std::isfinite(d.gain2)&&std::isfinite(d.gain3)&&std::isfinite(d.fb1)&&std::isfinite(d.fb2)&&std::isfinite(d.fb3);
            else if constexpr(std::is_same_v<T,Ambience>){if(!std::isfinite(d.fil)||d.pos<0||d.pos>1023)return false;for(auto buf:{d.buf1,d.buf2,d.buf3,d.buf4})for(size_t i=0;i<1024;++i)if(!std::isfinite(buf[i]))return false;return true;}
            else if constexpr(std::is_same_v<T,RePsychoPtr>){if(!std::isfinite(d->gai)||!std::isfinite(d->buf)||!std::isfinite(d->buf2)||d->tim<0||d->tim>22051)return false;for(float v:d->buffer)if(!std::isfinite(v))return false;for(float v:d->buffer2)if(!std::isfinite(v))return false;return true;}
            else if constexpr(std::is_same_v<T,DetunePtr>){if(!std::isfinite(d->pos1)||!std::isfinite(d->pos2)||d->pos1<0||d->pos1>4096||d->pos2<0||d->pos2>4096||d->pos0<0||d->pos0>=4096)return false;for(float v:d->buf)if(!std::isfinite(v))return false;return true;}
            else if constexpr(std::is_same_v<T,ThruZero>){if(!std::isfinite(d.phi)||!std::isfinite(d.fb1)||!std::isfinite(d.fb2)||!std::isfinite(d.deps)||d.bufpos<0||d.bufpos>2047)return false;for(float v:d.buffer)if(!std::isfinite(v))return false;for(float v:d.buffer2)if(!std::isfinite(v))return false;return true;}
            else if constexpr(std::is_same_v<T,Tracker>){for(float v:{d.phi,d.dphi,d.buf1,d.buf2,d.dn,d.bold,d.env,d.saw,d.dsaw,d.res1,d.res2,d.buf3,d.buf4})if(!std::isfinite(v))return false;return true;}
            else if constexpr(std::is_same_v<T,Vocoder>){if(!std::isfinite(d.kout)||(d.nbnd!=8&&d.nbnd!=16))return false;for(const auto& band:d.f)for(float v:band)if(!std::isfinite(v))return false;return true;}
            else if constexpr(std::is_same_v<T,Combo>){for(float v:{d.ff1,d.ff2,d.ff3,d.ff4,d.ff5,d.ff6,d.ff7,d.ff8,d.ff9,d.ff10,d.hh0,d.hh1})if(!std::isfinite(v))return false;if(d.bufpos<0||d.bufpos>=1000)return false;for(float v:d.buffer)if(!std::isfinite(v))return false;for(float v:d.buffe2)if(!std::isfinite(v))return false;return true;}
            else if constexpr(std::is_same_v<T,Leslie>){for(float v:{d.fbuf1,d.fbuf2,d.hspd,d.lspd,d.hphi,d.lphi,d.chp,d.dchp,d.clp,d.dclp,d.shp,d.dshp,d.slp,d.dslp})if(!std::isfinite(v))return false;if(d.hpos<0||d.hpos>200)return false;for(float v:d.hbuf)if(!std::isfinite(v))return false;return true;}
            else if constexpr(std::is_same_v<T,Shepard>)return std::isfinite(d.pos)&&std::isfinite(d.rate)&&d.pos>=0&&d.pos<=511&&d.rate>0&&d.rate<=2;
            else if constexpr(std::is_same_v<T,Dither>)return std::isfinite(d.sh1)&&std::isfinite(d.sh2)&&std::isfinite(d.sh3)&&std::isfinite(d.sh4);
            else if constexpr(std::is_same_v<T,VocInput>){for(float v:{d.pstep,d.sawbuf,d.lenv,d.henv,d.lbuf0,d.lbuf1,d.lbuf2,d.lbuf3})if(!std::isfinite(v))return false;return true;}
            else if constexpr(std::is_same_v<T,TalkBoxPtr>){if(d->N<1||d->N>1600||d->O<0||d->O>=50||d->pos<0||d->pos>=d->N||d->K<0||d->K>1)return false;for(float v:{d->emphasis,d->FX,d->d0,d->d1,d->d2,d->d3,d->d4,d->u0,d->u1,d->u2,d->u3,d->u4})if(!std::isfinite(v))return false;for(auto buf:{d->car0,d->car1,d->buf0,d->buf1})for(size_t i=0;i<1600;++i)if(!std::isfinite(buf[i]))return false;return true;}
            else if constexpr(std::is_same_v<T,Degrade>){for(const auto* c:{&d.left,&d.right}){if(c->conversionFault||c->tn<1||c->tcount<1||c->tcount>c->tn)return false;for(float v:{c->buf0,c->buf1,c->buf2,c->buf3,c->buf4,c->buf5,c->buf6,c->buf7,c->buf8,c->buf9})if(!std::isfinite(v))return false;}return true;}
            else if constexpr(std::is_same_v<T,SpecMeterDSP>||std::is_same_v<T,DynamicsDSP>||std::is_same_v<T,RezFilterDSP>)return d.finite();
            else if constexpr(std::is_same_v<T,BeatBoxPtr>||std::is_same_v<T,LooplexPtr>)return d->finite();
            else if constexpr(std::is_same_v<T,TestTone>){for(float v:{d.zz0,d.zz1,d.zz2,d.zz3,d.zz4,d.zz5,d.phi,d.dphi,d.sw,d.swd,d.swx,d.left,d.right})if(!std::isfinite(v))return false;return d.swt>=0;}
            else {if(!std::isfinite(d.phi)||d.bufpos<0||d.bufpos>4410)return false;for(float v:d.buffer)if(!std::isfinite(v))return false;return true;}},dsp);
    }
    bool process(std::span<const float> l,std::span<const float> r,std::span<float> a,std::span<float> b) noexcept {
        if(l.size()!=r.size()||l.size()!=a.size()||l.size()!=b.size()||l.size()>8192)return false;
        if(l.empty())return true;
        return std::visit([&](auto& d){using T=std::decay_t<decltype(d)>;
            if constexpr(std::is_same_v<T,Pilot>)return d.process(l,r,a,b);
            else {const float* in[]{l.data(),r.data()};float* out[]{a.data(),b.data()};if constexpr(std::is_same_v<T,DetunePtr>){float p1=d->pos1,p2=d->pos2,lf=float(d->buflen);for(size_t i=0;i<l.size();++i){p1-=d->dpos1;if(p1<0)p1+=lf;p2-=d->dpos2;if(p2<0)p2+=lf;if(!(p1>=0&&p1<=4096&&p2>=0&&p2<=4096))return false;}d->processReplacing(in,out,int(l.size()));}else if constexpr(owned<T>)d->processReplacing(in,out,int(l.size()));else d.processReplacing(in,out,int(l.size()));return true;}},dsp);
    }
};
}
