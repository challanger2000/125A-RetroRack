// Standalone exploratory TalkBox LPC autocorrelation comparison.
// Original recurrence from Batch8DSP.hpp, TalkBox::lpc (MIT, Paul Kellett).
// Candidate changes traversal only: each lag retains its original addition order.
// GCC -std=c++20 -O3 -ffp-contract=off -fno-fast-math
// Not a product change, full LPC test, native host test or realtime qualification.
// Local measured result: 1275000 bit-exact correlations; mean old/new us
// orders 9: 12.769/4.068; 28: 34.272/5.957; 47: 60.914/7.495.
// Timing is exploratory, unpaced and machine-dependent.
#include <array>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <random>
#include <cstring>
using R=std::array<float,50>; using B=std::array<float,1600>;
__attribute__((noinline)) R original(const B& b,int n,int o){R r{};int nn=n;for(int j=0;j<=o;j++,nn--){r[j]=0.f;for(int i=0;i<nn;i++)r[j]+=b[i]*b[i+j];}return r;}
__attribute__((noinline)) R candidate(const B& b,int n,int o){R r{};const int common=n-o;for(int i=0;i<common;i++){const float x=b[i];for(int j=0;j<=o;j++)r[j]+=x*b[i+j];}for(int i=common;i<n;i++){const float x=b[i];for(int j=0;j<n-i;j++)r[j]+=x*b[i+j];}return r;}
int main(){std::mt19937 rng(1717);std::uniform_real_distribution<float>d(-1,1);B b{};size_t checks=0;for(int t=0;t<200;t++){for(auto& x:b)x=d(rng)*std::pow(10.f,float(t%15-7));for(int n:{130,720,783,1567,1600})for(int o=0;o<50;o++){auto a=original(b,n,o),c=candidate(b,n,o);if(std::memcmp(a.data(),c.data(),sizeof(R)))return 1;checks+=o+1;}}std::printf("bit exact %zu correlations\n",checks); using C=std::chrono::steady_clock;volatile float sink=0;for(int o:{9,28,47}){double a=0,c=0;for(int k=0;k<2000;k++){b[k%1600]=d(rng);auto measure=[&](auto fn,double& sum){auto s=C::now();auto r=fn(b,1567,o);auto e=C::now();sink=r[k%(o+1)];sum+=std::chrono::duration<double,std::micro>(e-s).count();};if(k%2){measure(original,a);measure(candidate,c);}else{measure(candidate,c);measure(original,a);}}std::printf("order %d original %.3f us candidate %.3f us ratio %.2f\n",o,a/2000,c/2000,a/c);}return sink==123456.f;}
