#pragma once
#include "Backend.hpp"
#include "RackStream.hpp"
#include <stdexcept>
namespace retrorack {
// No host/GUI dependency. One serialized control owner, one audio owner;
// replacement/destruction only while audio is quiescent. Backend outlives runtime.
class HostRuntime final {
    Backend& backend_;
    int rate_;
    RackCore rack_;
    RackSession session_{rack_,true};
    RackStream stream_{rack_};
    QuantumStream dry_;
    float bypassWet_=1;
    bool saveRollback_=false; // serialized control owner only
    auto catalog() noexcept {return [this](const ModuleState& m){return backend_.validates(m);};}
    auto factory() noexcept {return [this](const ModuleState& m){return backend_.create(m,rate_);};}
public:
    using Result=RackSession::Result;
    explicit HostRuntime(Backend& backend,int rate):backend_(backend),rate_(rate){if(!backend_.supportsRate(rate))throw std::invalid_argument("unsupported sample rate");}
    void collect() noexcept {rack_.collect();}
    bool snapshot(RackState& state) noexcept {return session_.snapshot(state);}
    bool save(std::vector<std::uint8_t>& bytes,std::optional<float> master={}) noexcept {
        // Pending requests are validated on disposable, unpublished instances.
        // On rejection retain the last acknowledged values, not an unrestorable patch.
        try{
            RackState state,confirmed;if(!session_.snapshot(state,&confirmed))return false;
            for(std::size_t i=0;i<state.modules.size();++i){
                auto& wanted=state.modules[i];const auto& prior=confirmed.modules[i];
                if(wanted.parameters==prior.parameters)continue;
                bool valid=false;
                try{
                    auto probe=backend_.create(prior,rate_);valid=probe&&probe->id()==prior.id;
                    if(valid)for(std::size_t k=0;k<wanted.parameters.size();++k)if(wanted.parameters[k]!=prior.parameters[k]&&!probe->setParameter(wanted.parameters[k].key,wanted.parameters[k].value)){valid=false;break;}
                    if(valid){auto recreated=backend_.create(wanted,rate_);valid=recreated&&recreated->id()==wanted.id;}
                }catch(...){valid=false;}
                if(!valid){wanted.parameters=prior.parameters;saveRollback_=true;}
            }
            if(master)state.masterWet=*master;
            return RackStateCodec::encode(state,catalog(),bytes);
        }catch(...){return false;}
    }
    Result restore(std::span<const std::uint8_t> bytes) noexcept {collect();return session_.restore(bytes,catalog(),factory());}
    Result append(std::size_t index) noexcept {collect();if(index>=backend_.effects().size())return Result::invalid;try{return session_.append(backend_.effects()[index].defaults(),catalog(),factory());}catch(...){return Result::factoryFailed;}}
    Result remove(std::uint64_t id) noexcept {collect();return session_.remove(id);}
    Result reorder(std::uint64_t id,std::size_t row) noexcept {collect();return session_.reorder(id,row);}
    Result bypass(std::uint64_t id,bool value) noexcept {collect();return session_.setBypass(id,value);}
    Result collapse(std::uint64_t id,bool value) noexcept {return session_.setCollapsed(id,value);}
    Result master(float value) noexcept {collect();return session_.setMasterWet(value);}
    Result parameter(std::uint64_t id,std::uint32_t key,float value) noexcept {return session_.requestParameter(id,key,value,catalog());}
    Result trigger(std::uint64_t id,std::uint32_t key) noexcept {return session_.requestTrigger(id,key,[this](const ModuleState& m,std::uint32_t k){const auto* e=backend_.find(m);if(!e)return false;for(const auto& p:e->parameters)if(p.domain.key==k)return p.domain.kind==ParameterKind::trigger;return false;});}
    bool consumeTriggerFailure() noexcept {return session_.consumeTriggerFailure();}
    bool consumeParameterFailure() noexcept {return session_.consumeParameterFailure();}
    bool consumeSaveRollback() noexcept {return std::exchange(saveRollback_,false);}
    bool hasRenderFailure()const noexcept {return session_.hasRenderFailure();}
    Result recoverFailures() noexcept {collect();return session_.recoverFailed(catalog(),factory());}
    Result preset(std::uint64_t id,std::size_t presetIndex) noexcept {
        collect();try{for(const auto& m:session_.state().modules)if(m.id==id){const auto* e=backend_.find(m);if(!e||presetIndex>=e->presets.size())return Result::invalid;return session_.replaceParameters(id,e->presets[presetIndex].values,catalog(),factory());}return Result::invalid;}catch(...){return Result::factoryFailed;}
    }
    // Host bypass retains identical adapter delay and keeps DSP warm. The
    // bypass ramp advances in sample time, independent of host partitioning.
    void process(float* left,float* right,std::size_t frames,std::optional<double> bpm={},bool bypassed=false,std::optional<float> master={}) noexcept {
        if(!frames){stream_.process({},bpm,master);return;}
        if(!left||!right||left==right)return;
        const float target=bypassed?0.f:1.f;
        QuantumStream::Block wet{},dry{};
        for(std::size_t offset=0;offset<frames;){const auto count=std::min(QuantumStream::frames,frames-offset);
            for(std::size_t i=0;i<count;++i){wet[2*i]=left[offset+i];wet[2*i+1]=right[offset+i];}
            dry=wet;
            stream_.process(std::span(wet).first(count*2),bpm,master);
            dry_.process(std::span(dry).first(count*2),[](QuantumStream::Block&)noexcept{});
            for(std::size_t i=0;i<count;++i){
                if(bypassWet_<target)bypassWet_=std::min(target,bypassWet_+1.f/64);
                else if(bypassWet_>target)bypassWet_=std::max(target,bypassWet_-1.f/64);
                const auto mix=[this](float d,float w){return mixFinite(d,w,bypassWet_);};
                left[offset+i]=mix(dry[2*i],wet[2*i]);right[offset+i]=mix(dry[2*i+1],wet[2*i+1]);
            }offset+=count;
        }
    }
};
}
