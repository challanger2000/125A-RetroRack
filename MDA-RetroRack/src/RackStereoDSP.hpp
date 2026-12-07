// Guarded adapter for pinned Batch3DSP.hpp Stereo (Paul Kellett, MIT).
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
        // dphi = 3.141 * 10^(-2 + 3*p) / rate, hence < .001 at supported
        // rates and normalized p. These bounds keep every phase finite.
        if(!finite() || sampleFrames<0 || !std::isfinite(mod) || !std::isfinite(fdel)
            || !std::isfinite(dphi) || mod<0.f || fdel<0.f || double(fdel)+double(mod)>4410.0
            || std::abs(phi)>6.2831853f || dphi<0.f || dphi>.001f) {fault=true;return;}
        // RackKernel supplies separate input/output buffers. Validate the
        // entire block before the original routine writes to its delay line.
        // O(frames), no allocation, no full delay-line scan.
        for(int i=0;i<sampleFrames;++i)
            if(!std::isfinite(inputs[0][i]+inputs[1][i])) {fault=true;return;}
        // Preserve the actual original delay expression and compiler rounding.
        // Split only at the first sample where the original scalar phase
        // would wrap. This removes host-block-dependent phase rounding.
        if(mod<=0.f || sampleFrames==0) {
            batch3_dsp::Stereo::processReplacing(inputs,outputs,sampleFrames);
        } else {
            int offset=0;
            while(offset<sampleFrames){
                float phase=phi;int n=0;
                do{phase=phase+dphi;++n;}while(n<sampleFrames-offset&&phase<6.2831853f);
                const float* in[]{inputs[0]+offset,inputs[1]+offset};
                float* out[]{outputs[0]+offset,outputs[1]+offset};
                batch3_dsp::Stereo::processReplacing(in,out,n);offset+=n;
            }
        }
        if(!std::isfinite(phi))fault=true;
    }
};
}
