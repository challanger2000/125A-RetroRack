#pragma once
#include "../research/portable-pilot/RezFilterLattice.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

// mda RezFilter modulation and stationary transfer, Paul Kellett, 2008 (MIT).
// The Schur implementation keeps a common state under modulated coefficients.
namespace mda_rack {
class RezFilterDSP {
    std::array<double,10> p{.33,.70,.50,.85,0.,.50,.70,.40,0.,.75};
    double rate, center{}, resonance{}, output{}, ceiling{}, sensitivity{};
    double attack{}, release{}, depth{}, speed{}, threshold{};
    double envelope{}, triggerEnvelope{}, phase{}, lfo{}, lastCutoff{-1.};
    bool sampleHold{}, triggered{}, triggerAttack{};
    std::uint32_t randomState{1};
    rez_lattice::Core core;
    rez_lattice::Coeff coefficients{};

    void update() noexcept {
        center=1.5*p[0]*p[0]-.15;
        resonance=.99*std::pow(p[1],.3);
        output=.5*std::pow(10.,2.*p[2]-1.);
        // At i=1 the original transfer is a scalar feed-through at every
        // resonance. i>1 introduces a negative-determinant domain in the
        // original recurrence with unbounded Nyquist gain near its pole.
        ceiling=std::min({1.,.99+.3*p[1],1.3*p[9]});
        sensitivity=2.*(p[3]-.5)*(p[3]-.5)*(p[3]>.5?1.:-1.);
        attack=std::pow(10.,-.01-4.*p[4]);
        release=1.-std::pow(10.,-2.-4.*p[5]);
        depth=2.*(p[6]-.5)*(p[6]-.5);
        speed=6.2832*std::pow(10.,3.*p[7]-1.5)/rate;
        sampleHold=p[6]<.5;
        if(sampleHold){speed*=.15915;depth*=.001;}
        threshold=p[8]<.1?0.:3.*p[8]*p[8];
        lastCutoff=-1.;
    }

    double next(double input) noexcept {
        const auto level=std::abs(input);
        if(threshold==0.)
            envelope=level>envelope?envelope+attack*(level-envelope):envelope*release;
        else {
            envelope=level>envelope?level:envelope*release;
            if(envelope>threshold&&!triggered) {
                triggerAttack=true;
                if(sampleHold)phase=2.;
            }
            triggered=envelope>threshold;
            if(triggerAttack){
                triggerEnvelope+=attack*(1.-triggerEnvelope);
                if(triggerEnvelope>.999)triggerAttack=false;
            }else triggerEnvelope*=release;
        }
        if(!sampleHold) lfo=depth*std::sin(phase);
        else if(phase>1.){
            randomState=randomState*214013u+2531011u;
            lfo=depth*(int((randomState>>16)&32767u)%2000-1000);
            phase=0.;
        }
        phase+=speed;
        if(!sampleHold&&phase>=6.283185307179586)phase-=6.283185307179586;
        const auto cutoff=std::clamp(center+sensitivity*envelope+lfo,0.,ceiling);
        if(cutoff!=lastCutoff) {
            if(!rez_lattice::coefficients(cutoff,resonance,output,coefficients)){
                // Below representable pole separation this is the exact
                // i=0 state-hold boundary in the original recurrence.
                coefficients={};
                coefficients.hold=true;
            }
            lastCutoff=cutoff;
        }
        return core.step(input,coefficients);
    }
public:
    explicit RezFilterDSP(float sr) noexcept:rate(sr){update();}
    void setParameter(int index,float value) noexcept{
        p[static_cast<std::size_t>(index)]=value;
        update();
    }
    bool finite()const noexcept{return !core.failed();}
    void processReplacing(const float** in,float** out,int frames) noexcept{
        for(int n=0;n<frames;++n){
            const auto v=static_cast<float>(next(double(in[0][n])+double(in[1][n])));
            out[0][n]=out[1][n]=v;
        }
    }
};
}
