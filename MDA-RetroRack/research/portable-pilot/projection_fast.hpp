#pragma once
#include "resonance_projection.hpp"
// Research only: optimize stationary projection, not a safety guarantee.
namespace rez_fast {
inline bool project(double i,double q,double g,double ratio,rez_projection::Result& result) noexcept {
    if(!std::isfinite(i)||!std::isfinite(q)||!std::isfinite(g)||!std::isfinite(ratio)
        ||i<0||i>1.3||q<0||q>.99||g<0||g>5||ratio<4||ratio>64)return false;
    auto admissible=[&](double v){rez_response::Peak p;return rez_response::peak(i,v,p)&&p.ratio<=ratio;};
    auto finish=[&](double v,bool restricted){rez_lattice::Coeff c;if(!rez_lattice::coefficients(i,v,g,c))return false;result={v,c,restricted};return true;};
    if(i==0||admissible(q))return finish(q,false);
    // For i>1 the Nyquist gain imposes a linear upper bound on q.
    // Always validate the resulting endpoint against the full peak oracle.
    if(i>1){
        const double cap=((2-i)*(2-i)-i*i/ratio)/(2*i*(i-1)*(2+i+1.1*i*i));
        const double v=std::min(q,std::max(0.,cap));
        if(v<q && admissible(v))return finish(v,true);
        // A rounded boundary can fail by a few ULPs. Step safely below it.
        const double below=v*(1-1e-12);
        if(below<q && admissible(below))return finish(below,true);
    }
    if(!admissible(0))return false;
    double lo=0,hi=q;
    for(int k=0;k<16;++k){const double mid=(lo+hi)*.5;if(admissible(mid))lo=mid;else hi=mid;}
    if(!admissible(lo))return false;
    return finish(lo,true);
}
}
