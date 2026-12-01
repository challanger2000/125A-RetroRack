#pragma once
#include "RackCore.hpp"
#include "RackState.hpp"
#include <type_traits>

namespace retrorack {
// Single serialized non-RT owner. Factory must create a NEW module configured
// with all saved values before returning; never edit a published DSP instance.
// Accepted topology plus latest completed audio-side parameter batch; no DSP history.
class RackSession final {
    using Instances = std::vector<std::shared_ptr<RackModule>>;
public:
    enum class Result { accepted, invalid, busy, factoryFailed };
    explicit RackSession(RackCore& core,bool coalescePending=false) noexcept : core_(core),coalescePending_(coalescePending) {}
    RackSession(const RackSession&) = delete;
    RackSession& operator=(const RackSession&) = delete;
    // Structural configuration only. For current values use snapshot/save.
    const RackState& state() const noexcept { return state_; }
    std::uint64_t generation() const noexcept { return generation_; }
    bool active() const noexcept { return core_.activated() == generation_; }
    // Serialized control only: route publication commits the prepared model.
    // Until that point retain the exact former instances, not reconstructed DSP.
    void markPublished()noexcept{previous_.reset();}
    void rollbackPrepared()noexcept{
        if(!previous_)return;
        state_=std::move(previous_->state);instances_=std::move(previous_->instances);generation_=previous_->generation;discardedRecoveryTrigger_=previous_->discardedRecoveryTrigger;
        previous_.reset();core_.discardPrepared();
    }
    // Serialized control owner only. Resolve against the accepted model, not a row.
    std::optional<AutomationTarget> automationTarget(std::uint64_t id, std::uint32_t key,bool includeFailed=false) const noexcept {
        const auto i = index(id);
        if (i == state_.modules.size() || (!includeFailed&&instances_[i]->failed()) || !core_.automationEpoch()) return {};
        for (const auto& p : state_.modules[i].parameters)
            if (p.key == key) return AutomationTarget{core_.automationEpoch(), id, instances_[i]->incarnation(), key};
        return {};
    }

