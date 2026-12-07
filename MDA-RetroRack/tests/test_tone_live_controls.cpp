#include "../research/portable-pilot/TestToneDSP.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <vector>
using T=tone_dsp::TestTone;
using PCM=std::array<std::vector<float>,2>;
struct Event {int at, param; float value;};
static void check(bool b){if(!b)std::abort();}
static float modeValue(int m){return (m+.25f)/8.9f;}
static void init(T& d,int m){const std::array<float,8> p{modeValue(m),.4f,.5f,.2f,.8f,0.f,.5f,1.f};for(int k=0;k<8;++k)d.setParameter(k,p[k]);}
static PCM signal(int n){PCM p{std::vector<float>(n),std::vector<float>(n)};for(int i=0;i<n;++i){p[0][i]=float(i%127-63)/512.f;p[1][i]=float(i%89-44)/256.f;}return p;}
struct Result {PCM pcm; std::array<float,13> state; std::array<unsigned,5> counters;};
static Result render(float sr,int mode,const PCM& in,const std::vector<Event>& events,int block,bool inplace){T d(sr);init(d,mode);PCM out=in;int pos=0;size_t e=0;while(pos<int(in[0].size())){while(e<events.size()&&events[e].at==pos){d.setParameter(events[e].param,events[e].value);++e;}const int end=e<events.size()?events[e].at:int(in[0].size());const int n=std::min(block,end-pos);check(n>0);const float* a[]{(inplace?out[0]:in[0]).data()+pos,(inplace?out[1]:in[1]).data()+pos};float* b[]{out[0].data()+pos,out[1].data()+pos};d.processReplacing(a,b,n);pos+=n;}for(const auto& ch:out)for(float x:ch)check(std::isfinite(x));return {std::move(out),{d.phi,d.dphi,d.sw,d.swx,d.left,d.right,d.thru,d.zz0,d.zz1,d.zz2,d.zz3,d.zz4,d.zz5},{unsigned(d.mode),unsigned(d.swt),unsigned(d.sweepLength),unsigned(d.sweepRemaining),d.randomState}};}
static void same(const Result& a,const Result& b){check(a.pcm==b.pcm&&a.state==b.state&&a.counters==b.counters);}
// Sweep setters intentionally restart the original two-second pause. Verify
// exact dry contribution, new endpoints and duration independently of the
// partition test. No assumption that original sweeps continue during edits.
static void restartOracle(const Result& r,const PCM& in,int at,int pause,int n,float sr,int mode,int param=0,float value=0.f){
    const float volume=param==1?value:.4f, channel=param==2?value:.5f;
    const float start=param==3?value:.2f, end=param==4?value:.8f;
    const float duration=param==5?value:0.f, through=param==6?value:.5f;
    const float calibration=param==7?value:1.f;
    const float thru=float(pow(10.f,.05f*int(40.f*through)-2.f));
    const float level=float(pow(10.f,.05f*int(60.f*volume)-3.f))*float(pow(10.f,.05f*(calibration==.9f?-.02000001f:0.f)));
    const float gainL=channel>.6f?0.f:level,gainR=channel<.3f?0.f:level;
    constexpr float tau=6.2831853f,eps=std::numeric_limits<float>::epsilon();
    float a=mode==8?200.f*std::floor(100.f*start):13.f+std::floor(30.f*start);
    float b=mode==8?200.f*std::floor(100.f*end):13.f+std::floor(30.f*end);
    if(a>b)std::swap(a,b);
    if(mode==7)b+=1.f;
    if(mode==8){a=tau*a/sr;b=tau*b/sr;}
    const int len=int((1.f+.5f*int(62.f*duration))*sr),active=n-at-pause;
    check(active>0&&active<len);
    const float finalFreq=float(double(a)+(double(b)-a)/len*active);
    check(r.state[2]==finalFreq&&r.state[3]==b&&r.counters[2]==unsigned(len)&&r.counters[3]==unsigned(len-active));
    check(std::abs(r.state[4]-gainL)<=8*eps*level&&std::abs(r.state[5]-gainR)<=8*eps*level&&r.state[6]==thru);
    for(int i=at;i<at+pause;++i)check(r.pcm[0][i]==thru*in[0][i]&&r.pcm[1][i]==thru*in[1][i]);
    // The restart's first generated sample has phase zero. The following
    // analytical recurrence uses a conservative accumulated rounding bound;
    // partition/in-place comparisons below remain exact, not tolerance-based.
    float phase=0;bool engaged=false;
    for(int i=at+pause;i<n;++i){
        const float expected=float(std::sin(phase));
        const float dryL=thru*in[0][i],dryR=thru*in[1][i];
        const float bound=8*eps*(i-(at+pause)+1)*tau;
        check(std::abs(r.pcm[0][i]-(dryL+gainL*expected))<=bound*gainL);
        check(std::abs(r.pcm[1][i]-(dryR+gainR*expected))<=bound*gainR);
        engaged|=r.pcm[0][i]!=dryL||r.pcm[1][i]!=dryR;
        const int index=i-(at+pause)+1;
        const float f=float(double(a)+(double(b)-a)/len*index);
        const float inc=mode==8?f:(tau/sr)*float(std::pow(10.f,.1f*(mode==7?float(int(f)):f)));
        phase=std::fmod(phase+inc,tau);
    }
    check(engaged&&std::abs(std::remainder(r.state[0]-phase,tau))<=8*eps*active*tau);
}
int main(){unsigned pairs=0,edits=0,comp=0;unsigned long long compared=0;for(float sr:{44100.f,48000.f,88200.f,96000.f}){const int pause=2*int(sr);for(int from=0;from<9;++from)for(int to=0;to<9;++to){const int at=from>=6?pause+257:2049,n=at+(to>=6?pause+1025:4097);auto in=signal(n);std::vector<Event> ev{{at,0,modeValue(to)}};auto ref=render(sr,from,in,ev,1,false);check(ref.counters[0]==unsigned(to));if(to>=6){restartOracle(ref,in,at,pause,n,sr,to);}for(int block:{31,512,8192}){auto got=render(sr,from,in,ev,block,false);same(got,ref);same(render(sr,from,in,ev,block,true),got);++comp;compared+=n;}++pairs;}
for(int mode=6;mode<=8;++mode)for(int param=1;param<8;++param){const int at=pause+257,n=at+pause+1025;const float value=param==1?.7f:param==2?.9f:param==3?.6f:param==4?.1f:param==5?.5f:param==6?.75f:.9f;auto in=signal(n);std::vector<Event> ev{{at,param,value}};auto ref=render(sr,mode,in,ev,1,false);restartOracle(ref,in,at,pause,n,sr,mode,param,value);for(int block:{31,512,8192}){auto got=render(sr,mode,in,ev,block,false);same(got,ref);same(render(sr,mode,in,ev,block,true),got);++comp;compared+=n;}++edits;}}
std::printf("TestTone live controls: %u mode transitions, %u active-sweep edits, %u exact partition and in-place comparisons, %llu stereo frames per comparison set\n",pairs,edits,comp,compared);}
