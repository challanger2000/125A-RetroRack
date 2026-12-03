#include "peak_response.hpp"
#include <array>
#include <complex>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <numbers>
void check(bool v){if(!v)std::abort();}
double direct(double i,double q,double c){
    const double t=q*(2+i+1.1*i*i),a=1+i*(t-1),d=(1-i)*a,trace=a+1-i-i*i*t;
    const std::complex<double> z(c,std::sqrt(std::max(0.,1-c*c)));
    return i*i/std::abs(1.-trace*z+d*z*z);
}
int main(){
 int stable=0,rejected=0;double worst=0;std::array<int,5> bins{};std::array<double,5> limits{1.,2.,4.,8.,16.};
 for(int qi=0;qi<=100;++qi)for(int ii=1;ii<=1290;++ii){
    double q=.99*qi/100.,i=ii/1000.;rez_response::Peak p;
    if(!rez_response::peak(i,q,p)){++rejected;continue;}
    ++stable;check(p.ratio>=1.&&p.cosine>=-1.&&p.cosine<=1.);
    double actual=direct(i,q,p.cosine);double rel=std::abs(actual-p.ratio)/p.ratio;worst=std::max(worst,rel);check(rel<1e-8);
    for(int k=0;k<=32;++k)check(direct(i,q,std::cos(k*std::numbers::pi/32))<=p.ratio*(1.+1e-8));
    for(size_t k=0;k<limits.size();++k)if(p.ratio<=limits[k]*(1+1e-12))++bins[k];
 }
 std::cout<<std::setprecision(12)<<"stable="<<stable<<" rejected="<<rejected<<" max_relative_direct_error="<<worst<<'\n';
 for(size_t k=0;k<limits.size();++k)std::cout<<"ratio <= "<<limits[k]<<": "<<bins[k]<<'\n';
 // Independent special cases: no resonance (two cascaded one-pole filters),
 // i=1 (constant one-sample gain), and the previous high-gain example.
 rez_response::Peak p;
 check(rez_response::peak(.5,0,p)&&p.ratio==1.);
 check(rez_response::peak(1,.99,p)&&p.ratio==1.);
 check(rez_response::peak(1.08795024574,.99,p)&&p.ratio>9000&&p.cosine==-1.);
 check(!rez_response::peak(1.287,.99,p));check(!rez_response::peak(0,.99,p));
 std::cout<<"PASS: stationary sinusoidal gain analytic oracle agrees with direct complex response\n";
}
