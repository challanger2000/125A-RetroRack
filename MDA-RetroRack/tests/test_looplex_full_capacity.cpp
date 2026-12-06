#include "../src/LooplexAdapter.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <source_location>
#include <vector>

using Adapter=mda_rack::LooplexAdapter;
static void check(bool ok,std::source_location loc=std::source_location::current()){
    if(!ok){std::fprintf(stderr,"LOOPLEX_FULL_FAIL line=%u\n",loc.line());std::abort();}
}
using Stereo=std::array<float,2>;
using Word=std::array<int16_t,2>;
// Fixed capacity and frame-index model, independent of production snapshot,
// stereo packing, callback bookkeeping and ring-pointer implementation.
struct Oracle {
    std::vector<Word> words;
    size_t cursor=0,recorded=0;
    uint32_t random=1;
    float previous=0;
    explicit Oracle(size_t n):words(n){}
    static int16_t quantize(float v){
        const auto biased=std::floor(std::clamp(v,-100000.f,100000.f)+100000.5f);
        return static_cast<int16_t>(std::clamp(static_cast<int>(biased)-100000,-32768,32767));
    }
    Stereo step(Stereo input,bool record,float feedback){
        const Word old=cursor<recorded?words[cursor]:Word{};
        random=random*214013u+2531011u;
        const float noise=.000061f*float(int((random>>16)&32767u)-16384);
        const float l=feedback*float(old[0]),r=feedback*float(old[1]);
        if(record){
            words[cursor]={quantize(32768.f*input[0]+l+noise-previous),
                           quantize(32768.f*input[1]+r-noise+previous)};
            recorded=std::max(recorded,cursor+1);
        }
        previous=noise;
        cursor=(cursor+1)%words.size();
        return {input[0]+.000030517578f*l,input[1]+.000030517578f*r};
    }
    std::vector<int16_t> pcm()const{
        std::vector<int16_t> out;out.reserve(recorded*2);
        for(size_t i=0;i<recorded;++i){out.push_back(words[i][0]);out.push_back(words[i][1]);}
        return out;
    }
};
static std::vector<int16_t> live(Adapter& d,unsigned rate,size_t frames){
    unsigned sr=0,seconds=0;size_t n=0;Adapter::Snapshot s;
    check(d.describeLive(sr,seconds,n)&&sr==rate&&seconds==10&&n==frames);
    check(d.copyLive(sr,seconds,n,s)&&s.rate==rate&&s.seconds==10&&s.samples.size()==2*frames);
    return s.samples;
}
int main(){
    unsigned cases=0;uint64_t compared=0,words=0;
    for(unsigned rate:{44100u,48000u,88200u,96000u})for(unsigned block:{63u,8192u}){
        const size_t capacity=size_t(rate)*10;
        Adapter d{float(rate)};check(d.prepare(float(rate)));Oracle ref(capacity);
        std::vector<float> l(block),r(block),a(block),b(block);
        size_t absolute=0;
        auto process=[&](size_t frames,bool record,float fb,bool silence){
            for(size_t done=0;done<frames;){
                const auto n=std::min<size_t>(block,frames-done);
                for(size_t i=0;i<n;++i){
                    const size_t t=absolute+i;
                    l[i]=silence?0.f:float(int(t%127)-63)/256.f;
                    r[i]=silence?0.f:float(int(t%89)-44)/128.f;
                }
                const float* in[]{l.data(),r.data()};float* out[]{a.data(),b.data()};
                d.processReplacing(in,out,int(n));check(d.finite());
                for(size_t i=0;i<n;++i){
                    const auto e=ref.step({l[i],r[i]},record,fb);
                    check(a[i]==e[0]&&b[i]==e[1]&&std::isfinite(a[i])&&std::isfinite(b[i]));
                    ++compared;
                }
                done+=n;absolute+=n;
            }
        };
        d.setParameter(2,1.f);
        process(capacity-1,true,1.f,false);
        check(d.length()==capacity-1);
        process(1,true,1.f,false);
        check(d.length()==capacity&&ref.cursor==0);
        const auto before=ref.pcm();
        check(live(d,rate,capacity)==before);words+=before.size();
        // Hold one full snapshot across an entire destructive overdub pass,
        // plus a partial page. Every original page must remain available.
        check(d.requestSnapshot()&&d.serviceSnapshot());
        d.setParameter(5,.5f);
        process(capacity+257,true,.5f,false);
        check(d.length()==capacity&&ref.cursor==257);
        Adapter::Snapshot frozen;
        check(d.copySnapshot(frozen)&&frozen.rate==rate&&frozen.seconds==10&&frozen.samples==before);
        words+=before.size();
        std::vector<uint8_t> bytes(before.size()*2);
        check(d.writeSnapshotLE(rate,10,bytes));
        for(size_t i=0;i<before.size();++i){
            const auto v=static_cast<uint16_t>(before[i]);
            check(bytes[2*i]==static_cast<uint8_t>(v)&&bytes[2*i+1]==static_cast<uint8_t>(v>>8));
        }
        check(d.releaseSnapshot());
        const auto after=ref.pcm();
        check(before!=after&&live(d,rate,capacity)==after);words+=after.size();
        d.setParameter(2,0.f);
        process(capacity+13,false,.5f,true);
        check(live(d,rate,capacity)==after);words+=after.size();
        // Reject inconsistent shape without changing the existing recording.
        check(!d.restoreRecordedPcm({rate,10,std::span<const int16_t>(before).first(before.size()-1)}));
        check(live(d,rate,capacity)==after);words+=after.size();
        // Cold recall the frozen recording; playback begins at sample zero,
        // even with the Record parameter still logically high.
        d.setParameter(2,1.f);d.finishRecall();
        check(d.restoreRecordedPcm(frozen.view()));
        d.setParameter(2,1.f); // identical value, not a new record edge
        ref.cursor=0;ref.previous=0;ref.random=1;
        for(size_t i=0;i<capacity;++i)ref.words[i]={before[2*i],before[2*i+1]};
        process(capacity+1,false,.5f,true);
        check(live(d,rate,capacity)==before);words+=before.size();
        // Reopening a short recording cannot expose stale PCM beyond it.
        d.setParameter(1,1.f);check(d.length()==0);
        std::fill(l.begin(),l.end(),0);std::fill(r.begin(),r.end(),0);
        const float* in[]{l.data(),r.data()};float* out[]{a.data(),b.data()};
        d.processReplacing(in,out,int(block));check(d.finite());
        check(std::all_of(a.begin(),a.end(),[](float v){return v==0.f;})&&a==b);
        ++cases;
        std::printf("LOOPLEX_FULL rate=%u block=%u capacity=%zu PASS\n",rate,block,capacity);
    }
    std::printf("LOOPLEX_FULL_TOTAL cases=%u stereo_frames=%llu exact_pcm_words=%llu PASS\n",cases,(unsigned long long)compared,(unsigned long long)words);
}
