#include "../research/portable-pilot/RackDitherDSP.hpp"
#include "../research/portable-pilot/Batch7DSP.hpp"
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <vector>
using PCM=std::array<std::vector<float>,2>;
using D=rack_dither_dsp::Dither;
using S=batch7_dsp::Shepard;
static void check(bool b,const char* why){if(!b){std::fprintf(stderr,"Dither/Shepard: %s\n",why);std::abort();}}
static PCM signal(int n,int kind){PCM a{std::vector<float>(n),std::vector<float>(n)};for(int i=0;i<n;++i){float l=float(i%127-63)/128.f,r=float(i%89-44)/128.f;switch(kind){case 1:l=r=0;break;case 2:r=-l;break;case 3:l*=1.e-7f;r*=1.e-7f;break;}a[0][i]=l;a[1][i]=r;}return a;}
struct Event{int frame,index;float value;};
// Original signed truncation, per-instance MSVC-compatible random sequence,
// and two-tap error feedback, expressed as an independent scalar channel model.
struct DitherReference {
    std::array<float,5> p{.5f,.88f,.5f,.5f,0.f};
    std::array<float,2> recent{},older{};
    std::array<int,2> previous{};
    uint32_t rng=1;
    int draw(){rng=uint32_t(uint64_t(rng)*214013+2531011);return int(rng/65536u%32768u);}
    std::array<float,2> next(float l,float r){
        const float w=p[4]>.1f?32.f:std::ldexp(1.f,7+2*int(std::floor(8.9f*p[0])));
        float g=p[4]>.1f?1.f-p[4]:1.f;g*=g;
        const int shape=int(double(p[1])*3.9),mode=int(p[1]*3.9f);
        const float amp=shape==0?0.f:2.f*p[2]/(w*32767.f),feedback=shape==3?.5f:0.f;
        const float offset=(4.f*p[3]-1.5f)/w;
        auto last=previous;
        if(mode==1){last[1]=draw();last[0]=(last[1]%128)*256;}
        previous[0]=draw();previous[1]=(previous[0]%128)*256;
        std::array<float,2> out{},in{l,r};
        for(int ch=0;ch<2;++ch){const float x=g*in[ch]+feedback*(recent[ch]+recent[ch]-older[ch]);
            float biased=x+offset+amp*float(previous[ch]-last[ch]);if(biased<0)biased-=1.f/w;
            const float units=w*biased;check(std::isfinite(units)&&std::abs(units)<2147483648.f,"reference integer range");
            out[ch]=float(std::trunc(units))/w;older[ch]=recent[ch];recent[ch]=x-out[ch];}
        return out;
    }
};
struct DResult{PCM pcm;std::array<float,4> history;std::array<uint32_t,3> rng;};
static DResult dither(float sr,const PCM& input,const std::vector<Event>& ev,int block,bool inplace){D d(sr);PCM out=input;size_t e=0;int pos=0,n=int(input[0].size());while(pos<n){while(e<ev.size()&&ev[e].frame==pos){d.setParameter(ev[e].index,ev[e].value);++e;}int len=std::min(block,(e<ev.size()?ev[e].frame:n)-pos);check(len>0,"dither event");const float* a[]{(inplace?out[0]:input[0]).data()+pos,(inplace?out[1]:input[1]).data()+pos};float* b[]{out[0].data()+pos,out[1].data()+pos};d.processReplacing(a,b,len);pos+=len;}return {out,{d.sh1,d.sh2,d.sh3,d.sh4},{d.randomState,uint32_t(d.rnd1),uint32_t(d.rnd3)}};}
static DResult expected(const PCM& in,const std::vector<Event>& ev){DitherReference d;PCM out=in;size_t e=0;for(int i=0;i<int(in[0].size());++i){while(e<ev.size()&&ev[e].frame==i){d.p[ev[e].index]=ev[e].value;++e;}auto v=d.next(in[0][i],in[1][i]);out[0][i]=v[0];out[1][i]=v[1];}return {out,{d.recent[0],d.older[0],d.recent[1],d.older[1]},{d.rng,uint32_t(d.previous[0]),uint32_t(d.previous[1])}};}
static void equal(const DResult& a,const DResult& b){check(a.pcm==b.pcm&&a.history==b.history&&a.rng==b.rng,"dither reference/state");}
struct SResult{PCM pcm;float pos,rate;};
static SResult shepard(float sr,int mode,float speed,float level,const PCM& in,int block,bool inplace){S d(sr);d.setParameter(0,(mode+.25f)/2.95f);d.setParameter(1,speed);d.setParameter(2,level);PCM out=in;int n=int(in[0].size());for(int i=0;i<n;i+=block){const float* a[]{(inplace?out[0]:in[0]).data()+i,(inplace?out[1]:in[1]).data()+i};float* b[]{out[0].data()+i,out[1].data()+i};d.processReplacing(a,b,std::min(block,n-i));check(std::isfinite(d.pos)&&d.pos>=0&&d.pos<=511&&d.rate>=1&&d.rate<=2,"Shepard bounds");}return {out,d.pos,d.rate};}
static void equal(const SResult& a,const SResult& b){check(a.pcm==b.pcm&&a.pos==b.pos&&a.rate==b.rate,"Shepard partition/state");}
int main(){unsigned dc=0,sc=0,ds=0,ss=0;unsigned long long df=0,sf=0;
    for(float sr:{44100.f,48000.f,88200.f,96000.f})for(int bits=0;bits<9;++bits)for(float mode:{0.f,.35f,.60f,1.f})for(int scene=0;scene<4;++scene){auto in=signal(4096,scene);std::vector<Event> ev{{0,0,(bits+.25f)/8.9f},{0,1,mode},{0,2,scene%2?1.f:0.f},{0,3,scene<2?.375f:.8f},{0,4,0.f},{513,2,.75f},{1025,4,.5f},{2049,4,0.f},{2049,3,0.f},{3073,1,.35f}};auto ref=expected(in,ev);for(int block:{1,31,127,512,8192}){auto a=dither(sr,in,ev,block,false);equal(a,ref);equal(dither(sr,in,ev,block,true),a);++dc;df+=in[0].size();}++ds;}
    for(float sr:{44100.f,48000.f,88200.f,96000.f})for(float speed:{0.f,.5f,1.f})for(float level:{0.f,.5f,1.f})for(int kind=0;kind<3;++kind){auto in=signal(int(sr*2),kind);auto generator=shepard(sr,0,speed,level,in,8192,false);check(generator.pcm[0]==generator.pcm[1],"generator mono");for(int mode=0;mode<3;++mode){auto ref=shepard(sr,mode,speed,level,in,1,false);for(size_t i=0;i<in[0].size();++i){float mono=in[0][i]+in[1][i],x=generator.pcm[0][i];if(mode==1)x*=mono;if(mode==2)x+=.5f*mono;check(std::isfinite(x)&&ref.pcm[0][i]==x&&ref.pcm[1][i]==x,"Shepard independent mode law");}if(speed==.5f){check(ref.rate==1.f,"stationary octave rate");for(size_t i=511;i<generator.pcm[0].size();++i)check(generator.pcm[0][i]==generator.pcm[0][i-511],"stationary table period");}for(int block:{31,512,8192}){auto a=shepard(sr,mode,speed,level,in,block,false);equal(a,ref);equal(shepard(sr,mode,speed,level,in,block,true),a);++sc;sf+=in[0].size();}++ss;}}
    std::printf("Dither: %u scenes, %u exact reference/partition/in-place comparisons, %llu stereo frames per set; Shepard: %u scenes, %u exact partition/in-place comparisons, %llu stereo frames per set\n",ds,dc,df,ss,sc,sf);
}
