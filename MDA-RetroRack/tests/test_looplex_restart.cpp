#include "../src/LooplexAdapter.hpp"
#include <array>
#include <cstdlib>
#include <cstdio>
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
    unsigned scenes=0,blocks=0;
    for(unsigned rate:{44100u,48000u,96000u})for(unsigned n:{1u,63u,512u}){
        LooplexAdapter d(rate);check(d.prepare(rate));
        std::vector<float> l(n),r(n),a(n),b(n);
        auto play=[&](const LooplexAdapter::Snapshot& saved,unsigned start,unsigned count){
            std::fill(l.begin(),l.end(),0);std::fill(r.begin(),r.end(),0);
            for(unsigned q=0;q<count;++q){render(d,l,r,a,b);++blocks;
                for(unsigned i=0;i<n;++i){const auto j=2*((start+q*n+i)%(saved.samples.size()/2));
                    check(a[i]==float(saved.samples[j])/32768.f&&b[i]==float(saved.samples[j+1])/32768.f);}
            }
        };
        d.restartPlayback();check(capture(d).samples.empty());render(d,l,r,a,b);check(a==l&&b==r);
        d.setParameter(2,1.f);
        for(unsigned q=0;q<5;++q){
            for(unsigned i=0;i<n;++i){l[i]=float((q*n+i)%31+1)/64.f;r[i]=-float((q*n+i)%23+1)/64.f;}
            render(d,l,r,a,b);check(a==l&&b==r);
        }
        auto saved=capture(d);check(saved.rate==rate&&saved.seconds==10&&saved.samples.size()==10*n);
        for(unsigned i=0;i<5*n;++i){check(std::abs(float(saved.samples[2*i])/32768.f-float(i%31+1)/64.f)<.0001f);check(std::abs(float(saved.samples[2*i+1])/32768.f+float(i%23+1)/64.f)<.0001f);}
        // Restart with Record still on in the parameter bank. No new edge.
        d.restartPlayback();d.setParameter(2,1.f);play(saved,0,7);
        check(capture(d).samples==saved.samples);
        // Restart while partway through playback with an outstanding snapshot.
        check(d.requestSnapshot()&&d.serviceSnapshot());d.restartPlayback();play(saved,0,6);
        LooplexAdapter::Snapshot pending;check(d.copySnapshot(pending)&&pending.samples==saved.samples&&pending.seconds==saved.seconds&&d.releaseSnapshot());
        // Explicit new recording edge is still meaningful after reactivation.
        d.setParameter(2,0.f);d.setParameter(2,1.f);
        std::fill(l.begin(),l.end(),.125f);std::fill(r.begin(),r.end(),-.25f);render(d,l,r,a,b);d.setParameter(2,0.f);
        auto changed=capture(d);check(changed.samples!=saved.samples&&changed.samples.size()==saved.samples.size());
        d.restartPlayback();play(changed,0,5);check(capture(d).samples==changed.samples);
        // New-project and explicit Reset semantics remain destructive.
        d.finishRecall();check(capture(d).samples.empty());render(d,l,r,a,b);check(a==l&&b==r);
        d.setParameter(2,1);std::fill(l.begin(),l.end(),.25f);render(d,l,r,a,b);d.setParameter(2,0);check(!capture(d).samples.empty());
        d.setParameter(1,1);check(capture(d).samples.empty());++scenes;
    }
    std::printf("%u same-rate restart scenes, %u exact playback blocks, record edges, snapshot and explicit reset PASS\n",scenes,blocks);
}
