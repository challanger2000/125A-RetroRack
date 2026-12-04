#include "../src/LooplexAdapter.hpp"
#include <array>
#include <cstdlib>
#include <cstdio>
#include <vector>
using mda_loop::Loop;
using mda_loop::RecordedPcm;
static void check(bool ok){if(!ok)std::abort();}
static void render(Loop& d,std::span<const float> l,std::span<const float> r,
                   std::span<float> a,std::span<float> b){check(d.render(l,r,a,b));}
static void pcmOracle(Loop& d,const std::vector<int16_t>& pcm,unsigned offset,unsigned frames){
    std::vector<float> z(frames),a(frames),b(frames);
    render(d,z,z,a,b);
    for(unsigned i=0;i<frames;++i){
        const auto j=2*((i+offset)%(pcm.size()/2));
        check(a[i]==float(pcm[j])*.000030517578f&&b[i]==float(pcm[j+1])*.000030517578f);
    }
}
int main(){
    unsigned cases=0, rejects=0;
    for(unsigned rate:{44100u,48000u,96000u})for(unsigned n:{1u,63u,512u}){
        Loop source,target;
        check(source.prepare(rate,11)&&target.prepare(rate,12));
        std::vector<float> l(n),r(n),a(n),b(n);
        for(unsigned i=0;i<n;++i){l[i]=float(i%31+1)/64.f;r[i]=-float(i%23+1)/64.f;}
        source.record(true);render(source,l,r,a,b);check(a==l&&b==r);
        // Save while the first recording is still open; subsequent writes must not affect the copy.
        const auto view=source.recordedPcm();
        std::vector<int16_t> pcm(view.samples.begin(),view.samples.end());
        check(view.rate==rate&&view.seconds==11&&pcm.size()==2*n);
        for(unsigned i=0;i<n;++i){check(std::abs(float(pcm[2*i])/32768.f-l[i])<.0001f);check(std::abs(float(pcm[2*i+1])/32768.f-r[i])<.0001f);}
        source.record(false);source.record(true);render(source,l,r,a,b);source.record(false);
        check(target.restoreRecordedPcm({rate,11,pcm}));
        check(!target.isRecording()&&target.position()==0&&target.length()==n);
        check(target.recordedPcm().seconds==11&&std::equal(pcm.begin(),pcm.end(),target.recordedPcm().samples.begin()));
        pcmOracle(target,pcm,0,2*n+1);
        const auto pos=target.position();
        std::vector<int16_t> over(2*rate*10+2,1);
        for(auto bad:{RecordedPcm{rate+1,11,pcm},RecordedPcm{rate,9,pcm},RecordedPcm{rate,13,pcm},RecordedPcm{rate,10,over},RecordedPcm{rate,11,std::span(pcm).first(1)}}){
            check(!target.restoreRecordedPcm(bad));
            check(target.position()==pos&&target.length()==n&&!target.isRecording()&&target.recordedPcm().seconds==11);
            check(std::equal(pcm.begin(),pcm.end(),target.recordedPcm().samples.begin()));++rejects;
        }
        pcmOracle(target,pcm,unsigned(pos),n);
        check(target.restoreRecordedPcm({rate,10,{}}));
        check(target.length()==0&&target.position()==0&&!target.isRecording());
        std::fill(l.begin(),l.end(),0);std::fill(r.begin(),r.end(),0);render(target,l,r,a,b);check(a==l&&b==r);
        ++cases;
    }
    // Physical capacity wrap and exact endpoint; no stale sample beyond the saved loop.
    Loop full, copy, empty;check(full.prepare(8000,10)&&copy.prepare(8000,10));
    std::vector<float> l(80001,.25f),r(80001,-.125f),a(l.size()),b(l.size());
    full.record(true);render(full,l,r,a,b);full.record(false);
    auto v=full.recordedPcm();std::vector<int16_t> pcm(v.samples.begin(),v.samples.end());
    check(pcm.size()==160000&&full.position()==1);
    check(!empty.restoreRecordedPcm({8000,10,pcm}));
    check(copy.restoreRecordedPcm({8000,10,pcm}));pcmOracle(copy,pcm,0,80001);
    // Actual adapter: recall applies controls and clears transient record edges before importing the PCM.
    mda_rack::LooplexAdapter source(44100), target(44100);
    check(source.prepare(44100)&&target.prepare(44100));
    std::array<float,128> al{},ar{},ao{},bo{};al.fill(.125f);ar.fill(-.25f);
    const float* in[]{al.data(),ar.data()};float* out[]{ao.data(),bo.data()};
    source.setParameter(2,1.f);source.processReplacing(in,out,128);source.setParameter(2,0.f);
    mda_rack::LooplexAdapter::Snapshot av;
    check(source.requestSnapshot()&&source.serviceSnapshot()&&source.copySnapshot(av)&&source.releaseSnapshot());
    const auto& ap=av.samples;
    target.setParameter(2,1.f);target.finishRecall();check(target.restoreRecordedPcm(av.view()));
    al.fill(0);ar.fill(0);target.processReplacing(in,out,128);
    for(unsigned i=0;i<128;++i){check(ao[i]==float(ap[2*i])/32768.f&&bo[i]==float(ap[2*i+1])/32768.f);check(std::abs(ao[i]-.125f)<.0001f&&std::abs(bo[i]+.25f)<.0001f);}
    target.processReplacing(in,out,128);mda_rack::LooplexAdapter::Snapshot recalled;
    check(target.requestSnapshot()&&target.serviceSnapshot()&&target.copySnapshot(recalled)&&target.releaseSnapshot());check(ap==recalled.samples);
    std::printf("%u record/restore/clear cases; %u rollback cases; full wrap and adapter PCM recall PASS\n",cases,rejects);
}
