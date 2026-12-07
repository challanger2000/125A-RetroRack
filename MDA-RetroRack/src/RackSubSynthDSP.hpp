// Copyright (c) 2008 Paul Kellett; MIT, see LICENSE-mda.txt.
#pragma once
#include "../research/portable-pilot/Batch3DSP.hpp"
namespace rack_subsynth_dsp {
struct SubSynth : batch3_dsp::SubSynth {
    using batch3_dsp::SubSynth::SubSynth;
    using VstInt32=batch3_dsp::VstInt32;
    void setParameter(VstInt32 which,float value) {
        const auto oldType=typ;
        const float divider=dvd,phase=phs,oscillator=osc;
        batch3_dsp::SubSynth::setParameter(which,value);
        if(typ==oldType){dvd=divider;phs=phase;osc=oscillator;}
    }
};
}
