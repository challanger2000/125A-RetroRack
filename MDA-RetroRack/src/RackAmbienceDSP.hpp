#pragma once
#include "../research/portable-pilot/Batch5DSP.hpp"
#include <algorithm>
#include <cmath>

namespace rack_ambience_dsp {
struct Ambience : batch5_dsp::Ambience {
    using Core=batch5_dsp::Ambience;
    using VstInt32=batch5_dsp::VstInt32;
    bool fault=false;
private:
    // Two preallocated original networks. Only a live Size change starts
    // a bounded 30 ms smoothstep crossfade. A moving target is coalesced.
    Core previous;
    const unsigned fadeLength;
    unsigned fadePosition{};
    float requested=.7f;
    bool rendered=false, fading=false;

    static bool valid(const Core& c) noexcept {
        return std::isfinite(c.fil)&&c.pos>=0&&c.pos<=1023&&
               std::isfinite(c.size)&&c.size>=.025f&&c.size<=2.69f;
    }
    // Same checked arithmetic and write order as the qualified fixed-size
    // kernel; no fractional taps or change to the original static response.
    static bool run(Core& c,const float* const* inputs,float* const* outputs,VstInt32 n) noexcept {
        if(!valid(c))return false;
        const float* in1=inputs[0];const float* in2=inputs[1];
        float* out1=outputs[0];float* out2=outputs[1];
        float f=c.fil,fb=c.fbak,dmp=c.damp,y=c.dry,w=c.wet;
        VstInt32 p=c.pos;
        if(c.rdy==0)c.suspend();
        VstInt32 d1=(p+VstInt32(107*c.size))&1023,d2=(p+VstInt32(142*c.size))&1023,
                 d3=(p+VstInt32(277*c.size))&1023,d4=(p+VstInt32(379*c.size))&1023;
        while(--n>=0){
            float a=*in1++,b=*in2++,r,t;
            f+=dmp*(w*(a+b)-f);r=f;
            t=c.buf1[p];r-=fb*t;if(!std::isfinite(r))return false;c.buf1[d1]=r;r+=t;
            t=c.buf2[p];r-=fb*t;if(!std::isfinite(r))return false;c.buf2[d2]=r;r+=t;
            t=c.buf3[p];r-=fb*t;if(!std::isfinite(r))return false;c.buf3[d3]=r;r+=t;
            a=y*a+r-f;
            t=c.buf4[p];r-=fb*t;if(!std::isfinite(r))return false;c.buf4[d4]=r;r+=t;
            b=y*b+r-f;
            ++p&=1023;++d1&=1023;++d2&=1023;++d3&=1023;++d4&=1023;
            *out1++=a;*out2++=b;
        }
        c.pos=p;c.fil=f;return valid(c);
    }
public:
    explicit Ambience(float rate):Core(rate),previous(rate),
        fadeLength(std::max(2u,unsigned(std::clamp(rate,44100.f,96000.f)*.03f+.5f))) {}
    bool finite() const noexcept {return !fault&&valid(*this)&&(!fading||valid(previous))&&std::isfinite(requested);}
    void setParameter(VstInt32 index,float value) noexcept {
        if(index==0){
            if(!std::isfinite(value)||value<0.f||value>1.f){fault=true;return;}
            requested=value;
            if(!rendered)Core::setParameter(index,value);
            return;
        }
        Core::setParameter(index,value);
        if(fading)previous.setParameter(index,value);
    }
    void processReplacing(const float* const* inputs,float* const* outputs,VstInt32 n) noexcept {
        if(fault||n<=0)return;
        if(!finite()){fault=true;return;}
        VstInt32 offset=0;
        while(offset<n){
            if(rendered&&!fading&&requested!=fParam0){
                previous=static_cast<const Core&>(*this);
                Core::setParameter(0,requested);
                fadePosition=0;fading=true;
            }
            const float* in[]{inputs[0]+offset,inputs[1]+offset};
            float* out[]{outputs[0]+offset,outputs[1]+offset};
            if(!fading){
                fault=!run(*this,in,out,n-offset);
                rendered=true;return;
            }
            float a{},b{},x{},y{};
            float* oldOut[]{&a,&b};float* newOut[]{&x,&y};
            if(!run(previous,in,oldOut,1)||!run(*this,in,newOut,1)){fault=true;return;}
            const float t=float(fadePosition)/float(fadeLength-1);
            const float weight=t*t*(3.f-2.f*t);
            *out[0]=fadePosition==0?a:fadePosition+1==fadeLength?x:std::lerp(a,x,weight);
            *out[1]=fadePosition==0?b:fadePosition+1==fadeLength?y:std::lerp(b,y,weight);
            if(!std::isfinite(*out[0])||!std::isfinite(*out[1])){fault=true;return;}
            if(++fadePosition==fadeLength)fading=false;
            ++offset;rendered=true;
        }
    }
};
}
