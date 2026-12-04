#include "../src/ProjectCaptureMailbox.hpp"
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <thread>
using namespace mda_rack;
static void check(bool b){if(!b)std::abort();}
static void putTone(LooplexAdapter& loop,int16_t l,int16_t r){
    std::array<int16_t,514> pcm{};
    for(size_t i=0;i<pcm.size();i+=2){pcm[i]=l;pcm[i+1]=r;}
    check(loop.restoreRecordedPcm({48000,10,pcm}));
}
static std::vector<std::uint8_t> config(){
    using namespace project_pcm;
    std::vector<std::uint8_t> c(configHeader+2*configRow+4);
    put32(c.data(),legacyMagic);put32(c.data()+4,920);put32(c.data()+8,0x3f800000u);
    put32(c.data()+16,(1u<<3)|(1u<<9));put32(c.data()+20,2);
    c[configHeader]=looplexType;c[configHeader+1]=9;
    c[configHeader+configRow]=looplexType;c[configHeader+configRow+1]=3;
    put32(c.data()+c.size()-4,crc32(Bytes(c).first(c.size()-4)));return c;
}
static void verify(project_loops::CaptureMailbox& box,int16_t l,int16_t r){
    auto c=config();std::vector<std::uint8_t> data;
    check(box.encode(c,8192,data));project_pcm::View v;
    check(project_pcm::inspect(data,8192,v));recorded_pcm::Owned a,b;
    check(recorded_pcm::decode(v.payloads[3],a)&&recorded_pcm::decode(v.payloads[9],b));
    check(a.samples.size()==514&&b.samples.size()==514);
    for(size_t i=0;i<a.samples.size();i+=2){check(a.samples[i]==l&&a.samples[i+1]==r);check(b.samples[i]==-l&&b.samples[i+1]==-r);}
}
int main(){
    using namespace project_loops;
    LooplexAdapter a(48000),b(48000);check(a.prepare(48000)&&b.prepare(48000));
    CaptureMailbox box;std::array<Entry,2> rows{{{3,&a},{9,&b}}};
    unsigned completed=0,abandoned=0,cancelled=0;
    for(unsigned i=1;i<=200;++i){
        putTone(a,int16_t(i*13),int16_t(i*17));putTone(b,-int16_t(i*13),-int16_t(i*17));
        check(box.begin(rows)&&box.waiting()&&!box.begin(rows));
        if(i%4==0){box.cancel();check(box.idle());box.service([]{std::abort();});++cancelled;continue;}
        std::atomic<bool> inService=false,proceed=false;int parameter=0;
        std::thread audio([&]{box.service([&]{parameter=int(i);inService.store(true);while(!proceed.load())std::this_thread::yield();});});
        while(!inService.load())std::this_thread::yield();
        check(!box.ready());
        if(i%4==1){
            box.cancel();check(!box.idle()&&!box.ready()&&!box.begin(rows));
            proceed.store(true);audio.join();check(box.idle());++abandoned;continue;
        }
        proceed.store(true);audio.join();check(box.ready()&&parameter==int(i));
        // Clear and record over the old material, then verify the saved PCM.
        for(auto* loop:{&a,&b}){
            loop->reset();loop->setParameter(2,1);
            std::array<float,257> x{},y{},u{},v{};x.fill(.5f);y.fill(-.25f);
            const float* in[]{x.data(),y.data()};float* out[]{u.data(),v.data()};
            loop->processReplacing(in,out,257);loop->setParameter(2,0);check(loop->finite());
        }
        verify(box,int16_t(i*13),int16_t(i*17));box.cancel();check(box.idle());++completed;
    }
    // Failed capture must leave a pre-existing request intact and allow reuse.
    check(b.requestSnapshot());check(box.begin(rows));box.service([]{std::abort();});
    check(!box.waiting()&&!box.ready());box.cancel();check(box.idle());
    check(b.serviceSnapshot()&&b.releaseSnapshot());
    putTone(a,11,22);putTone(b,-11,-22);check(box.begin(rows));box.service([]{});verify(box,11,22);box.cancel();check(box.idle());
    std::printf("%u completed captures, %u deterministic abandoned captures, %u cancelled-before-service captures; rollback and reuse PASS\n",completed,abandoned,cancelled);
}
