#pragma once
#include "Plugin.hpp"
#include "ProjectStream.hpp"
// Included only by the generated, pinned JUCE VST3 wrapper translation unit,
// after the Steinberg interfaces are declared. No private DSP dependency.
namespace retrorack::plugin {
class Vst3BlockScope final {
    Processor* processor_;
public:
    Vst3BlockScope(Processor* p,int frames)noexcept:processor_(p){if(p)p->beginVst3Block(frames);}
    ~Vst3BlockScope(){if(processor_)processor_->discardVst3Block();}
    bool finish()noexcept{if(!processor_)return true;const bool ok=processor_->finishVst3Block();processor_=nullptr;return ok;}
    Vst3BlockScope(const Vst3BlockScope&)=delete;
    Vst3BlockScope& operator=(const Vst3BlockScope&)=delete;
};
inline bool acceptTimedQueue(Processor& processor,juce::AudioProcessorParameter& parameter,Steinberg::Vst::IParamValueQueue& queue)noexcept {
    return processor.registerVst3Queue(parameter.getParameterIndex(),{&queue,queue.getPointCount(),
        [](void* context,int index,int& offset,double& value)noexcept {
            Steinberg::int32 rawOffset=0;Steinberg::Vst::ParamValue rawValue=0;
            const auto ok=static_cast<Steinberg::Vst::IParamValueQueue*>(context)->getPoint(index,rawOffset,rawValue)==Steinberg::kResultTrue;
            offset=rawOffset;value=rawValue;return ok;
        }});
}
}
