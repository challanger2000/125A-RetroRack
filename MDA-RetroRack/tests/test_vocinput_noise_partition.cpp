#include "../src/RackVocInputDSP.hpp"
#include <array>
#include <vector>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
using T=rack_vocinput_dsp::VocInput;
using PCM=std::array<std::vector<float>,2>;
constexpr int frames=8192;
static void check(bool b){if(!b)std::abort();}
// Restore only the old callback-end high-envelope cleanup, not its unrelated
// historical tracking and low-envelope faults.
struct OldCleanup:T{using T::T;void processReplacing(const float* const* a,float* const* b,int n){T::processReplacing(a,b,n);if(std::abs(henv)<=1.e-10)henv=0;}};
struct Result{PCM audio;std::array<float,9> state;uint32_t rng;};
static PCM signal(int kind){PCM a{std::vector<float>(frames),std::vector<float>(frames)};for(int i=0;i<frames;++i){const float x=.5f*std::sin(float(i)*.071f);switch(kind){case 0:a[0][i]=0;break;case 1:a[0][i]=1.e-12f;break;case 2:a[0][i]=-1.e-12f;break;case 3:a[0][i]=x*1.e-11f;break;case 4:a[0][i]=x;break;case 5:a[0][i]=i<4096?1.e-12f:x;break;}a[1][i]=.15f*std::cos(float(i)*.037f);}return a;}
template<class D>static Result render(float sr,float mode,float noise,float vuv,const PCM& in,int block,bool inplace=false){D d(sr);d.setParameter(1,.5f);d.setParameter(0,mode);d.setParameter(2,noise);d.setParameter(3,vuv);PCM out=in;for(int i=0;i<frames;i+=block){const float* a[]{(inplace?out[0]:in[0]).data()+i,(inplace?out[1]:in[1]).data()+i};float* b[]{out[0].data()+i,out[1].data()+i};d.processReplacing(a,b,std::min(block,frames-i));}Result r{std::move(out),{d.pstep,d.sawbuf,d.lenv,d.henv,d.lbuf0,d.lbuf1,d.lbuf2,d.lbuf3,d.minp},d.randomState};for(float x:r.state)check(std::isfinite(x));for(const auto& c:r.audio)for(float x:c)check(std::isfinite(x));check(r.audio[0]==in[0]);return r;}
// Independent fixed-pitch detector and RNG recurrence; no callback cleanup.
static PCM fixedOracle(float sr,float noise,float vuv,const PCM& in){T constants(sr);constants.setParameter(1,.5f);constants.setParameter(0,0);constants.setParameter(2,noise);constants.setParameter(3,vuv);const float lf=constants.lfreq,et=lf*.1f,v=constants.vuv,ds=constants.pstep,n=constants.noise;float l0=0,l1=0,le=0,he=0,s=0;uint32_t rng=1;PCM out=in;for(int i=0;i<frames;++i){const float a=in[0][i];l0-=lf*(l1+a);l1-=lf*(l1-l0);le-=et*(le-std::abs(l0));he-=et*(he-std::abs((a+.03f)*v));rng=rng*214013u+2531011u;float b=.00001f*float(int((rng>>16)&32767u)-16384);if(le>he)b*=s*n;b+=s;s+=ds;if(s>.5f)s-=1.f;out[1][i]=b;}return out;}
int main(){unsigned cases=0,neg=0,controls=0,oracle=0;double worst=0;for(float sr:{44100.f,48000.f,88200.f,96000.f})for(float mode:{0.f,.5f,1.f})for(float noise:{0.f,.2f,1.f})for(float vuv:{0.f,1.e-5f,3.e-5f,.1f,.5f})for(int kind=0;kind<6;++kind){const auto in=signal(kind);const auto ref=render<T>(sr,mode,noise,vuv,in,frames);const auto continuous=render<OldCleanup>(sr,mode,noise,vuv,in,frames);check(ref.audio==continuous.audio);if(mode==0){check(fixedOracle(sr,noise,vuv,in)==ref.audio);++oracle;}for(int block:{1,31,127,512,8192}){const auto a=render<T>(sr,mode,noise,vuv,in,block);const auto ip=render<T>(sr,mode,noise,vuv,in,block,true);check(a.audio==ref.audio&&a.state==ref.state&&a.rng==ref.rng);check(ip.audio==a.audio&&ip.state==a.state&&ip.rng==a.rng);const auto old=render<OldCleanup>(sr,mode,noise,vuv,in,block);if(old.audio!=ref.audio){++neg;for(int i=0;i<frames;++i)worst=std::max(worst,std::abs(double(old.audio[1][i])-ref.audio[1][i]));}if(vuv>=.1f&&kind==4){check(old.audio==ref.audio);++controls;}++cases;}}check(neg>0&&worst>.1);std::printf("VOCINPUT: %u exact partition and in-place comparisons; %u historical negatives; %u ordinary controls; %u independent fixed-pitch references; max old PCM error %.9g FS\n",cases,neg,controls,oracle,worst);}
