#include "../src/BeatBoxKitWire.hpp"
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <source_location>
using namespace mda_rack;
namespace wire=beatbox_wire;
static void check(bool b,std::source_location loc=std::source_location::current()){
    if(!b){std::fprintf(stderr,"%u: check failed\n",loc.line());std::abort();}
}
static void record(BeatBoxDSP& d,unsigned voice,unsigned count,float base){
    d.setParameter(10,0.f);d.setParameter(10,voice==0?.5f:voice==1?.7f:1.f);
    std::array<float,256> l{},r{},a{},b{};
    const float* in[]{l.data(),r.data()};float* out[]{a.data(),b.data()};
    for(unsigned first=0;first<count;first+=256){
        const auto n=std::min(256u,count-first);
        for(unsigned j=0;j<n;++j){l[j]=base+float((first+j)%7)/128.f;r[j]=-base*.5f+float((first+j)%5)/128.f;}
        d.processReplacing(in,out,int(n));check(d.finite());
    }
    d.setParameter(10,0.f);
}
static std::vector<uint8_t> bytes(BeatBoxKit kit){std::vector<uint8_t> out;check(wire::encode(kit,1280024,out));return out;}
static void verify(const BeatBoxCapture& capture,const std::vector<uint8_t>& expected){
    wire::Owned kit;check(wire::copyCaptured(capture,kit));check(bytes(kit.view())==expected);
}
int main(){
    const auto before=mda_snapshot::processStorageBudget.used();unsigned cases=0;
    for(float rate:{44100.f,48000.f,88200.f,96000.f}){
        auto capture=std::make_unique<BeatBoxCapture>();auto dsp=std::make_unique<BeatBoxDSP>(rate);
        dsp->attachCapture(*capture);
        check(capture->request()&&capture->service());verify(*capture,bytes(dsp->kit()));check(capture->cancel());
        for(unsigned iteration=0;iteration<20;++iteration){
            for(unsigned voice=0;voice<3;++voice)record(*dsp,voice,257+iteration*17,float(voice+1)/8.f);
            auto old=bytes(dsp->kit());check(capture->request()&&capture->service());
            // Deliberately shorten and overwrite all four sample channels.
            // First overwrite is guaranteed, then more recording runs while
            // the control thread reads retained metadata and sample pages.
            record(*dsp,0,131,.0625f);
            std::atomic<bool> go=false,done=false;
            std::thread audio([&]{while(!go.load())std::this_thread::yield();
                record(*dsp,1,4097,.125f);record(*dsp,2,8193,.1875f);done=true;});
            go=true;verify(*capture,old);audio.join();check(done&&bytes(dsp->kit())!=old);
            verify(*capture,old);check(capture->cancel()&&capture->idle());
            check(capture->request()&&capture->service());verify(*capture,bytes(dsp->kit()));check(capture->cancel());
            // Request discarded before the audio boundary; no stale data.
            check(capture->request()&&capture->cancel()&&!capture->service());++cases;
        }
        // Both actual quiescent copy and restore must refresh the mirror.
        auto other=std::make_unique<BeatBoxDSP>(rate);record(*other,2,321,.375f);
        check(dsp->copyKitFrom(*other));check(capture->request()&&capture->service());verify(*capture,bytes(other->kit()));check(capture->cancel());
        record(*other,1,1025,.5f);check(dsp->restoreKit(other->kit()));check(capture->request()&&capture->service());verify(*capture,bytes(other->kit()));check(capture->cancel());
        // Full capacity in both sample-rate classes, including last pages.
        for(unsigned voice=0;voice<3;++voice)record(*dsp,voice,120000,.25f);
        const auto full=bytes(dsp->kit());check(capture->request()&&capture->service());
        for(unsigned voice=0;voice<3;++voice)record(*dsp,voice,120000,.5f);
        verify(*capture,full);check(capture->cancel());
        check(capture->request()&&capture->service());verify(*capture,bytes(dsp->kit()));check(capture->cancel());
    }
    check(mda_snapshot::processStorageBudget.used()==before);
    std::printf("%u three-voice snapshot scenes with overwrite and cancellation, factory, lifecycle, full capacity and allocation lifetime PASS\n",cases);
}
