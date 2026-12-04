// Derived from pinned Batch3DSP.hpp Stereo (Paul Kellett, MIT).
#pragma once
#include "../research/portable-pilot/Batch3DSP.hpp"
#include <cmath>
namespace rack_stereo_dsp {
struct Stereo : batch3_dsp::Stereo {
    using batch3_dsp::Stereo::Stereo;
    bool fault=false;
    bool finite() const noexcept {
        return !fault && std::isfinite(phi) && bufpos>=0 && bufpos<=4410;
    }
    void processReplacing(const float* const* inputs,float* const* outputs,int sampleFrames) {
        if(!finite() || !std::isfinite(mod) || !std::isfinite(fdel) || !std::isfinite(dphi) || mod<0.f || fdel<0.f || double(fdel)+double(mod)>4410.0) {fault=true;return;}
        const float* in1=inputs[0];const float* in2=inputs[1];
        float* out1=outputs[0];float* out2=outputs[1];
        float ph=phi;int bp=bufpos;
        const float li=fli,ld=fld,ri=fri,rd=frd,del=fdel,dph=dphi,mo=mod;
        // Preserve the inherited 4410 write endpoint and 4410 read modulus.
        if(mo>0.f) {
            while(--sampleFrames>=0) {
                const float a=*in1++ + *in2++;
                if(!std::isfinite(a)){fault=true;return;}
                // Delay and modulation have a checked finite upper bound.
                // Preserve the original conversion expression: storing its
                // result in a float first can round across an integer boundary.
                if(!std::isfinite(ph)){fault=true;return;}
                buffer[bp]=a;
                const float b=buffer[(bp+(int)(del+fabs(mo*sin(ph))))%4410];
                const float c=(a*li)-(b*ld),d=(a*ri)-(b*rd);
                bp=bp-1;if(bp<0)bp=4410;
                ph=ph+dph;
                *out1++=c;*out2++=d;
            }
        } else {
            const int offset=int(del);
            while(--sampleFrames>=0) {
                const float a=*in1++ + *in2++;
                if(!std::isfinite(a)){fault=true;return;}
                buffer[bp]=a;
                const float b=buffer[(bp+offset)%4410];
                const float c=(a*li)-(b*ld),d=(a*ri)-(b*rd);
                bp=bp-1;if(bp<0)bp=4410;
                *out1++=c;*out2++=d;
            }
        }
        bufpos=bp;phi=(float)fmod(ph,6.2831853f);
        if(!std::isfinite(phi))fault=true;
    }
};
}
