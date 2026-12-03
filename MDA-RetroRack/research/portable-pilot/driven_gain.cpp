#include "RezFilterLattice.hpp"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <limits>
#include <cstdlib>
using namespace rez_lattice;
void check(bool v){if(!v)std::abort();}
struct Original {double b0=0,b1=0;double step(double a,double i,double q,double g){double t=q*(2+i+1.1*i*i);b0+=i*(g*a-b0+t*(b0-b1));b1+=i*(b0-b1);return b1;}};
int main(){
 constexpr double q=.99,g=.5,input=.001;
 double lo=1.,hi=1.29;
 for(int j=0;j<60;++j){double m=(lo+hi)/2;Coeff c;if(coefficients(m,q,g,c))lo=m;else hi=m;}
 std::cout<<std::setprecision(12)<<"boundary="<<lo<<'\n';
 std::cout<<"distance,normalized_freq,nyquist_gain,peak_original,peak_candidate,max_difference\n";
 for(double distance:{.01,.001,.0001,.00001}){
  const double i=lo-distance,t=q*(2+i+1.1*i*i),d=(1-i)*(1+i*(t-1));
  const double denom=(2-i)*(2-i)+2*i*(1-i)*t;
  const double gain=i*i*g/denom;
  Coeff c;check(coefficients(i,q,g,c));Core p;Original r;double peak=0,old=0,diff=0;
  for(int n=0;n<2000000;++n){double a=(n&1)?-input:input,y=p.step(a,c),z=r.step(a,i,q,g);check(std::isfinite(y)&&std::isfinite(z)&&!p.failed());peak=std::max(peak,std::abs(y));old=std::max(old,std::abs(z));diff=std::max(diff,std::abs(y-z));}
  check(std::abs(peak-input*gain)<1e-6*std::max(1.,peak));check(diff<1e-6*std::max(1.,peak));check(std::abs(d)<1);
  std::cout<<distance<<','<<std::sqrt((i+.15)/1.5)<<','<<gain<<','<<old<<','<<peak<<','<<diff<<'\n';
  if(distance==.00001)check(peak>1.);
 }
 std::cout<<"PASS: accepted stable coefficients retain arbitrarily large stationary gain near pole boundary\n";
}
