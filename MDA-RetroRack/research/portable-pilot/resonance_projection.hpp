#pragma once
#include "peak_response.hpp"
#include "RezFilterLattice.hpp"
// Research only. A relative stationary sinusoidal gain budget is not an output safety limit.
namespace rez_projection {
struct Result { double resonance=0; rez_lattice::Coeff coeff{}; bool restricted=false; };
inline bool project(double i,double q,double g,double ratio,Result& result) noexcept {
    if(!std::isfinite(i)||!std::isfinite(q)||!std::isfinite(g)||!std::isfinite(ratio)
        ||i<0||i>1.3||q<0||q>.99||g<0||g>5||ratio<4||ratio>64)return false;
    auto admissible=[&](double v){rez_response::Peak p;return rez_response::peak(i,v,p)&&p.ratio<=ratio;};
    if(i==0||admissible(q)){
        rez_lattice::Coeff c;if(!rez_lattice::coefficients(i,q,g,c))return false;
        result={q,c,false};return true;
    }
    // q=0 is stable for 0<i<=1.3; its maximum relative gain is <= (1.3/.7)^2 <4.
    // Maintain a verified admissible lower endpoint; never assume a failed midpoint is safe.
    if(!admissible(0))return false;
    double lo=0,hi=q;
    for(int k=0;k<32;++k){const double mid=(lo+hi)*.5;if(admissible(mid))lo=mid;else hi=mid;}
    rez_lattice::Coeff c;
    if(!admissible(lo)||!rez_lattice::coefficients(i,lo,g,c))return false;
    result={lo,c,true};return true;
}
}
