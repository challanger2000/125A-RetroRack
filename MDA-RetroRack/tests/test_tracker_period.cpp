#include "../src/RackTrackerDSP.hpp"
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>
using T=rack_tracker_dsp::Tracker;
static void check(bool b){if(!b)std::abort();}
static bool finite(const T& d){for(float v:{d.phi,d.dphi,d.buf1,d.buf2,d.dn,d.bold,d.env,d.saw,d.dsaw,d.res1,d.res2,d.buf3,d.buf4})if(!std::isfinite(v))return false;return true;}
using PCM=std::array<std::vector<float>,2>;
struct Result{PCM audio;std::array<float,15> history;};
static void params(T& d,int mode,float speed,float shift,float threshold){d.setParameter(0,(mode+.1f)/4.9f);d.setParameter(3,speed);d.setParameter(4,shift);d.setParameter(6,threshold);}
static Result render(T d,const PCM& input,int block){PCM out{std::vector<float>(input[0].size()),std::vector<float>(input[0].size())};for(int i=0;i<int(input[0].size());i+=block){const float* in[]{input[0].data()+i,input[1].data()+i};float* p[]{out[0].data()+i,out[1].data()+i};d.processReplacing(in,p,std::min(block,int(input[0].size())-i));check(finite(d));}for(auto& channel:out)for(float x:channel)check(std::isfinite(x));return {std::move(out),{d.phi,d.dphi,d.buf1,d.buf2,d.dn,d.bold,d.env,d.saw,d.dsaw,d.res1,d.res2,d.buf3,d.buf4,float(d.num),float(d.sig)}};}
int main(){unsigned cases=0,controls=0,ordinary=0;for(float sr:{44100.f,48000.f,88200.f,96000.f})for(int mode=0;mode<5;++mode)for(float speed:{0.f,.5f,1.f})for(float shift:{0.f,.5f,1.f})for(int onset:{0,1})for(float factor:{1.01f,2.f}){T d(sr);params(d,mode,speed,shift,0.f);const float initial=d.dphi,initialSaw=d.dsaw,initialR1=d.res1,initialR2=d.res2;float a[2]{},b[2]{},x[2]{},y[2]{};a[onset]=factor*d.thr/d.fi;const float* in[]{a,b};float* out[]{x,y};d.processReplacing(in,out,onset+1);check(finite(d));check(d.dphi==initial&&d.dsaw==initialSaw&&d.res1==initialR1&&d.res2==initialR2&&d.dn==1.f&&d.num==1&&d.sig==1);float phase=0;for(int i=0;i<=onset;++i)phase=float(std::fmod(phase+initial,6.2831853f));check(d.phi==phase);for(int i=0;i<=onset;++i){check(std::isfinite(y[i]));check(x[i]==a[i]);}
constexpr int frames=8192;PCM input{std::vector<float>(frames),std::vector<float>(frames)};input[0][onset]=a[onset];for(int i=256;i<frames;++i){input[0][i]=.75f*std::sin(float(i-256)*6.2831853f*220.f/sr);input[1][i]=.15f*std::cos(float(i)*.07f);}T start(sr);params(start,mode,speed,shift,0.f);const auto ref=render(start,input,1);if(speed>0.f)check(ref.history[1]!=initial);for(int block:{31,128,512,8192}){const auto v=render(start,input,block);check(v.audio==ref.audio&&v.history==ref.history);++cases;}}
// A positive, nonzero measured interval must preserve the original estimate.
// First detector crossing after 2 or more silent samples is finite in the prior law.
for(float sr:{44100.f,48000.f,88200.f,96000.f})for(int mode=0;mode<5;++mode)for(int onset:{2,16,128})for(float speed:{0.f,.5f,1.f}){T d(sr);params(d,mode,speed,.5f,0.f);PCM input{std::vector<float>(onset+1),std::vector<float>(onset+1)};input[0][onset]=1.01f*d.thr/d.fi;const float initial=d.dphi;auto v=render(d,input,onset+1);float expected=initial+d.ddphi*(d.trans*6.2831853f/float(onset-1)-initial);check(v.history[1]==expected&&v.history[4]==1.f);++controls;}
// Uninterrupted inherited reference: compare complete PCM for ordinary valid crossings.
for(float sr:{44100.f,48000.f,88200.f,96000.f})for(int mode=0;mode<5;++mode)for(float shift:{0.f,.5f,1.f})for(float speed:{0.f,.5f,1.f}){constexpr int n=8192;PCM input{std::vector<float>(n),std::vector<float>(n)},old{std::vector<float>(n),std::vector<float>(n)};for(int i=128;i<n;++i){input[0][i]=.75f*std::sin(float(i-128)*6.2831853f*220.f/sr);input[1][i]=.15f*std::cos(float(i)*.07f);}T d(sr);params(d,mode,speed,shift,.25f);auto now=render(d,input,n);batch6_dsp::Tracker base(sr);base.setParameter(0,(mode+.1f)/4.9f);base.setParameter(3,speed);base.setParameter(4,shift);base.setParameter(6,.25f);const float* a[]{input[0].data(),input[1].data()};float* b[]{old[0].data(),old[1].data()};base.processReplacing(a,b,n);check(now.audio==old);++ordinary;}
std::printf("TRACKER: %u exact partition comparisons; %u positive-period controls; %u exact ordinary PCM controls\n",cases,controls,ordinary);}
