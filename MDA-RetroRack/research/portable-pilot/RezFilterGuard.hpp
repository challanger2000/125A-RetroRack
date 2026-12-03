#pragma once
#include <cmath>
// Research only. The limits are explicit test-policy inputs, not hearing-safety claims.
// Original mda recurrence: Copyright (c) 2008 Paul Kellett, MIT.
namespace rez_guard {
enum class Fault { none, policy, input, poles, state, output };
struct Budget { float input, state, output; };
class Core {
    Budget budget;
    float b0=0.f,b1=0.f;
    Fault fault=Fault::none;
    static bool valid(Budget b) noexcept {
        return std::isfinite(b.input)&&std::isfinite(b.state)&&std::isfinite(b.output)
            && b.input>0.f&&b.state>0.f&&b.output>0.f&&b.output<=b.state
            && b.input<=16.f&&b.state<=64.f;
    }
    float trip(Fault f) noexcept { fault=f;b0=b1=0.f;return 0.f; }
public:
    explicit Core(Budget b) noexcept:budget(b){reset();}
    Fault status() const noexcept {return fault;}
    void reset() noexcept {b0=b1=0.f;fault=valid(budget)?Fault::none:Fault::policy;}
    float step(float a,float i,float q,float g) noexcept {
        if(fault!=Fault::none)return 0.f;
        if(!std::isfinite(a)||std::abs(a)>budget.input||!std::isfinite(i)||i<0.f||i>1.3f
            ||!std::isfinite(q)||q<0.f||q>.99f||!std::isfinite(g)||g<0.f||g>5.f)return trip(Fault::input);
        // Same float coefficient and arithmetic as the legacy kernel.
        const float t=q+q*(1.0f+i*(1.0f+1.1f*i));
        // Factorized Jury inequalities; i==0 is an intentional state hold.
        const double x=i,y=t;
        if(i>0.f&&((2-x)*(2-x)+2*x*(1-x)*y<=0.0||2-x-(1-x)*y<=0.0))return trip(Fault::poles);
        float c0=b0,c1=b1;
        c0+=i*(g*a-c0+t*(c0-c1));
        c1+=i*(c0-c1);
        if(!std::isfinite(c0)||!std::isfinite(c1)||std::abs(c0)>budget.state)return trip(Fault::state);
        if(std::abs(c1)>budget.output)return trip(Fault::output);
        b0=c0;b1=c1;return b1;
    }
};
}
