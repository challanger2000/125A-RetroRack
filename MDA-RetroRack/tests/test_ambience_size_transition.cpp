#include "../src/RackAmbienceDSP.hpp"
#include "AmbienceTailOracle.hpp"
#include <array>
#include <vector>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <bit>
#include <cstdint>
using rack_ambience_dsp::Ambience;
static void check(bool b){if(!b)std::abort();}
static bool exact(float a,float b){return std::bit_cast<uint32_t>(a)==std::bit_cast<uint32_t>(b);}
template<class D> void tick(D& d,const float* l,const float* r,float* a,float* b,int n){
    const float* in[]{l,r};float* out[]{a,b};d.processReplacing(in,out,n);
}
int main(){
    unsigned cases=0;
    for(float rate:{44100.f,48000.f,88200.f,96000.f}){
        const unsigned fade=unsigned(rate*.03f+.5f);
        const unsigned pre=4096,n=pre+fade*3+1024;
        std::vector<float> l(n),r(n),refL(n),refR(n),a(n),b(n),x(n),y(n);
        for(unsigned i=0;i<n;++i){l[i]=.27f*std::sin(float(i)*.013f);r[i]=.23f*std::cos(float(i)*.021f);}
        for(float start:{.1f,.7f,1.f})for(float target:{0.f,.4f,.9f}){
            Ambience base(rate),candidate(rate);
            AmbienceTailOracle orig(rate);
            base.setParameter(0,start);candidate.setParameter(0,start);orig.setParameter(0,start);
            tick(base,l.data(),r.data(),a.data(),b.data(),pre);
            tick(candidate,l.data(),r.data(),x.data(),y.data(),pre);
            tick(orig,l.data(),r.data(),refL.data(),refR.data(),pre);
            for(unsigned i=0;i<pre;++i)check(exact(a[i],refL[i])&&exact(b[i],refR[i]));
            candidate.setParameter(0,target);
            // Old network's continuation must be exactly the first sample.
            tick(base,l.data()+pre,r.data()+pre,a.data()+pre,b.data()+pre,1);
            tick(candidate,l.data()+pre,r.data()+pre,x.data()+pre,y.data()+pre,1);
            check(exact(a[pre],x[pre])&&exact(b[pre],y[pre]));
            // Construct independent reset-to-new-size reference from same history.
            orig.setParameter(0,target);
            tick(orig,l.data()+pre,r.data()+pre,refL.data()+pre,refR.data()+pre,n-pre);
            tick(candidate,l.data()+pre+1,r.data()+pre+1,x.data()+pre+1,y.data()+pre+1,n-pre-1);
            check(candidate.finite());
            for(unsigned i=pre+fade-1;i<n;++i)check(exact(x[i],refL[i])&&exact(y[i],refR[i]));
            // Arbitrary callback partitioning with multiple retargets during a fade.
            auto render=[&](unsigned block,std::vector<float>& L,std::vector<float>& R){
                Ambience d(rate);d.setParameter(0,start);
                unsigned at=0;
                for(unsigned boundary:{pre,pre+17,pre+43,pre+fade*2+9,n}){
                    while(at<boundary){const auto k=std::min(block,boundary-at);
                        tick(d,l.data()+at,r.data()+at,L.data()+at,R.data()+at,int(k));at+=k;}
                    if(boundary==pre)d.setParameter(0,target);
                    else if(boundary==pre+17)d.setParameter(0,.35f);
                    else if(boundary==pre+43)d.setParameter(0,.85f);
                    else if(boundary<n)d.setParameter(0,.15f);
                }
                check(d.finite());
            };
            render(1,a,b);
            for(unsigned block:{63u,128u,512u,8192u}){
                render(block,x,y);
                for(unsigned i=0;i<n;++i)check(exact(a[i],x[i])&&exact(b[i],y[i]));
                ++cases;
            }
        }
    }
    std::printf("AMBIENCE_SIZE transition endpoint, fixed response and partition cases=%u PASS\n",cases);
}
