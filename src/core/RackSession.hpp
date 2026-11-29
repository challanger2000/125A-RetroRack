#pragma once
#include "RackCore.hpp"
#include "RackState.hpp"
#include <type_traits>

namespace retrorack {
// Single serialized non-RT owner. Factory must create a NEW module configured
// with all saved values before returning; never edit a published DSP instance.
// This models accepted configuration, not live automation or DSP history.
class RackSession final {
    using Instances = std::vector<std::shared_ptr<RackModule>>;
public:
    enum class Result { accepted, invalid, busy, factoryFailed };
    explicit RackSession(RackCore& core) noexcept : core_(core) {}
    RackSession(const RackSession&) = delete;
    RackSession& operator=(const RackSession&) = delete;
    const RackState& state() const noexcept { return state_; }
    std::uint64_t generation() const noexcept { return generation_; }
    bool active() const noexcept { return core_.activated() == generation_; }
    template<class Catalog, class Factory>
    Result restore(std::span<const std::uint8_t> bytes, const Catalog& catalog, Factory&& factory) noexcept {
        RackState candidate;
        if (!RackStateCodec::decode(bytes, catalog, candidate)) return Result::invalid;
        try {
            Instances instances;
            instances.reserve(candidate.modules.size());
            for (const auto& module : candidate.modules) {
                auto instance = factory(module);
                if (!instance || instance->id() != module.id) return Result::factoryFailed;
                for (const auto& old : instances_) if (old.get() == instance.get()) return Result::factoryFailed;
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
    bool save(const Catalog& catalog, std::vector<std::uint8_t>& bytes) const noexcept {
        return RackStateCodec::encode(state_, catalog, bytes);
    }
private:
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
        const auto result = core_.submit(graph);
        if (result == RackCore::Submit::busy) return Result::busy;
        if (result != RackCore::Submit::accepted) return Result::invalid;
        // Commit accepted model only after graph publication. No fallible work below.
        static_assert(std::is_nothrow_move_assignable_v<RackState>);
        static_assert(std::is_nothrow_move_assignable_v<Instances>);
        state_ = std::move(candidate);
        instances_ = std::move(instances);
        generation_ = core_.lastSubmitted();
        return Result::accepted;
    }
    RackCore& core_;
    RackState state_;
    Instances instances_;
    std::uint64_t generation_ = 0;
};
} // namespace retrorack
