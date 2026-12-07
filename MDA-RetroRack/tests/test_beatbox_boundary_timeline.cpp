#include "../src/BeatBoxDSP.hpp"
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <vector>
using namespace mda_rack;
using PCM=std::array<std::vector<float>,2>;
static void check(bool b,const char* why){if(!b){std::fprintf(stderr,"BeatBox boundary: %s\n",why);std::abort();}}
struct Event{int frame,index;float value;};
// Zero kit isolates the original trigger audition and stereo through path.
// Independent sample-clock deadlines, with the original resonator recurrence.
static PCM preview(float sr,const PCM& in,const std::vector<Event>& events){
    PCM out=in;float prev=0,f1=0,f2=0,kick=.15f,snare=.70f,mix=1;int endK=0,endS=0;size_t e=0;
    for(int i=0;i<int(in[0].size());++i){
        while(e<events.size()&&events[e].frame==i){const auto v=events[e++];if(v.index==4&&kick!=v.value){kick=v.value;endK=i+int(2*sr);}if(v.index==7&&snare!=v.value){snare=v.value;endS=i+int(2*sr);}if(v.index==11)mix=v.value;}
        const bool k=i<endK,s=i<endS;
        const float freq=float(std::pow(10.,-3.+2.2*(k?double(kick):double(snare))));
        const float c=float(std::cos(3.1415927*freq)),q=float(std::sin(3.1415927*freq));
        const float sum=in[0][i]+in[1][i],high=sum-prev;
        const float mid=high+.3f*sum+f1*c-f2*q;
        f2=.991f*(f1*q+f2*c);f1=.991f*mid;prev=sum;
        if(k||s)out[0][i]=out[1][i]=mid*(k?.03f:.08f);else{out[0][i]=mix*in[0][i];out[1][i]=mix*in[1][i];}
    }return out;
}
static PCM audition(float sr,const PCM& in,const std::vector<Event>& events,int block,bool inplace){
    auto d=std::make_unique<BeatBoxDSP>(sr);const std::array<float,1> z{0};check(d->restoreKit({sr,7,z,z,z,z}),"zero kit");d->setParameter(11,1.f);
    // Match parameter setters before starting; recall clears their preview clocks.
    d->setParameter(4,.15f);d->setParameter(7,.70f);d->finishRecall();
    PCM out=in;int pos=0;size_t e=0;const int n=int(in[0].size());
    while(pos<n){while(e<events.size()&&events[e].frame==pos){d->setParameter(events[e].index,events[e].value);++e;}const int next=e<events.size()?events[e].frame:n;const int len=std::min(block,next-pos);check(len>0,"event partition");const float* a[]{(inplace?out[0]:in[0]).data()+pos,(inplace?out[1]:in[1]).data()+pos};float* b[]{out[0].data()+pos,out[1].data()+pos};d->processReplacing(a,b,len);check(d->finite(),"preview finite");pos+=len;}return out;
}
static void captureCheck(const BeatBoxCapture& c,bool frozen,BeatBoxKit k){
    const std::array<uint32_t,5> meta{std::bit_cast<uint32_t>(k.rate),k.recorded,uint32_t(k.hats.size()),uint32_t(k.kicks.size()),uint32_t(k.snareLeft.size())};
    for(size_t i=0;i<meta.size();++i){uint32_t w=0;check(c.readWord(frozen,i,w)&&w==meta[i],"capture metadata");}
    unsigned ch=0;for(auto a:{k.hats,k.kicks,k.snareLeft,k.snareRight}){for(size_t i=0;i<a.size();++i){uint32_t w=0;check(c.readWord(frozen,BeatBoxCapture::offsets[ch]+i,w)&&w==std::bit_cast<uint32_t>(a[i]),"capture full PCM");}++ch;}
}
static unsigned long long record(float sr,unsigned voice,int block){
    const int limit=voice==2?(sr>49000?119998:59998):(sr>49000?39998:19998),n=limit+263;
    auto d=std::make_unique<BeatBoxDSP>(sr);auto cap=std::make_unique<BeatBoxCapture>();d->attachCapture(*cap);
    auto old=d->kit();std::array<std::vector<float>,4> saved;unsigned ch=0;for(auto a:{old.hats,old.kicks,old.snareLeft,old.snareRight})saved[ch++]={a.begin(),a.end()};old={sr,0,saved[0],saved[1],saved[2],saved[3]};
    check(cap->request()&&cap->service(),"frozen factory");d->setParameter(10,voice==0?.5f:voice==1?.7f:1.f);
    PCM input{std::vector<float>(n),std::vector<float>(n)},out=input;std::vector<float> mono(limit),left(limit),right(limit);
    for(int i=0;i<n;++i){if(i<17){input[0][i]=.001f;input[1][i]=-.001f;}else{const int j=i-17;input[0][i]=.25f+float(j%17)/128.f;input[1][i]=-.125f-float(j%13)/256.f;if(j<limit){left[j]=input[0][i];right[j]=input[1][i];mono[j]=.5f*(left[j]+right[j]);}}}
    for(int i=0;i<n;i+=block){const float* a[]{input[0].data()+i,input[1].data()+i};float* b[]{out[0].data()+i,out[1].data()+i};d->processReplacing(a,b,std::min(block,n-i));check(d->finite(),"record finite");}
    for(int i=0;i<n;++i){const float expected=i>=17&&i-17<limit?mono[i-17]:0.f;check(out[0][i]==expected&&out[1][i]==expected,"record capacity monitor");}
    const BeatBoxKit kit=d->kit();check(kit.recorded==(1u<<voice)&&validBeatBoxKit(kit),"record valid shape");
    auto equal=[](std::span<const float>a,const std::vector<float>&b){return a.size()==b.size()&&std::equal(a.begin(),a.end(),b.begin());};
    check(equal(kit.hats,voice==0?mono:saved[0])&&equal(kit.kicks,voice==1?mono:saved[1])&&equal(kit.snareLeft,voice==2?left:saved[2])&&equal(kit.snareRight,voice==2?right:saved[3]),"independent full recording PCM and untouched voices");
    captureCheck(*cap,false,kit);captureCheck(*cap,true,old);check(cap->cancel(),"release old");check(cap->request()&&cap->service(),"freeze new");captureCheck(*cap,true,kit);check(cap->cancel(),"release new");
    auto cold=std::make_unique<BeatBoxDSP>(sr);check(cold->restoreKit(kit),"cold restore");const int playback=std::max({int(kit.hats.size()),int(kit.kicks.size()),int(kit.snareLeft.size())})+257;
    std::array<float,8192> zeros{},a{},b{};const float* in[]{zeros.data(),zeros.data()};float* outputs[]{a.data(),b.data()};
    for(int i=0;i<playback;i+=block){const int len=std::min(block,playback-i);cold->processReplacing(in,outputs,len);check(cold->finite(),"replay finite");for(int k=0;k<len;++k){const size_t j=i+k+1;auto at=[&](auto v){return j<v.size()?v[j]:0.f;};float drum=1.0001f*at(kit.hats);drum+=1.0001f*at(kit.kicks);check(a[k]==drum+1.0001f*at(kit.snareLeft)&&b[k]==drum+1.0001f*at(kit.snareRight),"cold replay independent sample index");}}
    return static_cast<unsigned long long>(n)+playback;
}
int main(){unsigned scenes=0,comparisons=0,records=0;unsigned long long previewFrames=0,recordFrames=0;for(float sr:{44100.f,48000.f,88200.f,96000.f}){const int t=int(sr);const int n=4*t+257;PCM in{std::vector<float>(n),std::vector<float>(n)};for(int i=0;i<n;++i){in[0][i]=float(i%127-63)/512.f;in[1][i]=float(i%89-44)/512.f;}
    for(int s=0;s<4;++s){std::vector<Event> ev;if(s==0)ev={{257,4,.5f}};if(s==1)ev={{257,7,.25f}};if(s==2)ev={{257,7,.25f},{t,4,.5f},{t+257,7,.75f}};if(s==3)ev={{257,4,.5f},{t,4,.5f},{t+1,11,.25f},{t+257,4,.75f}};
        const auto ref=preview(sr,in,ev);const auto scalar=audition(sr,in,ev,1,false);check(ref==scalar,"independent sample-clock preview");
        for(int b:{31,127,512,8192}){const auto actual=audition(sr,in,ev,b,false);check(actual==scalar&&audition(sr,in,ev,b,true)==actual,"preview partition and in-place");++comparisons;previewFrames+=n;}++scenes;}
    for(unsigned v=0;v<3;++v)for(int b:{31,512,8192}){recordFrames+=record(sr,v,b);++records;}}
    std::printf("BeatBox boundary: %u preview scenes, %u exact partition and in-place comparisons, %llu stereo preview frames per set; %u full-capacity recording/capture/cold-replay cases, %llu stereo frames\n",scenes,comparisons,previewFrames,records,recordFrames);
}
