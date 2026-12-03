#include "RezFilterLattice.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <limits>
using namespace rez_lattice;
void check(bool v){if(!v)std::abort();}
struct Original {double b0=0,b1=0;double step(double a,double i,double q,double g){double t=q*(2+i+1.1*i*i);b0+=i*(g*a-b0+t*(b0-b1));b1+=i*(b0-b1);return b1;}};
int main(){
 int cases=0;double worst=0;
 for(double q:{0.,.3,.6,.9,.99})for(double i:{.001,.01,.05,.1,.2,.5,.8,1.,1.05,1.1,1.2,1.29}){
  Coeff c;if(!coefficients(i,q,.5,c))continue;
  Core p;Original r;for(int n=0;n<4096;++n){double a=n==0?1.:0.;double y=p.step(a,c),z=r.step(a,i,q,.5);check(!p.failed()&&std::isfinite(y));worst=std::max(worst,std::abs(y-z));}++cases;
 }
 check(cases==50&&worst<1e-9);std::cout<<std::setprecision(9)<<"Frozen impulse cases "<<cases<<", max abs error "<<worst<<'\n';
 for(double speed:{.0001,.001,.01}){Core p;Original r;double err=0,energy=0;for(int n=0;n<8192;++n){double i=.5+.05*std::sin(n*speed),a=.001*std::sin(n*.07);Coeff c;check(coefficients(i,.99,.5,c));double y=p.step(a,c),z=r.step(a,i,.99,.5);err+=(y-z)*(y-z);energy+=z*z;}double rel=std::sqrt(err/energy);check(rel<.001);std::cout<<"Modulation "<<speed<<", relative RMS error "<<rel<<'\n';}
 Core p;Original r;double peak=0,old=0;for(int n=0;n<4000;++n){double i=n%2?1.:.5,a=n==0?.001:0.;Coeff c;check(coefficients(i,.99,.5,c));double before=p.norm();double y=p.step(a,c);if(n)check(p.norm()<=before+1e-15);peak=std::max(peak,std::abs(y));old=std::max(old,std::abs(r.step(a,i,.99,.5)));}check(old>1&&peak<.001&&p.norm()<1e-12);std::cout<<"Alternating original peak "<<old<<", lattice peak "<<peak<<'\n';
 Coeff c;check(!coefficients(1.287,.99,.5,c));check(!coefficients(.5,.99,std::numeric_limits<double>::quiet_NaN(),c));check(coefficients(0,.99,.5,c)&&c.hold);check(p.step(.1,c)==0);
 // Arbitrary accepted coefficient switching: verify zero-input non-expansion after excitation.
 unsigned rng=123;auto random=[&](){rng=rng*1664525u+1013904223u;return double(rng>>8)/16777215.;};int accepted=0,rejected=0;
 for(int scene=0;scene<1000;++scene){p.reset();check(coefficients(.5,.99,.5,c));p.step(.001,c);for(int n=0;n<2048;++n){if(!coefficients(1.29*random(),.99*random(),.5,c)){++rejected;continue;}double before=p.norm();p.step(0,c);check(!p.failed()&&p.norm()<=before+1e-15);++accepted;}}
 check(accepted>0&&rejected>0);std::cout<<"Zero-input switching checks "<<accepted<<", rejected coefficient sets "<<rejected<<'\n';
 check(coefficients(.5,.9,.5,c));p.reset();check(p.step(std::numeric_limits<double>::infinity(),c)==0&&p.failed());p.reset();check(!p.failed());std::cout<<"PASS\n";
}
