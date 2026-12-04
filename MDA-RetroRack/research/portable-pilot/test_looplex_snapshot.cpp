#include "LooplexSnapshotDSP.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <thread>
static void check(bool b){if(!b)std::abort();}
static bool exact(float a,float b){return std::bit_cast<uint32_t>(a)==std::bit_cast<uint32_t>(b);}
int main(){
 unsigned blocks=0,snapshots=0;
 for(unsigned rate:{44100u,48000u,96000u})for(unsigned n:{1u,63u,512u}){
    mda_loop::Loop original;mda_loop_snapshot::Loop candidate;
    check(original.prepare(rate,10)&&candidate.prepare(rate,10));
    std::vector<float> l(n),r(n),a(n),b(n),x(n),y(n);
    for(unsigned block=0;block<400;++block){
        if(block%37==0){const bool on=(block/37)%2==0;original.record(on);candidate.record(on);}
        if(block%47==0){const float p=float(block%101)/100.f;check(original.controls(.8f,p,.65f,.7f)&&candidate.controls(.8f,p,.65f,.7f));}
        if(block==201){check(original.clear(10)&&candidate.clear(10));original.record(true);candidate.record(true);}
        for(unsigned i=0;i<n;++i){l[i]=float((i+block)%31-0u)/64.f;r[i]=-float((i+block)%23)/64.f;}
        if(block%13==0){check(candidate.requestSnapshot()&&candidate.cancelSnapshot()&&!candidate.serviceSnapshot());check(candidate.requestSnapshot()&&candidate.serviceSnapshot());}
        const auto v=original.recordedPcm();std::vector<int16_t> expected;
        if(block%13==0)expected.assign(v.samples.begin(),v.samples.end());
        check(original.render(l,r,a,b));
        mda_loop_snapshot::Loop::Snapshot saved;
        if(block%13==0){std::thread audio([&]{check(candidate.render(l,r,x,y));});check(candidate.copySnapshot(saved));audio.join();check(saved.rate==rate&&saved.seconds==10&&saved.samples==expected);check(candidate.releaseSnapshot());++snapshots;}
        else check(candidate.render(l,r,x,y));
        for(unsigned i=0;i<n;++i)check(exact(a[i],x[i])&&exact(b[i],y[i]));
        check(original.length()==candidate.length()&&original.position()==candidate.position()&&original.isRecording()==candidate.isRecording());++blocks;
    }
    check(candidate.requestSnapshot()&&candidate.serviceSnapshot());mda_loop_snapshot::Loop::Snapshot saved;check(candidate.copySnapshot(saved));
    auto v=original.recordedPcm();check(saved.samples.size()==v.samples.size()&&std::equal(saved.samples.begin(),saved.samples.end(),v.samples.begin()));
    check(!candidate.restoreRecordedPcm(saved.view())&&!candidate.prepare(rate,10));check(candidate.releaseSnapshot());
    check(candidate.restoreRecordedPcm(saved.view())&&original.restoreRecordedPcm(saved.view()));
    std::fill(l.begin(),l.end(),0);std::fill(r.begin(),r.end(),0);check(original.render(l,r,a,b)&&candidate.render(l,r,x,y));for(unsigned i=0;i<n;++i)check(exact(a[i],x[i])&&exact(b[i],y[i]));
 }
 // full ring, clear with outstanding snapshot, actual original PCM oracle
 mda_loop::Loop original;mda_loop_snapshot::Loop candidate;check(original.prepare(8000,10)&&candidate.prepare(8000,10));
 std::vector<float> l(80001,.25f),r(l.size(),-.125f),a(l.size()),b(l.size()),x(l.size()),y(l.size());
 original.record(true);candidate.record(true);check(original.render(l,r,a,b)&&candidate.render(l,r,x,y)&&a==x&&b==y);
 auto v=original.recordedPcm();std::vector<int16_t> expected(v.samples.begin(),v.samples.end());check(expected.size()==160000);
 check(candidate.requestSnapshot()&&candidate.serviceSnapshot()&&candidate.clear(10));candidate.record(true);std::fill(l.begin(),l.end(),-.25f);check(candidate.render(l,r,x,y));
 mda_loop_snapshot::Loop::Snapshot saved;check(candidate.copySnapshot(saved)&&saved.samples==expected);check(candidate.releaseSnapshot());
 std::printf("%u bit-exact blocks, %u concurrent snapshots, full wrap and clear passed\n",blocks,snapshots);
}
