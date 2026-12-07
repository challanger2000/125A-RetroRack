#include "../src/RackDelayDSP.hpp"
#include "../src/RackDubDelayDSP.hpp"
#include "../src/RackThruZeroDSP.hpp"
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <memory>
using PCM=std::array<std::vector<float>,2>;
constexpr int frames=8192;
static void check(bool b){if(!b)std::abort();}
static PCM signal(int kind){PCM a{std::vector<float>(frames),std::vector<float>(frames)};uint32_t rng=0x9e3779b9;auto rnd=[&](){rng=1664525u*rng+1013904223u;return float(rng>>8)*(2.f/16777216.f)-1.f;};
 for(int i=0;i<frames;++i){float x=.7f*std::sin(float(i)*.071f),y=.3f*std::cos(float(i)*.137f);switch(kind){case 0:break;case 1:y=-x;break;case 2:y=0;break;case 3:x=0;break;case 4:x=rnd();y=rnd();break;case 5:x=i%1024<32?1.f:0.f;y=i%2048<32?-.5f:0.f;break;case 6:x*=4;y*=-3;break;case 7:x*=1e-11f;y*=1e-11f;break;case 8:if(i<4096){x*=1e-11f;y*=1e-11f;}break;case 9:if(i<4096){x*=200;y*=200;}break;}a[0][i]=x;a[1][i]=y;}return a;}
struct Result{PCM audio;std::vector<float> history;};
static auto history(const rack_delay_dsp::Delay& d){std::vector<float> h{d.fil0,float(d.ipos)};h.insert(h.end(),d.buffer,d.buffer+32768);return h;}
static auto history(const rack_dub_delay_dsp::DubDelay& d){std::vector<float> h{d.fil0,d.env,d.phi,d.dlbuf,d.targetDelay,d.delayStep,float(d.controlRemaining),float(d.ipos)};h.insert(h.end(),d.buffer,d.buffer+323768);return h;}
static auto history(const batch4_dsp::ThruZero& d){std::vector<float> h{d.phi,d.fb1,d.fb2,d.deps,float(d.bufpos)};h.insert(h.end(),d.buffer,d.buffer+2048);h.insert(h.end(),d.buffer2,d.buffer2+2048);return h;}
template<class D>Result render(float sr,int count,int scene,const PCM& input,int partition,bool inplace){auto ptr=std::make_unique<D>(sr);D& d=*ptr;PCM out=input;constexpr int ev[]={0,257,1025,2049,4097,frames};for(int e=0;e<5;++e){if(scene)for(int p=0;p<count;++p){float v=0;switch(scene){case 1:v=0;break;case 2:v=1;break;case 3:v=p%2?0.f:1.f;break;case 4:v=p%2?1.f:0.f;break;case 5:v=.5f;break;case 6:v=float((p*3+e*7)%11)*.1f;break;case 7:v=float((p*7+e*3)%11)*.1f;break;case 8:v=float((p*5+e*2)%11)*.1f;break;}d.setParameter(p,v);}for(int i=ev[e];i<ev[e+1];i+=partition){int n=std::min(partition,ev[e+1]-i);const float* a[]={ (inplace?out[0]:input[0]).data()+i,(inplace?out[1]:input[1]).data()+i};float* b[]={out[0].data()+i,out[1].data()+i};d.processReplacing(a,b,n);}}if constexpr(requires{d.finite();})check(d.finite());auto h=history(d);for(float x:h)check(std::isfinite(x));for(const auto& c:out)for(float x:c)check(std::isfinite(x));return {out,h};}
template<class D>unsigned test(const char* name,int params,bool tiny){unsigned cases=0,exact=0;double worst=0;for(float sr:{44100.f,48000.f,88200.f,96000.f})for(int scene=0;scene<9;++scene)for(int sig=0;sig<10;++sig){auto input=signal(sig);auto ref=render<D>(sr,params,scene,input,1,false);for(int block:{1,31,127,512,8192}){auto test=render<D>(sr,params,scene,input,block,false);auto ip=render<D>(sr,params,scene,input,block,true);check(ip.audio==test.audio&&ip.history==test.history);bool eq=test.audio==ref.audio&&test.history==ref.history;exact+=eq;double error=0;for(int ch=0;ch<2;++ch)for(int i=0;i<frames;++i)error=std::max(error,std::abs(double(test.audio[ch][i])-ref.audio[ch][i]));worst=std::max(worst,error);if(!eq){bool ok=tiny&&error<=1.e-8;for(size_t i=0;i<test.history.size();++i)ok&=std::abs(double(test.history[i])-ref.history[i])<=1.e-8;if(!ok){std::fprintf(stderr,"Mismatch %s %.0f scene=%d sig=%d block=%d error=%.9g\n",name,sr,scene,sig,block,error);std::abort();}}++cases;}}std::printf("%s: %u partition and in-place comparisons, exact=%u max PCM error=%.9g\n",name,cases,exact,worst);return cases;}
int main(){unsigned n=0;n+=test<rack_delay_dsp::Delay>("Delay",6,true);n+=test<rack_dub_delay_dsp::DubDelay>("DubDelay",7,false);n+=test<rack_thruzero_dsp::ThruZero>("ThruZero",5,false);unsigned neg=0;for(float rate:{44100.f,48000.f,88200.f,96000.f})for(int s=0;s<9;++s){auto input=signal(3);auto a=render<batch4_dsp::ThruZero>(rate,5,s,input,1,false),b=render<batch4_dsp::ThruZero>(rate,5,s,input,512,false);neg+=(a.audio!=b.audio||a.history!=b.history);}check(neg>0);std::printf("TOTAL %u; historical ThruZero negative %u/36\n",n,neg);}
