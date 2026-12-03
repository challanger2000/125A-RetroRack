#include "projection_fast.hpp"
#include <array>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <iomanip>
#include <vector>
using rez_projection::Result;
void check(bool v){if(!v)std::abort();}
struct P {double i,q,ratio;};
int main(){
 int exact=0,changed=0;double worst=0,peakdiff=0;
 std::vector<P> slowCases;
 for(double limit:{4.,8.,16.,64.})for(int qi=0;qi<=100;++qi)for(int ii=1;ii<=1290;++ii){
   double q=.99*qi/100.,i=ii/1000.;Result a,b;
   check(rez_projection::project(i,q,.5,limit,a)&&rez_fast::project(i,q,.5,limit,b));
   check(a.restricted==b.restricted);check(b.resonance<=q&&b.resonance>=0);
   rez_response::Peak pa,pb;check(rez_response::peak(i,b.resonance,pb)&&pb.ratio<=limit);
   check(rez_response::peak(i,a.resonance,pa));
   worst=std::max(worst,std::abs(a.resonance-b.resonance));peakdiff=std::max(peakdiff,std::abs(pa.ratio-pb.ratio));
   if(!a.restricted){check(a.resonance==b.resonance&&a.coeff.k1==b.coeff.k1&&a.coeff.k2==b.coeff.k2&&a.coeff.s==b.coeff.s&&a.coeff.b0==b.coeff.b0&&a.coeff.b1==b.coeff.b1);++exact;}
   else {++changed;slowCases.push_back({i,q,limit});}
 }
 std::cout<<std::setprecision(12)<<"grid="<<exact+changed<<" unchanged="<<exact<<" restricted="<<changed<<" max_q_delta="<<worst<<" max_ratio_delta="<<peakdiff<<'\n';
 check(worst<=.99/65536.+1e-9);check(peakdiff<.1);
 Result r;check(rez_fast::project(0,.99,.5,8,r)&&r.coeff.hold);check(!rez_fast::project(.5,.99,.5,3,r));
 // Random near endpoints and full domain, compare to prior implementation.
 uint32_t rng=123;auto next=[&](){rng=rng*1664525u+1013904223u;return double(rng>>8)/16777215.;};
 for(int n=0;n<100000;++n){double i=n%3==0?1.+1e-6*(next()-.5):1.3*next(),q=.99*next(),lim=4+60*next();Result a,b;
   check(rez_projection::project(i,q,.5,lim,a)&&rez_fast::project(i,q,.5,lim,b));check(a.restricted==b.restricted&&std::abs(a.resonance-b.resonance)<=.99/65536.+1e-9);
   if(i>0){rez_response::Peak pk;check(rez_response::peak(i,b.resonance,pk)&&pk.ratio<=lim);}
 }
 std::cout<<"random=100000 PASS\n";
 // Timing is local comparative microbenchmark only. Keep results observable.
 auto time=[&](auto fn){double sum=0;auto t0=std::chrono::steady_clock::now();for(int rep=0;rep<4;++rep)for(auto x:slowCases){Result r;check(fn(x.i,x.q,.5,x.ratio,r));sum+=r.resonance;}auto t1=std::chrono::steady_clock::now();check(sum>0);return std::chrono::duration<double,std::nano>(t1-t0).count()/(4*slowCases.size());};
 for(int n=0;n<3;++n){double a=time(rez_projection::project),b=time(rez_fast::project);std::cout<<"timing ns/restricted coefficient old="<<a<<" new="<<b<<" speedup="<<a/b<<'\n';}
}
