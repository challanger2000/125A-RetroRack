#pragma once
#include <cmath>
// Research only: alternate state realization of mda RezFilter.
// Original filter recurrence: Copyright (c) 2008 Paul Kellett, MIT.
namespace rez_lattice {
struct Coeff { double k1=0,k2=0,s=0,b0=0,b1=0; bool hold=false; };
inline bool coefficients(double i,double q,double g,Coeff& c) noexcept {
    if(!std::isfinite(i)||!std::isfinite(q)||!std::isfinite(g)||i<0||i>1.3||q<0||q>.99||g<0||g>5)return false;
    if(i==0){c={};c.hold=true;return true;}
    const double t=q*(2+i+1.1*i*i),a=1+i*(t-1),d=(1-i)*a;
    if(!(std::abs(d)<1))return false;
    const double u=i*i/(1+d);
    if(!(u>0&&u<2))return false;
    const double k1=u-1,s=std::sqrt(u*(2-u)),b0=i*i*g;
    // h1 = trace(A)*h0. Avoid cancellation and division by a tiny s.
    const double b1=(i*g)*k1*d*std::sqrt((1+d)/(2-u));
    if(!std::isfinite(b1))return false;
    c={k1,d,s,b0,b1,false};return true;
}
class Core {
    double x=0,y=0;
    bool fault=false;
public:
    void reset() noexcept {x=y=0;fault=false;}
    bool failed() const noexcept {return fault;}
    double step(double input,const Coeff& c) noexcept {
        if(fault)return 0;
        if(!std::isfinite(input)){fault=true;x=y=0;return 0;}
        if(c.hold)return x;
        const double a=-c.k1*x-c.s*y+c.b0*input;
        const double b=c.k2*(c.s*x-c.k1*y)+c.b1*input;
        if(!std::isfinite(a)||!std::isfinite(b)){fault=true;x=y=0;return 0;}
        x=a;y=b;return x;
    }
    double norm() const noexcept{return std::hypot(x,y);}
};
}
