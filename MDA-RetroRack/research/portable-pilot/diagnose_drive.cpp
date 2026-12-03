#include "RezFilterCandidateFast.hpp"
#include <array>
#include <iostream>
#include <cmath>
#include <cstdlib>
#include <iomanip>
using namespace rez_candidate;
void check(bool v){if(!v)std::abort();}
int main(){
 std::cout<<std::setprecision(10);
 // At i=1 the original recurrence reduces to b1=g*(L+R).
 for(double gain:{.5,1.}){
  Filter strict(48000,{8,1,16,1}),wide(48000,{8,1,64,64});
  for(auto* f:{&strict,&wide}){check(f->set(0,std::sqrt(1.15/1.5)));check(f->set(1,1)&&f->set(9,1)&&f->set(3,.5)&&f->set(6,.5)&&f->set(2,gain));}
  double ref=.5*std::pow(10.,2*gain-1)*.4;double a=strict.step(.2,.2),b=wide.step(.2,.2);check(std::abs(b-ref)<1e-12);check(strict.status()==(ref>1?Fault::output:Fault::none));check(std::abs(a-(ref>1?0:ref))<1e-12);std::cout<<"static gain control="<<gain<<" expected="<<ref<<" strict="<<a<<" wide="<<b<<'\n';
 }
 for(double level:{.01,.05,.1,.25,.5,1.}){
  std::array<unsigned,6> strictCount{},wideCount{};double peak=0;unsigned rng=123;auto next=[&](){rng=rng*1664525u+1013904223u;return double(rng>>8)/16777215.;};
  for(int s=0;s<100;++s){Filter strict(48000,{8,1,16,1}),wide(48000,{8,1,64,64});
   for(int k=0;k<4096;++k){if(k%7==0){double f=next(),q=next(),g=next();for(auto* p:{&strict,&wide})check(p->set(0,f)&&p->set(1,q)&&p->set(2,g));}double r=(next()*2-1)*level,l=(next()*2-1)*level;double a=strict.step(l,r),b=wide.step(l,r);check(std::isfinite(a)&&std::isfinite(b)&&std::abs(a)<=1&&std::abs(b)<=64);if(strict.status()==Fault::none)check(a==b);peak=std::max(peak,std::abs(b));}
   ++strictCount[unsigned(strict.status())];++wideCount[unsigned(wide.status())];
  }
  std::cout<<"input="<<level<<" strict none/policy/input/coeff/state/output=";for(auto v:strictCount)std::cout<<v<<'/';std::cout<<" wide=";for(auto v:wideCount)std::cout<<v<<'/';std::cout<<" wide_peak="<<peak<<'\n';
 }
}
