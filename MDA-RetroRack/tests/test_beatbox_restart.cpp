#include "../src/BeatBoxDSP.hpp"
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <vector>
using mda_rack::BeatBoxDSP;
static void check(bool b){if(!b)std::abort();}
static void render(BeatBoxDSP& d,std::vector<float>& l,std::vector<float>& r,std::vector<float>& a,std::vector<float>& b){
    const float* in[]{l.data(),r.data()};float* out[]{a.data(),b.data()};
    d.processReplacing(in,out,int(l.size()));check(d.finite());
}
int main(){
    unsigned cases=0,frames=0;
    for(float rate:{44100.f,48000.f,96000.f})for(unsigned n:{63u,257u,512u}){
        auto d=std::make_unique<BeatBoxDSP>(rate),fresh=std::make_unique<BeatBoxDSP>(rate);
        std::vector<float> l(n),r(n),a(n),b(n),x(n),y(n);
        l[0]=.5f;r[0]=-.25f;render(*d,l,r,a,b);
        auto restart=[&](float record){
            auto next=std::make_unique<BeatBoxDSP>(rate);
            next->setParameter(10,record);next->finishRecall();
            check(next->copyKitFrom(*d));d=std::move(next);
        };
        restart(0.f);render(*d,l,r,a,b);render(*fresh,l,r,x,y);check(a==x&&b==y);
        // Record distinct mono hat, mono kick and stereo snare content.
        for(unsigned voice=0;voice<3;++voice){
            d->setParameter(10,voice==0?.5f:voice==1?.7f:1.f);
            for(unsigned i=0;i<n;++i){l[i]=float(voice+1)/8.f+float(i%7)/128.f;r[i]=float(voice+1)/16.f-float(i%5)/128.f;}
            render(*d,l,r,a,b);
            for(unsigned i=0;i<n;++i)check(a[i]==.5f*(l[i]+r[i])&&b[i]==a[i]);
        }
        // Record control remains high: same value must not rearm.
        for(unsigned repeat=0;repeat<3;++repeat){
            restart(1.f);d->setParameter(10,1.f);
            std::fill(l.begin(),l.end(),0.f);std::fill(r.begin(),r.end(),0.f);
            render(*d,l,r,a,b);
            for(unsigned i=0;i<n;++i){
                float expectedL=0,expectedR=0;
                if(i+1<n){
                    const unsigned j=i+1;const float u=float(j%7)/128.f,v=float(j%5)/128.f;
                    constexpr float gain=1.0001f;
                    float drums=gain*(.5f*(.125f+u+.0625f-v));
                    drums+=gain*(.5f*(.25f+u+.125f-v));
                    expectedL=drums+gain*(.375f+u);expectedR=drums+gain*(.1875f-v);
                }
                check(std::abs(a[i]-expectedL)<1e-6f&&std::abs(b[i]-expectedR)<1e-6f);++frames;
            }
        }
        // A genuine new record edge is still meaningful.
        d->setParameter(10,0.f);d->setParameter(10,1.f);
        std::fill(l.begin(),l.end(),.25f);std::fill(r.begin(),r.end(),-.125f);render(*d,l,r,a,b);
        for(unsigned i=0;i<n;++i)check(a[i]==.0625f&&b[i]==a[i]);
        restart(1.f);std::fill(l.begin(),l.end(),0.f);std::fill(r.begin(),r.end(),0.f);render(*d,l,r,a,b);
        for(unsigned i=0;i+1<n;++i)check(std::abs((a[i]-b[i])-1.0001f*.375f)<1e-6f);
        auto other=std::make_unique<BeatBoxDSP>(rate==44100.f?48000.f:44100.f);
        check(!other->copyKitFrom(*d));
        ++cases;
    }
    std::printf("%u kit restart cases, %u independent stereo playback frames, factory/reset/record-edge controls PASS\n",cases,frames);
}
