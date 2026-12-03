#pragma once
#include "resonance_projection.hpp"
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <span>
// Isolated research candidate. Original mda RezFilter modulation: Paul Kellett, MIT.
// Exclusive ownership; no concurrent control/render. Explicit experimental policy, no release defaults.
namespace rez_candidate {
struct Policy { double ratio,input,state,output; };
enum class Fault { none, policy, input, coefficient, state, output };
class Filter {
    Policy policy;
    std::array<double,10> params{.33,.70,.50,.85,0,.50,.70,.40,0,.75};
    double rate,ff=0,q=0,g=0,fm=0,fe=0,att=0,rel=0,fl=0,dp=0,th=0;
    double env=0,e2=0,phase=0,bl=0;
    bool sh=false,trigger=false,attack=false;
    uint32_t rng=1;
    rez_lattice::Core core;
    rez_projection::Result cached{};
    double lastI=-1,lastQ=-1,lastG=-1;
    Fault fault=Fault::none;
    bool valid() const noexcept {
        return std::isfinite(rate)&&rate>=8000&&rate<=192000&&
            std::isfinite(policy.ratio)&&policy.ratio>=4&&policy.ratio<=64&&
            std::isfinite(policy.input)&&policy.input>0&&policy.input<=16&&
            std::isfinite(policy.state)&&policy.state>0&&policy.state<=64&&
            std::isfinite(policy.output)&&policy.output>0&&policy.output<=policy.state;
    }
    void update() noexcept {
        const auto& p=params;
        ff=1.5*p[0]*p[0]-.15;q=.99*std::pow(p[1],.3);g=.5*std::pow(10.,2*p[2]-1);
        fm=std::min(.99+.3*p[1],1.3*p[9]);fe=2*(.5-p[3])*(.5-p[3]);if(p[3]<=.5)fe=-fe;
        att=std::pow(10.,-.01-4*p[4]);rel=1-std::pow(10.,-2-4*p[5]);
        sh=p[6]<.5;fl=2*(p[6]-.5)*(p[6]-.5);dp=6.2832*std::pow(10.,3*p[7]-1.5)/rate;
        if(sh){dp*=.15915;fl*=.001;}th=p[8]<.1?0:3*p[8]*p[8];
    }
    double trip(Fault f) noexcept {fault=f;core.reset();return 0;}
public:
    Filter(double sr,Policy p) noexcept:policy(p),rate(sr){reset();if(valid())update();}
    Fault status() const noexcept{return fault;}
    bool restricted() const noexcept{return cached.restricted;}
    bool set(unsigned id,double v) noexcept {
        if(!valid()||id>=params.size()||!std::isfinite(v)||v<0||v>1)return false;
        params[id]=v;update();return true;
    }
    void reset() noexcept {
        env=e2=phase=bl=0;trigger=attack=false;rng=1;core.reset();cached={};lastI=lastQ=lastG=-1;
        fault=valid()?Fault::none:Fault::policy;
    }
    double step(double l,double r) noexcept {
        if(fault!=Fault::none)return 0;
        if(!std::isfinite(l)||!std::isfinite(r)||std::abs(l)>policy.input||std::abs(r)>policy.input)return trip(Fault::input);
        double a=l+r,v=std::abs(a);
        if(th==0)env=v>env?env+att*(v-env):env*rel;
        else {env=v>env?v:env*rel;if(env>th){if(!trigger){attack=true;if(sh)phase=2;}trigger=true;}else trigger=false;
            if(attack){e2+=att*(1-e2);if(e2>.999)attack=false;}else e2*=rel;}
        if(!sh)bl=fl*std::sin(phase);else if(phase>1){rng=rng*214013u+2531011u;bl=fl*(int((rng>>16)&32767u)%2000-1000);phase=0;}
        phase+=dp;if(!sh&&phase>=6.283185307179586)phase=std::fmod(phase,6.283185307179586);
        const double i=std::clamp(ff+fe*env+bl,0.,fm);
        if(i!=lastI||q!=lastQ||g!=lastG){if(!rez_projection::project(i,q,g,policy.ratio,cached))return trip(Fault::coefficient);lastI=i;lastQ=q;lastG=g;}
        const double y=core.step(a,cached.coeff);
        if(core.failed()||!std::isfinite(y)||core.norm()>policy.state)return trip(Fault::state);
        if(std::abs(y)>policy.output)return trip(Fault::output);
        return y;
    }
    bool render(std::span<const float> l,std::span<const float> r,std::span<float> a,std::span<float> b) noexcept {
        if(l.size()!=r.size()||l.size()!=a.size()||l.size()!=b.size())return false;
        for(size_t n=0;n<l.size();++n){const float y=float(step(l[n],r[n]));a[n]=b[n]=y;}return true;
    }
};
}
