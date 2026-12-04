#include "../src/ProjectLoopState.hpp"
#include <array>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <thread>
using namespace mda_rack;
static void check(bool b){if(!b)std::abort();}
static std::vector<std::uint8_t> config(bool reversed=false){
    using namespace project_pcm;
    std::vector<std::uint8_t> c(configHeader+3*configRow+4);
    put32(c.data(),legacyMagic);put32(c.data()+4,920);
    put32(c.data()+8,0x3f800000u);put32(c.data()+16,(1u<<3)|(1u<<7)|(1u<<9));put32(c.data()+20,3);
    auto row=[&](unsigned i,unsigned type,unsigned bank){c[configHeader+i*configRow]=type;c[configHeader+i*configRow+1]=bank;};
    row(0,looplexType,reversed?9:3);row(1,0,7);row(2,looplexType,reversed?3:9);
    put32(c.data()+c.size()-4,crc32(Bytes(c).first(c.size()-4)));return c;
}
static void render(LooplexAdapter& d,std::span<const float> l,std::span<const float> r,std::span<float> a,std::span<float> b){
    const float* in[]{l.data(),r.data()};float* out[]{a.data(),b.data()};d.processReplacing(in,out,int(l.size()));check(d.finite());
}
static void record(LooplexAdapter& d,float l,float r,unsigned n){
    std::vector<float> a(n,l),b(n,r),x(n),y(n);d.setParameter(2,1);render(d,a,b,x,y);check(a==x&&b==y);d.setParameter(2,0);
}
static void playback(LooplexAdapter& d,float l,float r,unsigned n){
    std::vector<float> z(n),a(n),b(n);render(d,z,z,a,b);
    for(unsigned i=0;i<n;++i){check(std::abs(a[i]-l)<.0001f&&std::abs(b[i]-r)<.0001f);}
}
int main(){
    unsigned scenes=0;
    for(unsigned rate:{44100u,48000u,96000u}){
        LooplexAdapter a(rate),b(rate),freshA(rate),freshB(rate);
        check(a.prepare(rate)&&b.prepare(rate)&&freshA.prepare(rate)&&freshB.prepare(rate));
        record(a,.125f,-.25f,63);record(b,-.375f,.0625f,257);
        using namespace project_loops;
        Capture capture;std::array<Entry,2> rows{{{3,&a},{9,&b}}};
        auto duplicate=rows;duplicate[1].bank=3;check(!capture.captureAtBoundary(duplicate));
        duplicate=rows;duplicate[1].loop=&a;check(!capture.captureAtBoundary(duplicate));
        // Pre-existing request belongs to a different operation and must survive rollback.
        check(b.requestSnapshot());check(!capture.captureAtBoundary(rows));check(a.requestSnapshot()&&a.cancelSnapshot());check(b.serviceSnapshot()&&b.releaseSnapshot());
        check(capture.captureAtBoundary(rows));
        auto c=config(true);std::vector<std::uint8_t> bytes{1,2,3};
        check(!capture.encode(c,32,bytes)&&bytes==std::vector<std::uint8_t>({1,2,3}));
        // Force old PCM pages to be overwritten before the control copy, then
        // continue rendering from a separate owner while encoding both slots.
        a.setParameter(1,1);record(a,.5f,.5f,63);
        std::atomic<bool> go=false;
        std::thread writer([&]{while(!go.load())std::this_thread::yield();b.setParameter(1,1);record(b,.25f,.25f,257);});
        go.store(true);check(capture.encode(c,8192,bytes));writer.join();capture.release();
        project_pcm::View view;check(project_pcm::inspect(bytes,8192,view));
        freshA.finishRecall();freshB.finishRecall();
        check(!restoreStaged(view,7,freshA));
        check(restoreStaged(view,3,freshA)&&restoreStaged(view,9,freshB));
        playback(freshA,.125f,-.25f,189);playback(freshB,-.375f,.0625f,771);
        playback(a,.5f,.5f,63);playback(b,.25f,.25f,257);
        auto corrupt=bytes;corrupt.back()^=1;check(!project_pcm::inspect(corrupt,8192,view));
        check(project_pcm::inspect(c,8192,view)&&view.legacy);
        freshA.finishRecall();check(restoreStaged(view,3,freshA));playback(freshA,0,0,63);
        ++scenes;
    }
    std::printf("%u two-instance capture/encode/restore scenes; identity, rollback and old/new PCM oracles PASS\n",scenes);
}
