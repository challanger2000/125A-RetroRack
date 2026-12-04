#include "../src/LooplexAdapter.hpp"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <limits>
using mda_rack::LooplexAdapter;
static void check(bool b){if(!b)std::abort();}
static void render(LooplexAdapter& d,std::span<const float> l,std::span<const float> r,std::span<float> a,std::span<float> b){
    const float* in[]{l.data(),r.data()};float* out[]{a.data(),b.data()};
    d.processReplacing(in,out,int(l.size()));check(d.finite());
}
static LooplexAdapter::Snapshot capture(LooplexAdapter& d){
    LooplexAdapter::Snapshot s;check(d.requestSnapshot()&&d.serviceSnapshot()&&d.copySnapshot(s)&&d.releaseSnapshot());return s;
}
int main(){
    unsigned cases=0,blocks=0;
    for(unsigned rate:{44100u,48000u,96000u})for(unsigned n:{1u,63u,512u}){
        LooplexAdapter source{float(rate)}, target{float(rate)};
        check(source.prepare(rate)&&target.prepare(rate));
        mda_loop::Loop ref;check(ref.prepare(rate,10));
        check(ref.controls(1,.5f,1,1));
        std::vector<float> l(n),r(n),a(n),b(n),x(n),y(n);
        source.setParameter(2,1);ref.record(true);
        for(unsigned block=0;block<40;++block){
            for(unsigned i=0;i<n;++i){l[i]=float((i+block)%31+1)/64;r[i]=-float((i+block)%23+1)/64;}
            if(block==20){source.setParameter(2,0);ref.record(false);}
            if(block==25){source.setParameter(2,1);ref.record(true);}
            render(source,l,r,a,b);check(ref.render(l,r,x,y)&&a==x&&b==y);++blocks;
        }
        const auto v=ref.recordedPcm();std::vector<int16_t> expected(v.samples.begin(),v.samples.end());
        check(source.requestSnapshot()&&source.cancelSnapshot()&&!source.serviceSnapshot());
        check(source.requestSnapshot()&&source.serviceSnapshot());
        // Re-preparation may not silently clear a snapshot in flight.
        check(!source.prepare(rate)&&!source.prepare(rate==96000?48000:96000));
        check(!source.prepare(std::numeric_limits<float>::quiet_NaN()));
        check(!source.restoreRecordedPcm({rate,10,expected}));
        LooplexAdapter::Snapshot saved;
        // Change the actual ring capacity and replace content while copying.
        std::thread audio([&]{source.setParameter(0,1);source.setParameter(1,1);source.setParameter(2,0);source.setParameter(2,1);render(source,l,r,a,b);});
        check(source.copySnapshot(saved));audio.join();
        check(saved.rate==rate&&saved.seconds==10&&saved.samples==expected);
        check(source.releaseSnapshot());
        auto fresh=capture(source);check(fresh.rate==rate&&fresh.seconds==200&&fresh.samples.size()==2*n);
        target.setParameter(2,1);target.finishRecall();check(target.restoreRecordedPcm(saved.view()));
        std::fill(l.begin(),l.end(),0);std::fill(r.begin(),r.end(),0);
        for(unsigned block=0;block<21;++block){
            render(target,l,r,a,b);
            for(unsigned i=0;i<n;++i){const auto j=2*((block*n+i)%(expected.size()/2));check(a[i]==float(expected[j])/32768.f&&b[i]==float(expected[j+1])/32768.f);}
        }
        check(capture(target).samples==expected);
        check(!target.restoreRecordedPcm({rate+1,10,expected}));check(capture(target).samples==expected);
        check(target.restoreRecordedPcm({rate,10,{}}));render(target,l,r,a,b);check(a==l&&b==r);
        ++cases;
    }
    std::printf("%u adapter lifecycle/recall cases; %u exact reference blocks; concurrent reset and PCM rollback PASS\n",cases,blocks);
}
