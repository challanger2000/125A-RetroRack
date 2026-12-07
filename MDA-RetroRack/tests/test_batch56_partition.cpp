#include "../src/RackTrackerDSP.hpp"
#include "../src/RackVocoderDSP.hpp"
#include "../src/RackMultiBandDSP.hpp"
#include "../src/RackAmbienceDSP.hpp"
#include "../src/RackRePsychoDSP.hpp"
#include "../src/RackDetuneCheckedDSP.hpp"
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
static auto history(const rack_multiband_dsp::MultiBand& d){return std::vector<float>{d.gain1,d.gain2,d.gain3,d.fb1,d.fb2,d.fb3};}
static auto history(const rack_ambience_dsp::Ambience& d){std::vector<float> h{d.fil,float(d.pos),float(d.rdy),float(d.den)};for(const float* p:{d.buf1,d.buf2,d.buf3,d.buf4})h.insert(h.end(),p,p+1024);return h;}
static auto history(const rack_repsycho_dsp::RePsycho& d){std::vector<float> h{d.gai,d.buf,d.buf2,d.previousLeft,d.previousRight,float(d.tim)};h.insert(h.end(),d.buffer,d.buffer+22050);h.insert(h.end(),d.buffer2,d.buffer2+22050);return h;}
static auto history(const rack_detune_checked_dsp::Detune& d){std::vector<float> h{d.pos1,d.pos2,float(d.pos0),float(d.buflen)};h.insert(h.end(),d.buf,d.buf+4096);h.insert(h.end(),d.win,d.win+4096);return h;}
static auto history(const rack_tracker_dsp::Tracker& d){return std::vector<float>{d.phi,d.dphi,d.buf1,d.buf2,d.dn,d.bold,d.env,d.saw,d.dsaw,d.res1,d.res2,d.buf3,d.buf4,float(d.num),float(d.sig)};}
static auto history(const rack_vocoder_dsp::Vocoder& d){std::vector<float> h{d.kout,float(d.kval),float(d.nbnd)};for(const auto& band:d.f)for(float x:band)h.push_back(x);return h;}
template<class D>Result render(float sr,int count,int scene,const PCM& input,int partition,bool inplace){auto ptr=std::make_unique<D>(sr);D& d=*ptr;PCM out=input;constexpr int ev[]={0,257,1025,2049,4097,frames};for(int e=0;e<5;++e){if(scene)for(int p=0;p<count;++p){float v=0;switch(scene){case 1:v=0;break;case 2:v=1;break;case 3:v=p%2?0.f:1.f;break;case 4:v=p%2?1.f:0.f;break;case 5:v=.5f;break;case 6:v=float((p*3+e*7)%11)*.1f;break;case 7:v=float((p*7+e*3)%11)*.1f;break;case 8:v=float((p*5+e*2)%11)*.1f;break;}d.setParameter(p,v);}for(int i=ev[e];i<ev[e+1];i+=partition){int n=std::min(partition,ev[e+1]-i);const float* a[]={ (inplace?out[0]:input[0]).data()+i,(inplace?out[1]:input[1]).data()+i};float* b[]={out[0].data()+i,out[1].data()+i};d.processReplacing(a,b,n);}}if constexpr(requires{d.finite();})check(d.finite());auto h=history(d);for(float x:h)check(std::isfinite(x));for(const auto& c:out)for(float x:c)check(std::isfinite(x));return {out,h};}
template<class D>unsigned test(const char* name,int params,bool tiny){unsigned cases=0,exact=0;double worst=0;for(float sr:{44100.f,48000.f,88200.f,96000.f})for(int scene=0;scene<9;++scene)for(int sig=0;sig<10;++sig){auto input=signal(sig);auto ref=render<D>(sr,params,scene,input,1,false);for(int block:{1,31,127,512,8192}){auto test=render<D>(sr,params,scene,input,block,false);auto ip=render<D>(sr,params,scene,input,block,true);check(ip.audio==test.audio&&ip.history==test.history);bool eq=test.audio==ref.audio&&test.history==ref.history;exact+=eq;double error=0;for(int ch=0;ch<2;++ch)for(int i=0;i<frames;++i)error=std::max(error,std::abs(double(test.audio[ch][i])-ref.audio[ch][i]));worst=std::max(worst,error);if(!eq){bool ok=tiny&&error<=1.e-8;for(size_t i=0;i<test.history.size();++i)ok&=std::abs(double(test.history[i])-ref.history[i])<=1.e-8;if(!ok){std::fprintf(stderr,"Mismatch %s %.0f scene=%d sig=%d block=%d error=%.9g\n",name,sr,scene,sig,block,error);std::abort();}}++cases;}}std::printf("%s: %u partition and in-place comparisons, exact=%u max PCM error=%.9g\n",name,cases,exact,worst);return cases;}
// The inherited versions are intentional negative controls, not fidelity targets.
// A positive current partition comparison must pass before these are used.
template<class D>PCM historical(float sr,const PCM& input,int partition){D d(sr);PCM out{std::vector<float>(input[0].size()),std::vector<float>(input[0].size())};for(int i=0;i<int(input[0].size());i+=partition){const float* a[]{input[0].data()+i,input[1].data()+i};float* b[]{out[0].data()+i,out[1].data()+i};d.processReplacing(a,b,std::min(partition,int(input[0].size())-i));}return out;}
int main(){unsigned n=0;n+=test<rack_multiband_dsp::MultiBand>("MultiBand",13,false);n+=test<rack_ambience_dsp::Ambience>("Ambience",4,false);n+=test<rack_repsycho_dsp::RePsycho>("RePsycho",7,false);n+=test<rack_detune_checked_dsp::Detune>("Detune",4,false);n+=test<rack_tracker_dsp::Tracker>("Tracker",8,false);n+=test<rack_vocoder_dsp::Vocoder>("Vocoder",8,false);
unsigned ambience=0,vocoder=0;for(float sr:{44100.f,48000.f,88200.f,96000.f}){auto a=signal(5);ambience+=historical<batch5_dsp::Ambience>(sr,a,1)!=historical<batch5_dsp::Ambience>(sr,a,8192);auto b=signal(0);for(int i=0;i<frames;++i){if(i<4096)b[1][i]=0;else b[0][i]=0;}vocoder+=historical<batch6_dsp::Vocoder>(sr,b,1)!=historical<batch6_dsp::Vocoder>(sr,b,8192);}check(ambience==4&&vocoder==4);std::printf("TOTAL %u; historical Ambience %u/4, Vocoder %u/4\n",n,ambience,vocoder);}
