#include "../research/portable-pilot/LooplexSnapshotDSP.hpp"
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <thread>
using namespace mda_loop;
static void check(bool b){if(!b)std::abort();}
static bool same(float a,float b){return std::bit_cast<uint32_t>(a)==std::bit_cast<uint32_t>(b);}
int main(){
    unsigned blocks=0,snapshots=0;
    for(unsigned rate:{44100u,48000u,96000u})for(unsigned n:{1u,63u,512u}){
        Loop reference;mda_loop_snapshot::Loop tested;
        check(reference.prepare(rate,11)&&tested.prepare(rate,11));
        std::vector<float> l(n),r(n),a(n),b(n),x(n),y(n);
        reference.record(true);tested.record(true);
        auto compare=[&](unsigned q){
            for(unsigned i=0;i<n;++i){l[i]=float((q+i)%31+1)/64.f;r[i]=-float((q+2*i)%23+1)/64.f;}
            check(reference.render(l,r,a,b)&&tested.render(l,r,x,y));
            for(unsigned i=0;i<n;++i)check(same(a[i],x[i])&&same(b[i],y[i]));
            check(reference.position()==tested.position()&&reference.length()==tested.length()&&reference.isRecording()==tested.isRecording());++blocks;
        };
        for(unsigned q=0;q<80;++q)compare(q);
        reference.record(false);tested.record(false);
        const auto v=reference.recordedPcm();std::vector<int16_t> pcm(v.samples.begin(),v.samples.end());
        check(tested.requestSnapshot()&&tested.serviceSnapshot());
        // Clear changes the live logical capacity, then re-record over the frozen data.
        check(reference.clear(10)&&tested.clear(10));reference.record(true);tested.record(true);
        for(unsigned q=0;q<10;++q)compare(q+301);
        std::atomic<bool> go=false;
        std::thread audio([&]{while(!go.load())std::this_thread::yield();
            for(unsigned q=10;q<160;++q){
                if(q==80){reference.record(false);tested.record(false);}
                if(q==100){reference.record(true);tested.record(true);}
                if(q%17==0){check(reference.controls(.8f,.3f,.6f,.7f)&&tested.controls(.8f,.3f,.6f,.7f));}
                compare(q+301);
            }
        });
        go.store(true);mda_loop_snapshot::Loop::Snapshot saved;
        check(tested.copySnapshot(saved)&&saved.rate==rate&&saved.seconds==11&&saved.samples==pcm);
        check(tested.releaseSnapshot());audio.join();++snapshots;
        check(tested.requestSnapshot()&&tested.serviceSnapshot()&&tested.copySnapshot(saved));
        const auto live=reference.recordedPcm();check(saved.seconds==10&&saved.samples.size()==live.samples.size()&&std::equal(saved.samples.begin(),saved.samples.end(),live.samples.begin()));
        check(tested.releaseSnapshot());++snapshots;
        check(tested.restoreRecordedPcm({rate,11,pcm})&&reference.restoreRecordedPcm({rate,11,pcm}));
        for(unsigned q=0;q<20;++q)compare(q+901);
        check(tested.requestSnapshot()&&tested.cancelSnapshot()&&!tested.copySnapshot(saved));
    }
    Loop reference;mda_loop_snapshot::Loop tested;check(reference.prepare(8000,10)&&tested.prepare(8000,10));
    std::vector<float> l(80001,.25f),r(80001,-.125f),a(l.size()),b(l.size()),x(l.size()),y(l.size());
    reference.record(true);tested.record(true);check(reference.render(l,r,a,b)&&tested.render(l,r,x,y));
    check(a==x&&b==y&&reference.position()==1&&tested.position()==1);
    check(tested.requestSnapshot()&&tested.serviceSnapshot());mda_loop_snapshot::Loop::Snapshot saved;check(tested.copySnapshot(saved));
    const auto v=reference.recordedPcm();check(saved.samples.size()==160000&&std::equal(saved.samples.begin(),saved.samples.end(),v.samples.begin()));
    check(tested.releaseSnapshot());++snapshots;
    std::printf("%u bit-exact DSP blocks, %u PCM snapshots, clear/recapture, concurrent overdub and full ring wrap PASS\n",blocks,snapshots);
}
