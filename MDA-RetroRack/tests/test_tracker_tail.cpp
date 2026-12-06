#include "../src/RackTrackerDSP.hpp"
#include <array>
#include <vector>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
using T=rack_tracker_dsp::Tracker;
using PCM=std::vector<float>;
static void check(bool b){if(!b)std::abort();}
template<class D> static PCM render(float rate,int n,int pos,float level){D d(rate);d.setParameter(0,1.f);d.setParameter(7,.5f);constexpr int N=4096;PCM l(N),r(N),a(N),b(N);l[pos]=level;l[pos+1]=-d.fo*level;for(int at=0;at<N;at+=n){const float* in[]{l.data()+at,r.data()+at};float* out[]{a.data()+at,b.data()+at};d.processReplacing(in,out,std::min(n,N-at));}check(std::all_of(b.begin(),b.end(),[](float v){return std::isfinite(v);}));return b;}
int main(){unsigned fail=0,cases=0;double worst=0;for(float rate:{44100.f,48000.f,88200.f,96000.f})for(int n:{2,64,128,512})for(float level:{.25f,.5f}){auto a=render<batch6_dsp::Tracker>(rate,4096,n-2,level),b=render<T>(rate,n,n-2,level);double e=0,tail=0,actual=0;for(int i=n;i<4096;++i){e=std::max(e,std::abs(double(a[i])-b[i]));tail+=double(a[i])*a[i];actual+=double(b[i])*b[i];}check(tail>1.e-10);worst=std::max(worst,e);++cases;fail+=e!=0;printf("%.0f block=%d level=%g error=%.9g tail_ratio=%.9g\n",rate,n,level,e,actual/tail);}printf("TRACKER cases=%u fail=%u maxdiff=%.9g\n",cases,fail,worst);return fail?1:0;}
