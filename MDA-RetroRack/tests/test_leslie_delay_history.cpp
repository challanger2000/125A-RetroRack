#include "../src/RackCheckedBuffers.hpp"
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>
using T=rack_checked_buffer_dsp::Leslie;
using namespace rack_checked_buffer_dsp;
using PCM=std::array<std::vector<float>,2>;
static void check(bool b){if(!b)std::abort();}
static void init(T& d,float speed,float depth){d.setParameter(0,speed);d.setParameter(4,depth);d.setParameter(8,1.f);}
static PCM signal(int n,int kind){PCM a{std::vector<float>(n),std::vector<float>(n)};for(int i=0;i<n;++i){a[0][i]=.3f*std::sin(float(i)*.391f);a[1][i]=kind?-.2f*std::cos(float(i)*.173f):.2f*std::cos(float(i)*.173f);}return a;}
static void event(T& d,int scene,int index){if(scene==3&&index==1){d.setParameter(4,1.f);d.setParameter(0,.66f);}if(scene==3&&index==2){d.setParameter(4,.3f);d.setParameter(0,.33f);}}
struct Result{PCM audio;std::vector<float> state;};
template<class D>static std::vector<float> state(const D& d){std::vector<float> s{d.fbuf1,d.fbuf2,d.hspd,d.lspd,d.hphi,d.lphi,d.chp,d.dchp,d.clp,d.dclp,d.shp,d.dshp,d.slp,d.dslp,float(d.hpos),float(d.rotorRemaining),float(d.rotorInitialized)};if constexpr(requires{d.delayPos;})s.push_back(float(d.delayPos));s.insert(s.end(),d.hbuf,d.hbuf+256);return s;}
static Result render(float sr,float speed,float depth,int scene,const PCM& in,int block,bool inplace){T d(sr);init(d,speed,depth);PCM out=in;int n=int(in[0].size());int ev[]{0,n/3,2*n/3,n};for(int e=0;e<3;++e){event(d,scene,e);for(int i=ev[e];i<ev[e+1];i+=block){const float* a[]{(inplace?out[0]:in[0]).data()+i,(inplace?out[1]:in[1]).data()+i};float* b[]{out[0].data()+i,out[1].data()+i};d.processReplacing(a,b,std::min(block,ev[e+1]-i));check(d.finite());}}return {out,state(d)};}
struct Counts{unsigned long long samples=0,high=0,negative=0,oldDiff=0,valid=0;double worst=0;};
static Result oracle(float sr,float speed,float depth,int scene,const PCM& in,Counts& counts){T d(sr);init(d,speed,depth);const int n=int(in[0].size());PCM out=in;std::vector<float> history;history.reserve(n);std::array<float,256> legacy{};for(int i=0;i<n;++i){if(i==n/3)event(d,scene,1);if(i==2*n/3)event(d,scene,2);float chp=d.chp,clp=d.clp,shp=d.shp,slp=d.slp;if(!d.rotorInitialized){chp=leslieCos(d.hphi);chp*=chp*chp;clp=leslieCos(d.lphi);shp=leslieSin(d.hphi);slp=leslieSin(d.lphi);}const float a=in[0][i]+in[1][i],f1=d.filo*(d.fbuf1-a)+a,f2=d.filo*(d.fbuf2-f1)+f1;const float high=(d.gain-d.hlev*chp)*(a-f2),low=(d.gain-d.llev*clp)*f2;history.push_back(high);const int pos=d.hpos?d.hpos-1:200;legacy[pos]=high;
const float delay=d.hdep*(1.f+chp);const float raw=pos+delay,correct=pos+(delay<0.f?0.f:delay);const int index=int(correct),age=index-pos;const float frac=correct-index;check(age>=0&&age<255);auto read=[&](int a){return a<=i?history[i-a]:0.f;};const float v=read(age);auto stereo=[&](float h){float lo=low,x=lo+h,y=lo+h;h*=d.hwid*shp;lo*=d.lwid*slp;y+=lo-h;x+=h-lo;return std::array<float,2>{x,y};};const auto expected=stereo(high+(v+frac*(read(age+1)-v)));
// Historical physical ring writes only 201 of its 256 cells. Distinguish
// wrap alias and never-written cells from the actual chronological history.
if(raw>=0.f&&raw<457.f){int ix=int(raw),ix2=ix+1;const float oldFrac=raw-ix;if(ix>199){if(ix>200)ix-=201;ix2-=201;}check(ix>=0&&ix<256&&ix2>=0&&ix2<256);const auto old=stereo(high+(legacy[ix]+oldFrac*(legacy[ix2]-legacy[ix])));const bool diff=old!=expected;counts.oldDiff+=diff;counts.worst=std::max({counts.worst,std::abs(double(old[0])-expected[0]),std::abs(double(old[1])-expected[1])});if(delay>=0.f&&correct<=pos+200.f){check(!diff);++counts.valid;}}
counts.high+=correct>pos+200.f;counts.negative+=delay<0.f;++counts.samples;const float* aIn[]{in[0].data()+i,in[1].data()+i};float* aOut[]{out[0].data()+i,out[1].data()+i};d.processReplacing(aIn,aOut,1);check(d.finite());check(out[0][i]==expected[0]&&out[1][i]==expected[1]);}return {out,state(d)};}
int main(){Counts c;unsigned cases=0;for(float sr:{44100.f,48000.f,88200.f,96000.f})for(float speed:{0.f,.33f,.66f})for(float depth:{0.f,.6f,1.f})for(int scene=0;scene<4;++scene){const auto in=signal(int(sr*2),scene%2);const auto ref=oracle(sr,speed,depth,scene,in,c);for(int block:{31,127,512,8192}){const auto a=render(sr,speed,depth,scene,in,block,false),b=render(sr,speed,depth,scene,in,block,true);check(a.audio==ref.audio&&a.state==ref.state&&b.audio==a.audio&&b.state==a.state);++cases;}}check(c.high>0&&c.negative>0&&c.oldDiff>0&&c.worst>.1);T invalid(96000.f);invalid.hdep=10000;float l=.1f,r=.2f,x=0,y=0;const float* in[]{&l,&r};float* out[]{&x,&y};invalid.processReplacing(in,out,1);check(invalid.fault&&!invalid.finite());std::printf("LESLIE: %u exact partition and in-place comparisons; %llu chronological frames; %llu valid-old frames; %llu excessive delay; %llu negative delay; %llu old differing frames; max old PCM error %.9g FS\n",cases,c.samples,c.valid,c.high,c.negative,c.oldDiff,c.worst);}