    template<class Catalog, class Factory>
    Result restore(std::span<const std::uint8_t> bytes, const Catalog& catalog, Factory&& factory) noexcept {
        RackState candidate;
        if (!RackStateCodec::decode(bytes, catalog, candidate)||candidate.modules.size()>RackCore::maxModules) return Result::invalid;
        try {
            Instances instances;
            instances.reserve(candidate.modules.size());
            for (const auto& module : candidate.modules) {
                auto instance = factory(module);
                if (!instance || instance->id() != module.id) return Result::factoryFailed;
                for (const auto& old : instances_) if (old.get() == instance.get()) return Result::factoryFailed;
                if (!init(*instance,module)) return Result::factoryFailed;
                instances.push_back(std::move(instance));
            }
            return publish(std::move(candidate), std::move(instances));
        } catch (...) { return Result::factoryFailed; }
    }
    // Commands use stable identity, not visual row. target is the final row index.
    template<class Catalog, class Factory>
    Result append(ModuleState module, const Catalog& catalog, Factory&& factory) noexcept {
        try {
            if (state_.modules.size() >= RackCore::maxModules || state_.nextId == UINT64_MAX) return Result::invalid;
            auto candidate = state_;
            auto instances = instances_;
            module.id = candidate.nextId++;
            candidate.modules.push_back(std::move(module));
            if (!RackStateCodec::valid(candidate, catalog)) return Result::invalid;
            auto instance = factory(candidate.modules.back());
            if (!instance || instance->id() != candidate.modules.back().id) return Result::factoryFailed;
            if (!init(*instance,candidate.modules.back())) return Result::factoryFailed;
            instances.push_back(std::move(instance));
            return publish(std::move(candidate), std::move(instances));
        } catch (...) { return Result::factoryFailed; }
    }
    Result reorder(std::uint64_t id, std::size_t target) noexcept {
        const auto from = index(id);
        if (from == state_.modules.size() || target >= state_.modules.size()) return Result::invalid;
        if (from == target) return Result::accepted;
        try {
            auto candidate = state_;
            auto instances = instances_;
            auto module = std::move(candidate.modules[from]);
            auto instance = std::move(instances[from]);
            candidate.modules.erase(candidate.modules.begin() + static_cast<std::ptrdiff_t>(from));
            instances.erase(instances.begin() + static_cast<std::ptrdiff_t>(from));
            candidate.modules.insert(candidate.modules.begin() + static_cast<std::ptrdiff_t>(target), std::move(module));
            instances.insert(instances.begin() + static_cast<std::ptrdiff_t>(target), std::move(instance));
            return publish(std::move(candidate), std::move(instances));
        } catch (...) { return Result::factoryFailed; }
    }
    Result remove(std::uint64_t id) noexcept {
        const auto from = index(id);
        if (from == state_.modules.size()) return Result::invalid;
        try {
            auto candidate = state_;
            auto instances = instances_;
            candidate.modules.erase(candidate.modules.begin() + static_cast<std::ptrdiff_t>(from));
            instances.erase(instances.begin() + static_cast<std::ptrdiff_t>(from));
            return publish(std::move(candidate), std::move(instances));
        } catch (...) { return Result::factoryFailed; }
    }
    Result setBypass(std::uint64_t id, bool bypass) noexcept {
        const auto from = index(id);
        if (from == state_.modules.size()) return Result::invalid;
        if (state_.modules[from].bypass == bypass) return Result::accepted;
        try {
            auto candidate = state_; candidate.modules[from].bypass = bypass;
            return publish(std::move(candidate), Instances(instances_));
        } catch (...) { return Result::factoryFailed; }
    }
    Result setMasterWet(float value) noexcept {
        if (!std::isfinite(value) || value < 0 || value > 1) return Result::invalid;
        if (value == state_.masterWet) return Result::accepted;
        try {
            auto candidate = state_; candidate.masterWet = value;
            return publish(std::move(candidate), Instances(instances_));
        } catch (...) { return Result::factoryFailed; }
    }
    Result setCollapsed(std::uint64_t id, bool value) noexcept {
        const auto from = index(id);
        if (from == state_.modules.size()) return Result::invalid;
        state_.modules[from].collapsed = value; // UI-only; does not publish an audio graph
        return Result::accepted;
    }
    template<class Catalog>
    Result requestParameter(std::uint64_t id,std::uint32_t key,float value,const Catalog& catalog) noexcept {
        const auto i=index(id);
        if(i==state_.modules.size()||!std::isfinite(value))return Result::invalid;
        if(instances_[i]->failed())return Result::factoryFailed;
        try {
            auto candidate=state_.modules[i];
            for(auto& p:candidate.parameters){
                if(p.key!=key)continue;
                p.value=value;
                if(!catalog(candidate))return Result::invalid;
                const auto submitted=core_.publishRequest([&]()noexcept{return instances_[i]->requestValue(key,value);});
                if(submitted==RackCore::Submit::busy)return Result::busy;
                if(submitted!=RackCore::Submit::accepted)return Result::invalid;
                if(core_.hosted())generation_=core_.lastSubmitted();
                return Result::accepted;
            }
            return Result::invalid;
        }catch(...){return Result::factoryFailed;}
    }
    template<class Validator>
    Result requestTrigger(std::uint64_t id,std::uint32_t key,const Validator& validate) noexcept {
        const auto i=index(id);
        if(i==state_.modules.size())return Result::invalid;
        if(instances_[i]->failed())return Result::factoryFailed;
        try {if(!validate(state_.modules[i],key))return Result::invalid;
            const auto submitted=core_.publishRequest([&]()noexcept{return instances_[i]->requestTrigger(key,core_.triggerTimeline());});
            if(submitted!=RackCore::Submit::accepted)return Result::busy;
            if(core_.hosted())generation_=core_.lastSubmitted();
            return Result::accepted;
        }
        catch(...){return Result::factoryFailed;}
    }
    bool consumeTriggerFailure() noexcept {
        bool failed=std::exchange(discardedRecoveryTrigger_,false);for(auto& i:instances_)if(i->consumeTriggerFailure())failed=true;return failed;
    }
    bool consumeParameterFailure() noexcept {bool failed=false;for(auto& i:instances_)if(i->consumeParameterFailure())failed=true;return failed;}
    bool hasRenderFailure()const noexcept {for(auto& i:instances_)if(i->failed())return true;return false;}
    template<class Catalog,class Factory,class Overlay>
    Result recoverFailed(const Catalog& catalog,Factory&& factory,Overlay&& overlay) noexcept {
        try {
            // Freeze the set of already-failed instances before taking the snapshot.
            // No new UI requests can target these; racing pre-failure requests remain pending.
            std::array<bool,RackCore::maxModules> failed{};
            for(std::size_t i=0;i<instances_.size();++i)failed[i]=instances_[i]->failed();
            RackState desired;if(!snapshot(desired)||!overlay(desired))return Result::factoryFailed;
            auto candidate=state_;auto instances=instances_;bool changed=false,discarded=false;
            for(std::size_t i=0;i<instances.size();++i)if(failed[i]){
                auto& m=candidate.modules[i];m.parameters=desired.modules[i].parameters;
                discarded|=instances[i]->hasPendingTriggers()||instances[i]->triggerFailed();
                if(!catalog(m))return Result::invalid;
                auto instance=factory(m);
                if(!instance||instance->id()!=m.id||!init(*instance,m))return Result::factoryFailed;
                instances[i]=std::move(instance);changed=true;
            }
            if(!changed)return Result::accepted;
            auto result=publish(std::move(candidate),std::move(instances));
            // A trigger is transient and cannot be replayed against a replacement DSP.
            // Report only discarded triggers from a successfully replaced graph.
            if(result==Result::accepted)discardedRecoveryTrigger_|=discarded;
            return result;
        }catch(...){return Result::factoryFailed;}
    }
    template<class Catalog,class Factory>
    Result replaceParameters(std::uint64_t id,std::vector<ParameterState> params,const Catalog& catalog,Factory&& factory,std::uint32_t presetOrigin=0) noexcept {
        const auto i=index(id);
        if(i==state_.modules.size())return Result::invalid;
        try {
            auto candidate=state_;auto instances=instances_;
            auto& m=candidate.modules[i];m.parameters=std::move(params);m.presetOrigin=presetOrigin;
            if(!RackStateCodec::valid(candidate,catalog))return Result::invalid;
            auto instance=factory(m);
            if(!instance||instance->id()!=id||!init(*instance,m))return Result::factoryFailed;
            instances[i]=std::move(instance);
            return publish(std::move(candidate),std::move(instances));
        }catch(...){return Result::factoryFailed;}
    }
    bool snapshot(RackState& dest,RackState* confirmed=nullptr) noexcept {
        try {
            auto candidate=state_;auto applied=confirmed?state_:RackState{};
            const auto& snap=core_.readValues();
            for(std::size_t i=0;i<instances_.size();++i) {
                const auto serial=instances_[i]->incarnation();
                const ModuleValues* found=nullptr;
                for(std::size_t j=0;j<snap.count;++j)if(snap.modules[j].incarnation==serial){found=&snap.modules[j];break;}
                auto& params=candidate.modules[i].parameters;
                if(found&&found->count!=params.size())return false;
                for(std::size_t k=0;k<params.size();++k){
                    if(found){if(params[k].key!=found->values[k].key)return false;params[k].value=found->values[k].value;}
                    if(confirmed)applied.modules[i].parameters[k]=params[k];
                    const auto request=instances_[i]->requested(k);
                    // Pending UI gestures are saved even with stopped playback.
                    // Rejected gestures use the last actual value once acknowledged.
                    if(static_cast<std::uint32_t>(request>>32)>(found?found->completed[k]:0u))params[k].value=std::bit_cast<float>(static_cast<std::uint32_t>(request));
                }
            }
            if(confirmed)*confirmed=std::move(applied);
            dest=std::move(candidate);return true;
        }catch(...){return false;}
    }
    template<class Catalog>
    bool save(const Catalog& catalog, std::vector<std::uint8_t>& bytes) noexcept {
        RackState current;
        return snapshot(current) && RackStateCodec::encode(current, catalog, bytes);
    }
private:
    bool init(RackModule& instance,const ModuleState& module) noexcept {
        if(nextIncarnation_==UINT64_MAX)return false;
        return instance.initializeValues(++nextIncarnation_,module.parameters);
    }
    bool discardedRecoveryTrigger_=false;
    std::uint64_t nextIncarnation_=0;
    std::size_t index(std::uint64_t id) const noexcept {
        for (std::size_t i = 0; i < state_.modules.size(); ++i)
            if (state_.modules[i].id == id) return i;
        return state_.modules.size();
    }
    Result publish(RackState candidate, Instances instances) {
        auto graph = std::make_unique<RackGraph>();
        graph->masterWet = candidate.masterWet;
        graph->entries.reserve(candidate.modules.size());
        for (std::size_t i = 0; i < candidate.modules.size(); ++i)
            graph->entries.push_back({instances[i], candidate.modules[i].bypass});
        const auto result = coalescePending_?core_.submitLatest(graph):core_.submit(graph);
        if (result == RackCore::Submit::busy) return Result::busy;
        if (result != RackCore::Submit::accepted) return Result::invalid;
        // Commit accepted model only after graph publication. No fallible work below.
        static_assert(std::is_nothrow_move_assignable_v<RackState>);
        static_assert(std::is_nothrow_move_assignable_v<Instances>);
        if(core_.hosted()&&!previous_)previous_.emplace(Previous{std::move(state_),std::move(instances_),generation_,discardedRecoveryTrigger_});
        state_ = std::move(candidate);
        instances_ = std::move(instances);
        generation_ = core_.lastSubmitted();
        return Result::accepted;
    }
    RackCore& core_;
    const bool coalescePending_;
    RackState state_;
    Instances instances_;
    std::uint64_t generation_ = 0;
    struct Previous {RackState state;Instances instances;std::uint64_t generation;bool discardedRecoveryTrigger;};
    std::optional<Previous> previous_;
};
} // namespace retrorack
