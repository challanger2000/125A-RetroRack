#pragma once
#include "Backend.hpp"
#include "RackStream.hpp"
#include "AutomationLanes.hpp"
#include <stdexcept>
namespace retrorack {
// No host/GUI dependency. One serialized control owner, one audio owner;
// replacement/destruction only while audio is quiescent. Backend outlives runtime.
class HostRuntime final {
    Backend& backend_;
    int rate_;
    RackCore rack_;
    RackSession session_{rack_,true};
    HostLaneBus* hostBus_{};
    RackStream stream_;
    QuantumStream dry_;
    float bypassWet_=1;
    bool quantumBypassed_=false;
    bool saveRollback_=false,saveDeferred_=false; // serialized control owner only
    auto catalog() noexcept {return [this](const ModuleState& m){return backend_.validates(m);};}
    // A live-accepted value can be rejected by the direct construction route.
    // First keep the original exact construction path. Only on failure, try a
    // fresh default instance plus checked setters; never modify a published DSP.
    std::shared_ptr<RackModule> createConfigured(const ModuleState& m){
        if(!backend_.validates(m))throw std::runtime_error("invalid module state");
        try{auto direct=backend_.create(m,rate_);if(direct&&direct->id()==m.id&&!direct->failed()&&!direct->incarnation())return direct;}catch(...){}
        auto base=backend_.find(m)->defaults();base.id=m.id;base.bypass=m.bypass;base.collapsed=m.collapsed;
        if(base.parameters==m.parameters)throw std::runtime_error("default construction rejected");
        auto fallback=backend_.create(base,rate_);
        if(!fallback||fallback->id()!=m.id||fallback->failed()||fallback->incarnation())throw std::runtime_error("fallback construction rejected");
        for(std::size_t k=0;k<m.parameters.size();++k)if(m.parameters[k]!=base.parameters[k]&&!fallback->setParameter(m.parameters[k].key,m.parameters[k].value))throw std::runtime_error("fallback parameter rejected");
        if(fallback->failed())throw std::runtime_error("fallback module failed");
        return fallback;
    }
    auto factory() noexcept {return [this](const ModuleState& m){return createConfigured(m);};}
    // Capture pending host writes before reading the audio value mailbox.
    // Once acknowledged, an event's actual value has already been published.
    void overlayHostPending(RackState& state,const HostLaneBus::Batch& pending) noexcept {
        for(std::size_t i=0;i<pending.count;++i){
            const auto& e=pending.events[i];const auto& t=e.target;
            auto current=session_.automationTarget(t.id,t.key,true);
            if(!current||current->epoch!=t.epoch||current->incarnation!=t.incarnation)continue;
            for(auto& m:state.modules)if(m.id==t.id){
                for(auto& param:m.parameters)if(param.key==t.key){param.value=e.value;break;}
                break;
            }
        }
    }
public:
    using Result=RackSession::Result;
    explicit HostRuntime(Backend& backend,int rate,HostLaneBus* bus=nullptr):backend_(backend),rate_(rate),rack_(bus),hostBus_(bus),stream_(rack_,bus){if(!backend_.supportsRate(rate))throw std::invalid_argument("unsupported sample rate");}
    void collect() noexcept {rack_.collect();}
    void rollbackPrepared()noexcept{session_.rollbackPrepared();}
    // Structural/control snapshot for binding refresh, independent of host
    // write contention. Existing bindings retain their authoritative bus values.
    bool bindingSnapshot(RackState& state) noexcept {return session_.snapshot(state);}
    // Do not seed an automation lane from an optimistic UI request. It can
    // still be rejected by the original effect. The control owner serializes
    // requests and assignments; a confirmed value cannot be invalidated by
    // an older pending request after this comparison succeeds.
    bool bindingSnapshotFor(const LaneIdentity& identity,RackState& state) noexcept {
        RackState requested,confirmed;
        if(!session_.snapshot(requested,&confirmed))return false;
        for(std::size_t i=0;i<requested.modules.size();++i){
            if(!AutomationLanes::matches(identity,requested.modules[i]))continue;
            const auto& wanted=requested.modules[i].parameters;
            const auto& actual=confirmed.modules[i].parameters;
            for(std::size_t k=0;k<wanted.size();++k)if(wanted[k].key==identity.key){
                if(wanted[k]!=actual[k])return false;
                state=std::move(confirmed);return true;
            }
        }
        return false;
    }
    bool snapshot(RackState& state) noexcept {
        HostLaneBus::Batch pending{};if(hostBus_&&!hostBus_->captureDesired(pending))return false;
        if(!session_.snapshot(state))return false;
        overlayHostPending(state,pending);
        if(hostBus_&&pending.graph.epoch==rack_.automationEpoch())state.masterWet=pending.globals.master;
        return true;
    }
    bool save(std::vector<std::uint8_t>& bytes,std::optional<float> master={},HostLaneBus::Globals* globals=nullptr) noexcept {
        // Pending requests are validated on disposable, unpublished instances.
        // On rejection retain the last acknowledged values, not an unrestorable patch.
        try{
            HostLaneBus::Batch pending{};if(hostBus_&&!hostBus_->captureDesired(pending))return false;
            RackState state,confirmed;if(!session_.snapshot(state,&confirmed))return false;
            overlayHostPending(state,pending);
            for(std::size_t i=0;i<state.modules.size();++i){
                auto& wanted=state.modules[i];const auto& prior=confirmed.modules[i];
                if(wanted.parameters==prior.parameters)continue;
                // If the baseline itself cannot be constructed, there is no
                // evidence that the pending value is invalid. Retain the requested
                // bytes for retry rather than silently saving a different patch.
                std::shared_ptr<RackModule> probe;
                try{probe=createConfigured(prior);}catch(...){saveDeferred_=true;continue;}
                bool valid=true;
                try{
                    if(valid)for(std::size_t k=0;k<wanted.parameters.size();++k)if(wanted.parameters[k]!=prior.parameters[k]&&!probe->setParameter(wanted.parameters[k].key,wanted.parameters[k].value)){valid=false;break;}
                    if(valid){auto recreated=createConfigured(wanted);valid=recreated&&recreated->id()==wanted.id;}
                }catch(...){valid=false;}
                if(!valid){wanted.parameters=prior.parameters;saveRollback_=true;}
            }
            if(globals&&hostBus_)state.masterWet=pending.globals.master;
            else if(master)state.masterWet=*master;
            if(!RackStateCodec::encode(state,catalog(),bytes))return false;
            if(globals&&hostBus_)*globals=pending.globals;
            return true;
        }catch(...){return false;}
    }
    Result restore(std::span<const std::uint8_t> bytes) noexcept {collect();return session_.restore(bytes,catalog(),factory());}
    Result append(std::size_t index) noexcept {collect();if(index>=backend_.effects().size())return Result::invalid;try{const auto& effect=backend_.effects()[index];auto module=effect.defaults();module.presetOrigin=effect.matchingPreset(module);return session_.append(std::move(module),catalog(),factory());}catch(...){return Result::factoryFailed;}}
    Result remove(std::uint64_t id) noexcept {collect();return session_.remove(id);}
    Result reorder(std::uint64_t id,std::size_t row) noexcept {collect();return session_.reorder(id,row);}
    Result bypass(std::uint64_t id,bool value) noexcept {collect();return session_.setBypass(id,value);}
    Result collapse(std::uint64_t id,bool value) noexcept {return session_.setCollapsed(id,value);}
    Result master(float value) noexcept {collect();return session_.setMasterWet(value);}
    Result parameter(std::uint64_t id,std::uint32_t key,float value) noexcept {return session_.requestParameter(id,key,value,catalog());}
    Result trigger(std::uint64_t id,std::uint32_t key) noexcept {return session_.requestTrigger(id,key,[this](const ModuleState& m,std::uint32_t k){const auto* e=backend_.find(m);if(!e)return false;for(const auto& p:e->parameters)if(p.domain.key==k)return p.domain.kind==ParameterKind::trigger;return false;});}
    struct AutomationBinding {
        AutomationTarget target;
        ParameterDomain domain;
        std::optional<AutomationPoint> point(double normalized) const noexcept {
            auto value=domain.fromNormalized(normalized);
            if(!value)return {};
            return AutomationPoint{target,*value};
        }
    };
    // Control owner only. Identity and original domain travel together; the
    // audio owner receives only the resulting bounded, allocation-free events.
    std::optional<AutomationBinding> resolveAutomation(std::uint64_t id,std::uint32_t key,bool includeFailed=false) noexcept {
        auto target=session_.automationTarget(id,key,includeFailed);if(!target)return {};
        for(const auto& m:session_.state().modules)if(m.id==id){
            const auto* e=backend_.find(m);if(!e)return {};
            for(const auto& p:e->parameters)if(p.domain.key==key&&p.domain.valid()&&p.domain.kind!=ParameterKind::trigger)
                return AutomationBinding{*target,p.domain};
        }
        return {};
    }
    // Re-resolve a persisted host lane only when its exact resource identity
    // is still present. A numeric module ID alone is insufficient on recall.
    std::optional<AutomationBinding> resolveAutomation(const LaneIdentity& id,bool includeFailed=false) noexcept {
        if(!AutomationLanes::present(id,session_.state()))return {};
        return resolveAutomation(id.moduleId,id.key,includeFailed);
    }
    // Control owner only. Seeds use the exact saved/native value and are not
    // replayed through normalization. New incarnations invalidate old writes.
    bool syncAutomationBindings(const AutomationLanes& lanes,const RackState& state,bool preserveRecoveryWrites=false,bool preserveAcrossEpoch=false,std::optional<HostLaneBus::Globals> resetGlobals={}) noexcept {
        if(!hostBus_)return false;
        const auto fail=[this]()noexcept{session_.rollbackPrepared();return false;};
        if(!lanes.valid(state))return fail();
        HostLaneBus::Bindings bindings{};
        for(std::size_t i=0;i<lanes.lanes().size();++i){
            const auto& lane=lanes.lanes()[i];
            if(lane.status!=AutomationLanes::Status::active)continue;
            auto route=resolveAutomation(lane.identity,true);
            if(!route)return fail();
            for(const auto& m:state.modules)if(AutomationLanes::matches(lane.identity,m)){
                for(const auto& value:m.parameters)if(value.key==lane.identity.key){
                    auto seed=route->domain.toNormalized(value.value);if(!seed)return fail();
                    const auto& t=route->target;
                    bindings[i]=HostLaneBus::Binding{{t.epoch,t.moduleId,t.incarnation,t.key},route->domain,static_cast<float>(*seed),value.value};
                    break;
                }
                break;
            }
            if(!bindings[i])return fail();
        }
        if(!hostBus_->publish(bindings,preserveRecoveryWrites,preserveAcrossEpoch,resetGlobals,rack_.preparedStamp()))return fail();
        rack_.markPublished();session_.markPublished();return true;
    }
    // Audio owner only, no control lock. Caller must check rejection and obtain
    // a fresh binding after graph replacement. No queue survives runtime rebuild.
    bool queueAutomation(std::span<const AutomationPoint> points) noexcept {return stream_.queueAutomation(points);}
    ControlReport takeAutomationReport() noexcept {return stream_.takeAutomationReport();}
    bool consumeTriggerFailure() noexcept {return session_.consumeTriggerFailure();}
    bool consumeParameterFailure() noexcept {return session_.consumeParameterFailure();}
    bool consumeSaveDeferred() noexcept {return std::exchange(saveDeferred_,false);}
    bool consumeSaveRollback() noexcept {return std::exchange(saveRollback_,false);}
    bool hasRenderFailure()const noexcept {return session_.hasRenderFailure();}
    Result recoverFailures() noexcept {collect();return session_.recoverFailed(catalog(),factory(),[this](RackState& state){
        HostLaneBus::Batch desired{};if(hostBus_&&!hostBus_->captureDesired(desired))return false;
        overlayHostPending(state,desired);return true;
    });}
    Result preset(std::uint64_t id,std::size_t presetIndex) noexcept {
        collect();try{for(const auto& m:session_.state().modules)if(m.id==id){const auto* e=backend_.find(m);if(!e||presetIndex>=e->presets.size())return Result::invalid;return session_.replaceParameters(id,e->presets[presetIndex].values,catalog(),factory(),static_cast<std::uint32_t>(presetIndex+1));}return Result::invalid;}catch(...){return Result::factoryFailed;}
    }
    // Read the accepted model, not the last painted GUI row: consecutive
    // arrow clicks before the next timer tick must advance independently.
    Result stepPreset(std::uint64_t id,int direction) noexcept {
        if(direction!=-1&&direction!=1)return Result::invalid;
        RackState current;if(!snapshot(current))return Result::busy;
        for(const auto& m:current.modules)if(m.id==id){
            const auto* e=backend_.find(m);if(!e||e->presets.empty())return Result::invalid;
            const auto n=e->presets.size();const auto origin=e->displayedPreset(m);
            const auto index=!origin?(direction>0?std::size_t{0}:n-1):direction>0?static_cast<std::size_t>(origin)%n:(static_cast<std::size_t>(origin)+n-2)%n;
            return preset(id,index);
        }
        return Result::invalid;
    }
    // Host lifecycle has excluded concurrent audio calls. Reset the adapter
    // and mix timeline, not persistent parameter values or opaque DSP instances.
    void resetAudioTimeline()noexcept {stream_.reset();dry_.reset();bypassWet_=1.f;quantumBypassed_=false;}
    std::size_t remainingFrames()const noexcept{return stream_.remainingFrames();}
    // Host bypass retains identical adapter delay and keeps DSP warm. The
    // bypass ramp advances in sample time, independent of host partitioning.
    void process(float* left,float* right,std::size_t frames,std::optional<double> bpm={},bool bypassed=false,std::optional<float> master={},bool hostGlobals=false,const HostLaneBus::Batch* captured=nullptr) noexcept {
        if(!frames){stream_.process({},bpm,master);return;}
        if(!left||!right||left==right)return;
        QuantumStream::Block wet{},dry{};
        HostLaneBus::Batch boundary{};
        for(std::size_t offset=0;offset<frames;){
            const auto remaining=stream_.remainingFrames();
            const HostLaneBus::Batch* quantum=nullptr;
            if(remaining==QuantumStream::frames){
                quantumBypassed_=bypassed;
                if(hostGlobals&&hostBus_){
                    if(captured){boundary=*captured;captured=nullptr;}
                    else if(!hostBus_->capture(boundary))return; // simultaneous audio owners are unsupported
                    quantum=&boundary;
                    quantumBypassed_=bypassed||boundary.globals.bypass>=.5f;
                    master=boundary.globals.master;
                }
            }
            const float target=quantumBypassed_?0.f:1.f;
            const auto count=std::min(remaining,frames-offset);
            for(std::size_t i=0;i<count;++i){wet[2*i]=left[offset+i];wet[2*i+1]=right[offset+i];}
            dry=wet;
            if(hostGlobals&&hostBus_){
                stream_.process(std::span(wet).first(count*2),bpm,master,quantum,quantumBypassed_);
                for(std::size_t i=0;i<count;++i){left[offset+i]=wet[2*i];right[offset+i]=wet[2*i+1];}
                offset+=count;continue;
            }
            stream_.process(std::span(wet).first(count*2),bpm,master,quantum);
            dry_.process(std::span(dry).first(count*2),[](QuantumStream::Block&)noexcept{});
            for(std::size_t i=0;i<count;++i){
                if(bypassWet_<target)bypassWet_=std::min(target,bypassWet_+1.f/64);
                else if(bypassWet_>target)bypassWet_=std::max(target,bypassWet_-1.f/64);
                const auto mix=[this](float d,float w){return mixFinite(d,w,bypassWet_);};
                left[offset+i]=mix(dry[2*i],wet[2*i]);right[offset+i]=mix(dry[2*i+1],wet[2*i+1]);
            }offset+=count;
        }
    }
    // Real host path: one observation for globals and all lane values at
    // each input quantum, never a master/bypass sample per host callback.
    void processHost(float* left,float* right,std::size_t frames,std::optional<double> bpm={},bool forceBypass=false,const HostLaneBus::Batch* captured=nullptr) noexcept {
        process(left,right,frames,bpm,forceBypass,{},true,captured);
    }
};
}
