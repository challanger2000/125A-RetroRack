#include "resonance_projection.hpp"
#include <array>
#include <complex>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <numbers>
using namespace rez_projection;
void check(bool v){if(!v)std::abort();}
double direct(double i,double q,double c){
    const double t=q*(2+i+1.1*i*i),a=1+i*(t-1),d=(1-i)*a,trace=a+1-i-i*i*t;
    const std::complex<double> z(c,std::sqrt(std::max(0.,1-c*c)));
    return i*i/std::abs(1.-trace*z+d*z*z);
}
bool identical(const rez_lattice::Coeff& a,const rez_lattice::Coeff& b){return a.k1==b.k1&&a.k2==b.k2&&a.s==b.s&&a.b0==b.b0&&a.b1==b.b1&&a.hold==b.hold;}
int main(){
 std::cout<<std::setprecision(12);
 for(double limit:{4.,8.,16.}){
  int untouched=0,restricted=0;double worst=0,largestChange=0;
  for(int qi=0;qi<=100;++qi)for(int ii=1;ii<=1290;++ii){
   double q=.99*qi/100.,i=ii/1000.;Result r;check(project(i,q,.5,limit,r));check(r.resonance>=0&&r.resonance<=q);
   rez_response::Peak orig,now;bool ok=rez_response::peak(i,q,orig)&&orig.ratio<=limit;
   check(rez_response::peak(i,r.resonance,now));check(now.ratio<=limit);check(ok==!r.restricted);
   if(ok){rez_lattice::Coeff old;check(rez_lattice::coefficients(i,q,.5,old));check(r.resonance==q&&identical(r.coeff,old));++untouched;}
   else{check(r.resonance<q);++restricted;largestChange=std::max(largestChange,q-r.resonance);}
   double h=direct(i,r.resonance,now.cosine);check(h<=limit*(1+1e-8));worst=std::max(worst,h);
   for(int k=0;k<=32;++k)check(direct(i,r.resonance,std::cos(k*std::numbers::pi/32))<=limit*(1+1e-8));
  }
  std::cout<<"ratio="<<limit<<" unchanged="<<untouched<<" restricted="<<restricted<<" max_direct_gain="<<worst<<" max_q_change="<<largestChange<<'\n';
 }
 Result r;check(project(0,.99,.5,4,r)&&r.coeff.hold&&!r.restricted);
 check(!project(.5,.99,.5,3,r));check(!project(.5,.99,.5,std::nan(""),r));check(!project(.5,.99,6,4,r));
 // The previously unstable high-cutoff setting must be mapped, not muted.
 check(project(1.287,.99,.5,4,r)&&r.restricted);
 rez_lattice::Core p;double peak=0;for(int n=0;n<100000;++n){double a=(n&1)?-.001:.001;double y=p.step(a,r.coeff);check(std::isfinite(y)&&!p.failed());peak=std::max(peak,std::abs(y));}check(peak>0&&peak<.01);
 std::cout<<"Previously unstable fixed coefficient: q="<<r.resonance<<" driven peak="<<peak<<" FS\n";
 // A stationary bound must not be relabeled as an arbitrary-input bound.
 // Construct the exact sign-aligned FIR-prefix maximizing input at one output instant.
 check(project(.5,.99,.5,4,r));rez_lattice::Core impulse;std::array<double,2048> h{};double sum=0;
 for(size_t n=0;n<h.size();++n){h[n]=impulse.step(n==0?1.:0.,r.coeff);sum+=std::abs(h[n]);}
 rez_lattice::Core forced;double out=0;for(size_t n=0;n<h.size();++n)out=forced.step(std::copysign(.001,h[h.size()-1-n]),r.coeff);
 check(std::abs(out-.001*sum)<1e-12);std::cout<<"Sign-aligned bounded input peak="<<out<<" FS, FIR prefix L1="<<sum<<'\n';
 std::cout<<"PASS: stationary projection, not full driven safety\n";
}
