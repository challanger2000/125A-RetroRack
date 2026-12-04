#include "../src/ProjectLoopState.hpp"
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <thread>
using namespace mda_rack;
using namespace mda_rack::project_loops;
static void check(bool b){if(!b)std::abort();}
static std::vector<std::uint8_t> config(){
    using namespace project_pcm;
    std::vector<std::uint8_t> c(configHeader+2*configRow+4);
    put32(c.data(),legacyMagic);put32(c.data()+4,920);put32(c.data()+8,0x3f800000u);
    put32(c.data()+16,(1u<<3)|(1u<<9));put32(c.data()+20,2);
    c[configHeader]=looplexType;c[configHeader+1]=9;
    c[configHeader+configRow]=looplexType;c[configHeader+configRow+1]=3;
    put32(c.data()+c.size()-4,crc32(Bytes(c).first(c.size()-4)));return c;
}
static void write(LooplexAdapter& loop,int16_t level,unsigned frames){
    loop.reset();loop.setParameter(2,1);
    std::vector<float> l(frames,float(level)/32768.f),r(frames,-float(level)/32768.f),a(frames),b(frames);
    const float* in[]{l.data(),r.data()};float* out[]{a.data(),b.data()};
    loop.processReplacing(in,out,int(frames));loop.setParameter(2,0);check(loop.finite());
}
static void verify(const std::vector<uint8_t>& bytes,int16_t expected,unsigned frames){
    project_pcm::View v;check(project_pcm::inspect(bytes,65536,v));
    recorded_pcm::Owned a,b;check(recorded_pcm::decode(v.payloads[3],a)&&recorded_pcm::decode(v.payloads[9],b));
    check(a.samples.size()==2*frames&&b.samples.size()==2*frames&&a.seconds==10&&b.seconds==10);
    for(unsigned i=0;i<frames;++i){check(std::abs(int(a.samples[2*i])-expected)<=2&&std::abs(int(a.samples[2*i+1])+expected)<=2);check(std::abs(int(b.samples[2*i])+expected)<=2&&std::abs(int(b.samples[2*i+1])-expected)<=2);}
}
int main(){
    LooplexAdapter a(48000),b(48000);check(a.prepare(48000)&&b.prepare(48000));
    const std::array<Entry,2> rows{{{3,&a},{9,&b}}};const auto c=config();AudioEpoch epoch;
    auto pair=[&](int16_t level,unsigned n){epoch.begin();write(a,level,n);write(b,-level,n);epoch.end();};
    std::vector<uint8_t> bytes{11,22};const std::vector<uint8_t> retained=bytes;
    unsigned completed=0,rejected=0;
    for(unsigned i=1;i<=100;++i){
        const auto n=1u+i*7;const int16_t level=int16_t(i*123);
        pair(level,n);auto token=epoch.read();
        check(encodeLiveIfUnchanged(c,rows,65536,epoch,token,bytes));verify(bytes,level,n);++completed;
        auto old=bytes;check(!encodeLiveIfUnchanged(c,rows,32,epoch,token,bytes)&&bytes==old);++rejected;
        epoch.begin();check(!encodeLiveIfUnchanged(c,rows,65536,epoch,epoch.read(),bytes)&&bytes==old);epoch.end();++rejected;
        check(!encodeLiveIfUnchanged(c,rows,65536,epoch,token,bytes)&&bytes==old);++rejected;
        // Force a real change of both recorded contents halfway through the
        // same encodeRows copy path used by encodeLiveIfUnchanged.
        token=epoch.read();unsigned copied=0;
        const bool ok=encodeRows(c,rows,65536,
            [](const LooplexAdapter& loop,Shape& s){return loop.describeLive(s.rate,s.seconds,s.frames);},
            [&](const LooplexAdapter& loop,const Shape& s,LooplexAdapter::Snapshot& out){
                bool done=loop.copyLive(s.rate,s.seconds,s.frames,out);
                if(++copied==1){std::thread audio([&]{pair(int16_t(-level),n+1);});audio.join();}
                return done;
            },[&]{return epoch.unchanged(token);},bytes);
        check(!ok&&bytes==old&&copied==1);++rejected;
        check(encodeLiveIfUnchanged(c,rows,65536,epoch,epoch.read(),bytes));verify(bytes,-level,n+1);++completed;
    }
    // Actual optimistic copy racing repeated audio writes; accepting any
    // mixed epoch is forbidden. Stable snapshots are verified by PCM.
    pair(4096,4096);std::atomic<bool> go=false,done=false;
    std::thread audio([&]{while(!go.load())std::this_thread::yield();for(unsigned i=0;i<100;++i){pair(i%2?4096:8192,4096);std::this_thread::yield();}done=true;});
    unsigned attempts=0,stable=0,conflicts=0;go=true;
    do {
        auto old=bytes;auto token=epoch.read();
        if(encodeLiveIfUnchanged(c,rows,65536,epoch,token,bytes)){
            project_pcm::View v;recorded_pcm::Owned first;check(project_pcm::inspect(bytes,65536,v)&&recorded_pcm::decode(v.payloads[3],first));
            const int16_t level=first.samples[0]>6000?8192:4096;verify(bytes,level,4096);++stable;
        }else{check(bytes==old);++conflicts;}
        ++attempts;
    }while(!done.load()&&attempts<2000);
    audio.join();check(encodeLiveIfUnchanged(c,rows,65536,epoch,epoch.read(),bytes));verify(bytes,4096,4096);
    check(attempts==stable+conflicts);std::printf("%u stable idle cases, %u deterministic rejections; %u concurrent attempts (%u stable, %u rejected) PASS\n",completed,rejected,attempts,stable,conflicts);
}
