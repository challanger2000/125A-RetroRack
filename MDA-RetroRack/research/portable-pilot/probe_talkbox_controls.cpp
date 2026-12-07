#include "../../src/RackCheckedBuffers.hpp"
#include <array>
#include <vector>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <bit>
using PCM=std::array<std::vector<float>,2>;
struct Event {int at,k;float v;};
constexpr int frames=16384;
static void check(bool b,const char* why){if(!b){std::fprintf(stderr,"TalkBox: %s\n",why);std::abort();}}
static PCM signal(float sr,int scene,int swap){PCM x{std::vector<float>(frames),std::vector<float>(frames)};for(int i=0;i<frames;++i){double t=double(i)/sr;float voice=float((.15*std::sin(6.283185307179586*197*t)+.07*std::cos(6.283185307179586*731*t))*(.5+.5*std::sin(6.283185307179586*8*t)));float carrier=float(.2*(2*std::fmod(t*113,1.)-1));if(scene==1&&i>frames/3)carrier=0;if(scene==2&&i>frames/3)voice=0;if(scene==3){voice*=.001f;carrier*=.001f;}x[swap][i]=voice;x[1-swap][i]=carrier;}return x;}
template<class D> static PCM render(float sr,const PCM& in,const std::vector<Event>& ev,int block,bool inplace){D d(sr);PCM out= inplace?in:PCM{std::vector<float>(frames,std::numeric_limits<float>::quiet_NaN()),std::vector<float>(frames,std::numeric_limits<float>::quiet_NaN())};int at=0;size_t e=0;while(at<frames){while(e<ev.size()&&ev[e].at==at){d.setParameter(ev[e].k,ev[e].v);++e;}int n=std::min(block,(e<ev.size()?ev[e].at:frames)-at);check(n>0,"event partition");const float* a[]{(inplace?out[0]:in[0]).data()+at,(inplace?out[1]:in[1]).data()+at};float* b[]{out[0].data()+at,out[1].data()+at};d.processReplacing(a,b,n);if constexpr(requires{d.finite();})check(d.finite(),"adapter state");at+=n;}for(int i=0;i<frames;++i)check(std::isfinite(out[0][i])&&out[0][i]==out[1][i],"complete finite mono output");return out;}
int main(){using A=rack_checked_buffer_dsp::TalkBox;using B=batch8_dsp::TalkBox;unsigned scenes=0,comparisons=0,exact=0,wetEngaged=0,dryChecks=0;double worst=0,peakWet=0;for(float sr:{44100.f,48000.f,88200.f,96000.f})for(int swap=0;swap<2;++swap)for(float quality:{0.f,.33f,.66f,1.f})for(int scene=0;scene<4;++scene){auto in=signal(sr,scene,swap);std::vector<Event> ev{{0,0,.8f},{0,1,.3f},{0,2,float(swap)},{0,3,quality},{8193,3,1.f-quality},{12289,2,float(1-swap)}};auto base=render<A>(sr,in,ev,1,false);for(int block:{1,31,512,8192}){auto out=render<A>(sr,in,ev,block,false);auto ref=render<B>(sr,in,ev,block,false);check(out==ref,"same partition inherited reference");check(render<A>(sr,in,ev,block,true)==out,"in-place equality");exact+=out==base;for(int i=0;i<frames;++i){double err=std::abs(double(out[0][i])-base[0][i]);worst=std::max(worst,err);check(err<=1.e-8,"partition error > 1e-8 FS");}++comparisons;}
    std::vector<Event> wet{{0,0,1},{0,1,0},{0,2,float(swap)},{0,3,quality}};auto w=render<A>(sr,in,wet,127,false);bool engaged=false;for(float v:w[0]){peakWet=std::max(peakWet,std::abs(double(v)));engaged|=v!=0;}wetEngaged+=engaged;if(scene==0)check(engaged,"normal carrier wet engagement");
    std::vector<Event> dry{{0,0,0},{0,1,.5f},{0,2,float(swap)},{0,3,quality}};auto d=render<A>(sr,in,dry,512,false);for(int i=0;i<frames;++i)check(d[0][i]==.5f*in[swap][i],"independent dry gain and carrier swap");++dryChecks;++scenes;
}std::printf("TalkBox: %u scenes; %u exact inherited and in-place comparisons; %u exact scalar partitions; max partition error %.9g FS; %u independent dry; %u wet-engaged; max wet peak %.9g FS\n",scenes,comparisons,exact,worst,dryChecks,wetEngaged,peakWet);}
