#include "../src/RackMultiBandDSP.hpp"
#include "../src/RackRoundPanDSP.hpp"
#include "MultiBandOracle.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>
static void check(bool v){if(!v)std::abort();}
using Buffer=std::vector<float>;
template<class D> void render(D& d,const Buffer& l,const Buffer& r,Buffer& a,Buffer& b,unsigned block){
    for(unsigned at=0;at<l.size();){
        unsigned n=std::min(block,unsigned(l.size())-at);
        const float* in[]{l.data()+at,r.data()+at};float* out[]{a.data()+at,b.data()+at};
        d.processReplacing(in,out,int(n));at+=n;
    }
}
int main(){
    constexpr unsigned frames=8192;
    Buffer l(frames),r(frames),a(frames),b(frames),x(frames),y(frames),u(frames),v(frames);
    unsigned bandCases=0,bandNeg=0,bandUnchanged=0,panCases=0,panNeg=0;
    double bandError=0,panError=0;
    for(float sr:{44100.f,48000.f,88200.f,96000.f}){
        for(unsigned i=0;i<frames;++i){l[i]=.33f*std::sin(float(i)*.017f)+.21f*std::cos(float(i)*.71f);r[i]=.25f*std::sin(float(i)*.019f)-.15f*std::cos(float(i)*.62f);}
        for(float listen:{0.f,.2f,.4f,1.f})for(float low:{.1f,.9f})for(float high:{.1f,.9f})for(unsigned block:{1u,63u,512u,8192u}){
            batch5_dsp::MultiBand old(sr);rack_multiband_dsp::MultiBand fixed(sr);MultiBandOracle reference(sr);
            auto configure=[&](auto& d){d.setParameter(0,listen);d.setParameter(3,low);d.setParameter(5,high);};
            configure(old);configure(fixed);configure(reference);
            render(reference,l,r,x,y,block);render(fixed,l,r,a,b,block);render(old,l,r,u,v,block);
            check(a==x&&b==y);++bandCases;
            if(listen==.2f||listen==.4f){check(a==u&&b==v);++bandUnchanged;}
            else{check(a!=u||b!=v);++bandNeg;}
            for(unsigned i=0;i<frames;++i){check(std::isfinite(a[i])&&std::isfinite(b[i]));bandError=std::max({bandError,std::abs(double(a[i])-u[i]),std::abs(double(b[i])-v[i])});}
        }
        // Low-only monitor: H Comp must not change its output; L Comp must.
        rack_multiband_dsp::MultiBand lowA(sr),lowB(sr),lowC(sr);
        for(auto* d:{&lowA,&lowB,&lowC})d->setParameter(0,0.f);
        lowA.setParameter(5,.1f);lowB.setParameter(5,.9f);lowC.setParameter(5,.1f);lowC.setParameter(3,.9f);
        render(lowA,l,r,a,b,63);render(lowB,l,r,x,y,63);render(lowC,l,r,u,v,63);
        check(a==x&&b==y&&(a!=u||b!=v));
        for(float initial:{0.f,.25f,.5f,.95f})for(float speed:{0.f,.5f,1.f}){
            extra_dsp::RoundPan reference(sr);reference.setParameter(0,initial);reference.setParameter(1,speed);
            render(reference,l,r,x,y,1);
            for(unsigned block:{1u,63u,512u,8192u}){
                extra_dsp::RoundPan old(sr);rack_roundpan_dsp::RoundPan fixed(sr);
                for(auto* d:{static_cast<extra_dsp::RoundPan*>(&fixed),&old}){d->setParameter(0,initial);d->setParameter(1,speed);}
                render(fixed,l,r,a,b,block);render(old,l,r,u,v,block);
                check(a==x&&b==y);++panCases;
                if(u!=x||v!=y)++panNeg;
                for(unsigned i=0;i<frames;++i){check(std::isfinite(a[i])&&std::isfinite(b[i]));panError=std::max({panError,std::abs(double(a[i])-u[i]),std::abs(double(b[i])-v[i])});}
            }
        }
    }
    check(bandCases==256&&bandNeg==128&&bandUnchanged==128&&panCases==192&&panNeg>0);
    std::printf("MultiBand %u exact, %u historical negative, %u unchanged mid/high, max error %.9g FS; RoundPan %u exact, %u historical negative, max error %.9g FS\n",bandCases,bandNeg,bandUnchanged,bandError,panCases,panNeg,panError);
}
