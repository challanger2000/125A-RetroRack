#include "Pilot.hpp"
#include <cstdio>
#include <cstdlib>
#include <limits>
using namespace mda_pilot;
void check(bool b){if(!b)std::abort();}
int main(){unsigned scenes=0,changed=0,controls=0;size_t words=0,different=0;float maxdiff=0;
for(float rate:{44100.f,48000.f,96000.f})for(float level:{.2f,.4f,.7f,.95f})for(unsigned lane=0;lane<5;++lane){
 Kernel live(Fx::Limiter),cold(Fx::Limiter),same(Fx::Limiter);check(live.prepare(rate)&&cold.prepare(rate)&&same.prepare(rate));
 auto original=live.p;check(live.set(lane,original[lane]>.5f?.25f:.75f));check(live.set(lane,original[lane]));check(live.p==cold.p&&live.s==cold.s);
 // No signal history or detector differences before render.
 check(same.set(lane,original[lane]));check(live.c==same.c);
 std::array<float,256> l{},r{},a{},b{},c{},d{},e{},f{};
 for(int i=0;i<256;++i){l[i]=level*std::sin(float(i+1)*.43f);r[i]=level*.9f*std::sin(float(i+1)*.43f);}
 check(live.process(l,r,a,b)&&cold.process(l,r,c,d)&&same.process(l,r,e,f));check(a==e&&b==f);++controls;
 bool diff=false;for(int i=0;i<256;++i){for(auto [x,y]:{std::pair{a[i],c[i]},std::pair{b[i],d[i]}}){check(std::isfinite(x)&&std::isfinite(y));if(x!=y){diff=true;++different;maxdiff=std::max(maxdiff,std::abs(x-y));}++words;}}
 if(diff)++changed; ++scenes;
 if(lane==0)std::printf("rate=%.0f level=%.2f diff=%d attack live=%.9g cold=%.9g\n",rate,level,diff,live.c[2],cold.c[2]);
}
std::printf("scenes=%u different=%u control=%u words=%zu unequal=%zu max_abs_fs=%.9g\n",scenes,changed,controls,words,different,maxdiff);check(changed==60&&controls==60);}
