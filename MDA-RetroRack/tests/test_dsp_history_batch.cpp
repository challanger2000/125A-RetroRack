#include "../src/RackMultiBandDSP.hpp"
#include "MultiBandOracle.hpp"
#include "TransientOracle.hpp"
#include "../research/portable-pilot/Pilot.hpp"
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <span>
#include <algorithm>
using Buffer=std::array<float,1024>;
static void check(bool v){if(!v)std::abort();}
struct OldMultiBand : rack_multiband_dsp::MultiBand {
    using rack_multiband_dsp::MultiBand::MultiBand;
    void processReplacing(const float* const* in,float* const* out,int n){
        rack_multiband_dsp::MultiBand::processReplacing(in,out,n);
        if(std::abs(fb1)<1.e-10)fb1=fb2=fb3=0.f;
    }
};
template<class D> void band(D& d,const Buffer& l,const Buffer& r,Buffer& a,Buffer& b,unsigned at,unsigned n){
    const float* in[]{l.data()+at,r.data()+at};float* out[]{a.data()+at,b.data()+at};d.processReplacing(in,out,int(n));
}
static void transient(mda_pilot::Kernel& d,const Buffer& l,const Buffer& r,Buffer& a,Buffer& b,unsigned at,unsigned n){
    check(d.process(std::span(l).subspan(at,n),std::span(r).subspan(at,n),std::span(a).subspan(at,n),std::span(b).subspan(at,n)));
}
int main(){
    unsigned mb=0,tr=0;double me=0,te=0;
    for(float sr:{44100.f,48000.f,88200.f,96000.f})for(unsigned block:{2u,64u,128u,512u}){
        for(float low:{0.f,.5f,1.f})for(float high:{0.f,.5f,1.f}){
            Buffer l{},r{},a{},b{},x{},y{},u{},v{};
            rack_multiband_dsp::MultiBand fixed(sr);OldMultiBand old(sr);MultiBandOracle ref(sr);
            auto setup=[&](auto& d){d.setParameter(1,low);d.setParameter(2,high);};setup(fixed);setup(old);setup(ref);
            l[block-2]=r[block-2]=.001f;
            float second=ref.fi2*(l[block-2]+r[block-2]),first=ref.fi1*second;
            l[block-1]=(-ref.fo1*first/ref.fi1-ref.fo2*second)/ref.fi2;
            band(ref,l,r,x,y,0,l.size());band(fixed,l,r,a,b,0,block);band(old,l,r,u,v,0,block);
            check(std::abs(fixed.fb1)<1.e-10 && std::abs(fixed.fb2)>1.e-8);
            check(old.fb2==0.f);band(fixed,l,r,a,b,block,l.size()-block);band(old,l,r,u,v,block,l.size()-block);
            check(a==x&&b==y&&(a!=u||b!=v));++mb;
            for(unsigned i=block;i<l.size();++i)me=std::max({me,std::abs(double(a[i])-u[i]),std::abs(double(b[i])-v[i])});
        }
        for(float attack:{.1f,.9f})for(float filter:{.1f,.9f}){
            Buffer l{},r{},a{},b{},x{},y{},u{},v{},h1{},h2{};
            mda_pilot::Kernel fixed(mda_pilot::Fx::Transient);
            check(fixed.prepare(sr)&&fixed.set(0,attack)&&fixed.set(3,filter));
            TransientOracle ref(sr);ref.setParameter(0,attack);ref.setParameter(3,filter);
            auto old=ref;old.magnitude=false;old.cleanup=true;auto historical=old;historical.cleanup=false;
            l[block-1]=.4f;r[block-1]=-.4f;
            for(unsigned i=block;i<l.size();++i)l[i]=r[i]=.3f;
            band(ref,l,r,x,y,0,l.size());transient(fixed,l,r,a,b,0,block);
            check(fixed.s[0]>0&&fixed.s[4]!=0&&fixed.s[5]!=0);
            band(old,l,r,u,v,0,block);check(old.env1==0&&old.fbuf1==0&&old.fbuf2==0);
            band(historical,l,r,h1,h2,0,l.size());
            transient(fixed,l,r,a,b,block,l.size()-block);band(old,l,r,u,v,block,l.size()-block);
            check(a==x&&b==y&&(h1!=u||h2!=v));++tr;
            for(unsigned i=block;i<l.size();++i)te=std::max({te,std::abs(double(h1[i])-u[i]),std::abs(double(h2[i])-v[i])});
        }
    }
    check(mb==144&&tr==64);std::printf("MultiBand %u exact and historical negatives, max %g FS; Transient %u exact and historical negatives, max %g FS\n",mb,me,tr,te);
}
