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
        if(!finite() || !std::isfinite(mod) || !std::isfinite(fdel) || !std::isfinite(dphi) || mod<0.f || fdel<0.f || fdel>4410.f) {fault=true;return;}
        const float* in1=inputs[0];const float* in2=inputs[1];
        float* out1=outputs[0];float* out2=outputs[1];
        float ph=phi;int bp=bufpos;
        // Preserve the inherited 4410 write endpoint and 4410 read modulus.
        if(mod>0.f) {
            while(--sampleFrames>=0) {
                const float a=*in1++ + *in2++;
                if(!std::isfinite(a)){fault=true;return;}
                const auto offset=fdel+fabs(mod*sin(ph));
                if(!std::isfinite(offset)||offset<0||offset>4410){fault=true;return;}
                buffer[bp]=a;
                const float b=buffer[(bp+int(offset))%4410];
                const float c=(a*fli)-(b*fld),d=(a*fri)-(b*frd);
                bp=bp-1;if(bp<0)bp=4410;
                ph=ph+dphi;
                *out1++=c;*out2++=d;
            }
        } else {
            const int offset=int(fdel);
            while(--sampleFrames>=0) {
                const float a=*in1++ + *in2++;
                if(!std::isfinite(a)){fault=true;return;}
                buffer[bp]=a;
                const float b=buffer[(bp+offset)%4410];
                const float c=(a*fli)-(b*fld),d=(a*fri)-(b*frd);
                bp=bp-1;if(bp<0)bp=4410;
                *out1++=c;*out2++=d;
            }
        }
        bufpos=bp;phi=(float)fmod(ph,6.2831853f);
        if(!std::isfinite(phi))fault=true;
    }
};
}
