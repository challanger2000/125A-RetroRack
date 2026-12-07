// Portable research kernels derived from mda VST plug-ins (MIT).
// Copyright (c) 2008 Paul Kellett. See LICENSE-mda.txt.
// Original source mirror pin: 66d0536c142af567bb2fe4f547aa61379faaca00.
#pragma once
#include <array>
#include <cmath>
#include <cstddef>
#include <span>
#include <algorithm>
namespace mda_pilot {
enum class Fx { Overdrive, RingMod, Envelope, Transient, Image, Limiter };
struct Kernel {
    Fx fx;
    std::array<float,6> p{};
    std::array<float,8> c{},s{};
    float rate=44100;
    explicit Kernel(Fx type):fx(type) { defaults(); }
    void defaults() noexcept {
        switch(fx){
        case Fx::Overdrive:p={0,0,.5f,0,0,0};break;
        case Fx::RingMod:p={.0625f,0,0,0,0,0};break;
        case Fx::Envelope:p={0,.25f,.40f,.50f,0,0};break;
        case Fx::Transient:p={.5f,.5f,.5f,.49f,.35f,.35f};break;
        case Fx::Image:p={.6f,.75f,.5f,.75f,.5f,.5f};break;
        case Fx::Limiter:p={.60f,.60f,.50f,.15f,.40f,0};break;
        }
        update();reset();
        // Original Limiter constructor uses a slightly different attack coefficient from the setter.
        if(fx==Fx::Limiter)c[2]=float(std::pow(10.0,-0.01-2.0*p[3]));
    }
    std::size_t count() const noexcept {switch(fx){case Fx::Overdrive:case Fx::RingMod:return 3;case Fx::Envelope:return 4;case Fx::Transient:case Fx::Image:return 6;case Fx::Limiter:return 5;}return 0;}
    bool prepare(float sr) noexcept {if(!std::isfinite(sr)||sr<44100||sr>96000)return false;rate=sr;if(fx==Fx::RingMod)update();reset();return true;}
    void reset() noexcept {s.fill(0);if(fx==Fx::Limiter)s[0]=1.f;}
    bool set(std::size_t index,float val) noexcept {if(index>=p.size()||index>=count()||!std::isfinite(val)||val<0||val>1)return false;p[index]=val;update();return true;}
    void update() noexcept {
        switch(fx){
        case Fx::Overdrive:
            c[0]=float(std::pow(10.0,-1.6*p[1]));c[1]=float(std::pow(10.0f,2.0f*p[2]-1.0f));break;
        case Fx::RingMod:
            c[0]=float(6.2831853f*100.0*(p[1]+160.0*p[0])/rate);c[1]=.95f*p[2];break;
        case Fx::Envelope:
            c[0]=float(int(p[0]*2.9));c[1]=float(std::pow(10.f,-.002f-4.f*p[1]));c[2]=1.f-float(std::pow(10.f,-2.f-3.f*p[2]));c[3]=float(std::pow(10.f,2.f*p[3]-1.f));c[3]*=c[0]!=0?.5f:2.f;break;
        case Fx::Transient:
            c[0]=float(std::pow(10.0,2.0*p[2]-1.0));
            if(p[3]>.5){c[1]=.8f-1.6f*p[3];c[2]=1.f+c[1];c[3]=1.f;}else{c[1]=.1f+1.8f*p[3];c[2]=1.f-c[1];c[3]=0;}
            if(p[0]>.5){c[4]=float(std::pow(10.0,-1.5));c[5]=float(std::pow(10.0,1.0-5.0*p[0]));}else{c[4]=float(std::pow(10.0,-4.0+5.0*p[0]));c[5]=float(std::pow(10.0,-1.5));}
            c[6]=1.f-float(std::pow(10.0,-2.0-4.0*p[4]));c[7]=float(std::pow(10.0,-4.0*p[5]));
            // Release pair uses the original coefficient arithmetic.
            release3=1.f-float(std::pow(10.0,p[1]>.5?-4.5:-3.15-2.7*p[1]));
            release4=1.f-float(std::pow(10.0,p[1]>.5?-5.85+2.7*p[1]:-4.5));break;
        case Fx::Image:{
            float w=4.f*p[1]-2.f,k=2.f*p[2],d=4.f*p[3]-2.f,b=2.f*p[4],g=float(std::pow(10.0,2.0*p[5]-1.0));
            switch(int(p[0]*3.9)){
                case 0:c[2]=g*d*(2.f-b);c[0]=g*w*(2.f-k);c[3]=g*d*b;c[1]=-g*w*k;break;
                case 1:c[0]=g*d*(2.f-b);c[2]=g*w*(2.f-k);c[1]=g*d*b;c[3]=-g*w*k;break;
                case 2:g*=.5f;c[0]=g*(d*(2.f-b)+w*(2.f-k));c[2]=g*(d*(2.f-b)-w*(2.f-k));c[1]=g*(d*b-w*k);c[3]=g*(d*b+w*k);break;
                case 3:g*=.5f;c[0]=g*(2.f-b)*(2.f-k);c[2]=g*(2.f-b)*k;c[1]=-g*b*(2.f-k);c[3]=g*b*k;break;
            }break;}
        case Fx::Limiter:
            c[0]=float(std::pow(10.0,p[4]>.5?1.0-2.0*p[0]:2.0*p[0]-2.0));
            c[1]=float(std::pow(10.0,2.0*p[1]-1.0));c[2]=float(std::pow(10.0,-2.0*p[3]));c[3]=float(std::pow(10.0,-2.0-3.0*p[2]));break;
        }
    }
    float release3=0,release4=0;
    // Research interface: valid finite PCM only, nonoverlapping channel spans
    // (in-place per channel supported). Block-end denormal policy retained.
    bool process(std::span<const float> l,std::span<const float> r,std::span<float> ol,std::span<float> or_) noexcept {
        if(l.size()!=r.size()||l.size()!=ol.size()||l.size()!=or_.size())return false;
        if(l.empty())return true;
        if(fx==Fx::Envelope&&s[1]>(1.f-c[2]))s[1]=1.f-c[2];
        for(std::size_t i=0;i<l.size();++i){
            float a=l[i],b=r[i],x=0,y=0;
            switch(fx){
            case Fx::Overdrive:{float aa=a>0.f?float(std::sqrt(a)):-float(std::sqrt(-a)),bb=b>0.f?float(std::sqrt(b)):-float(std::sqrt(-b));s[0]=s[0]+c[0]*(p[0]*(aa-a)+a-s[0]);s[1]=s[1]+c[0]*(p[0]*(bb-b)+b-s[1]);x=s[0]*c[1];y=s[1]*c[1];break;}
            case Fx::RingMod:{float g=float(std::sin(s[0]));s[0]=float(std::fmod(s[0]+c[0],6.2831853f));s[1]=(c[1]*s[1]+a)*g;s[2]=(c[1]*s[2]+b)*g;x=s[1];y=s[2];break;}
            case Fx::Envelope:{int mode=int(c[0]);float signal=mode?a+b:b;float v=signal<0.f?-signal:signal;if(v>s[0]){s[0]+=c[1]*(v-s[0]);s[1]=1.f-c[2];}else{s[0]*=c[2]+s[1];s[1]*=.9999f;}if(mode){x=c[3]*signal;if(mode==2){if(s[0]<.01f)x*=100;else x/=s[0];}y=.5f*s[0];}else{x=c[3]*a*s[0];y=x;}break;}
            case Fx::Transient:{s[4]=c[2]*s[4]+c[1]*a;s[5]=c[2]*s[5]+c[1]*b;float e=s[4]+c[3]*a,f=s[5]+c[3]*b,j=std::fabs(a)+std::fabs(b);s[0]=j>s[0]?s[0]+c[4]*(j-s[0]):s[0]*c[6];s[1]=j>s[1]?s[1]+c[5]*(j-s[1]):s[1]*c[6];s[2]=j>s[2]?s[2]+c[7]*(j-s[2]):s[2]*release3;s[3]=j>s[3]?s[3]+c[7]*(j-s[3]):s[3]*release4;float g=s[0]-s[1]+s[2]-s[3];x=c[0]*(a+e*g);y=c[0]*(b+f*g);break;}
            case Fx::Image:y=c[3]*b+c[1]*a;x=c[0]*a+c[2]*b;break;
            case Fx::Limiter:{float g=s[0],lev;
                const float detector=std::fabs(a)+std::fabs(b);
                if(p[4]>.5){lev=float(1.0/(1.0+c[0]*detector));if(g>lev)g=g-c[2]*(g-lev);else g=g+c[3]*(lev-g);}
                else{lev=float(.5*g*detector);if(lev>c[0])g=g-c[2]*(lev-c[0]);else g=g+float(c[3]*(1.0-g));}
                // A finite attenuation gain cannot reverse polarity after overload.
                if(g<0.f&&std::isfinite(g))g=0.f;
                s[0]=g;x=a*c[1]*g;y=b*c[1]*g;break;}
            }
            ol[i]=x;or_[i]=y;
        }
        if(fx==Fx::Overdrive||fx==Fx::Envelope){for(int i=0;i<2;++i)if(std::fabs(s[i])<=1.e-10)s[i]=0;}
        // The mono detector can be zero while stereo filter states are live.
        return true;
    }
};
}
