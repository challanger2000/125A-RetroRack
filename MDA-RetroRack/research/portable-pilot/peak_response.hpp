#pragma once
#include <cmath>
#include <algorithm>
// Research only: exact stationary sinusoidal peak of the original mda RezFilter.
// This is not a time-varying or bounded-input peak-output safety certificate.
namespace rez_response {
struct Peak {double ratio, cosine;};
inline bool peak(double i,double q,Peak& result) noexcept {
    if(!std::isfinite(i)||!std::isfinite(q)||i<=0||i>1.3||q<0||q>.99)return false;
    const double t=q*(2+i+1.1*i*i),a=1+i*(t-1),d=(1-i)*a;
    const double dc=i*i,ny=(2-i)*(2-i)+2*i*(1-i)*t;
    if(!(ny>0&&std::abs(d)<1))return false;
    const double trace=1+d-dc;
    double c=ny<dc?-1:1,den=std::min(ny,dc);
    if(d>0){
        const double v=trace*(1+d)/(4*d);
        if(v>-1&&v<1){
            const double re=(1+d)*v-trace;
            const double im2=(1-d)*(1-d)*(1-v)*(1+v);
            const double h=std::sqrt(re*re+im2);
            if(h<den){den=h;c=v;}
        }
    }
    if(!(den>0))return false;
    result={dc/den,c};return std::isfinite(result.ratio);
}
}
