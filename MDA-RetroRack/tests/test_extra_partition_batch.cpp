#include "../src/RackDeEssDSP.hpp"
#include "../src/RackRoundPanDSP.hpp"
#include "../src/RackLoudnessDSP.hpp"
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>
using PCM=std::array<std::vector<float>,2>;
constexpr int frames=8192;
static void check(bool b){if(!b)std::abort();}
static PCM signal(int kind){PCM a{std::vector<float>(frames),std::vector<float>(frames)};uint32_t rng=0x9e3779b9;auto rnd=[&](){rng=1664525u*rng+1013904223u;return float(rng>>8)*(2.f/16777216.f)-1.f;};
 for(int i=0;i<frames;++i){float x=.7f*std::sin(float(i)*.071f),y=.3f*std::cos(float(i)*.137f);switch(kind){case 0:break;case 1:y=-x;break;case 2:y=0;break;case 3:x=0;break;case 4:x=rnd();y=rnd();break;case 5:x=i%1024<32?1.f:0.f;y=i%2048<32?-.5f:0.f;break;case 6:x*=4;y*=-3;break;case 7:x*=1e-11f;y*=1e-11f;break;case 8:if(i<4096){x*=1e-11f;y*=1e-11f;}break;case 9:if(i<4096){x*=200;y*=200;}break;}a[0][i]=x;a[1][i]=y;}return a;}
struct Result{PCM audio;std::array<float,4> history;};
static auto history(const rack_deess_dsp::DeEss& d){return std::array<float,4>{d.fbuf1,d.fbuf2,d.env,0};}
static auto history(const extra_dsp::RoundPan& d){return std::array<float,4>{d.phi,d.dphi,0,0};}
static auto history(const extra_dsp::Bandisto& d){return std::array<float,4>{d.fb1,d.fb2,d.fb3,0};}
static auto history(const rack_loudness_dsp::Loudness& d){return std::array<float,4>{d.Z0,d.Z1,d.Z2,d.Z3};}
template<class D>Result render(float sr,int count,int scene,const PCM& input,int partition,bool inplace){D d(sr);PCM out=input;constexpr int ev[]={0,257,1025,2049,4097,frames};for(int e=0;e<5;++e){if(scene)for(int p=0;p<count;++p){float v=0;switch(scene){case 1:v=0;break;case 2:v=1;break;case 3:v=p%2?0.f:1.f;break;case 4:v=p%2?1.f:0.f;break;case 5:v=.5f;break;case 6:v=float((p*3+e*7)%11)*.1f;break;case 7:v=float((p*7+e*3)%11)*.1f;break;case 8:v=float((p*5+e*2)%11)*.1f;break;}d.setParameter(p,v);}for(int i=ev[e];i<ev[e+1];i+=partition){int n=std::min(partition,ev[e+1]-i);const float* a[]={ (inplace?out[0]:input[0]).data()+i,(inplace?out[1]:input[1]).data()+i};float* b[]={out[0].data()+i,out[1].data()+i};d.processReplacing(a,b,n);}}auto h=history(d);for(float x:h)check(std::isfinite(x));for(const auto& c:out)for(float x:c)check(std::isfinite(x));return {out,h};}
template<class D>unsigned test(const char* name,int params){unsigned cases=0;for(float sr:{44100.f,48000.f,88200.f,96000.f})for(int scene=0;scene<9;++scene)for(int sig=0;sig<10;++sig){auto input=signal(sig);auto ref=render<D>(sr,params,scene,input,1,false);for(int block:{1,31,127,512,8192}){auto test=render<D>(sr,params,scene,input,block,false);auto ip=render<D>(sr,params,scene,input,block,true);if(test.audio!=ref.audio||test.history!=ref.history||ip.audio!=test.audio||ip.history!=test.history){std::fprintf(stderr,"Mismatch %s %.0f scene=%d sig=%d block=%d\n",name,sr,scene,sig,block);std::abort();}++cases;}}std::printf("%s: %u exact partition and in-place comparisons\n",name,cases);return cases;}
int main(){unsigned n=0;n+=test<rack_deess_dsp::DeEss>("DeEss",3);n+=test<rack_roundpan_dsp::RoundPan>("RoundPan",2);n+=test<extra_dsp::Bandisto>("Bandisto",10);n+=test<rack_loudness_dsp::Loudness>("Loudness",3);unsigned neg=0;for(float rate:{44100.f,48000.f,88200.f,96000.f})for(int s=0;s<9;++s){auto input=signal(0);auto a=render<extra_dsp::RoundPan>(rate,2,s,input,1,false),b=render<extra_dsp::RoundPan>(rate,2,s,input,512,false);neg+=(a.audio!=b.audio||a.history!=b.history);}check(neg>0);std::printf("TOTAL %u; historical RoundPan negative %u/36\n",n,neg);}
