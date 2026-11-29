#pragma once
#include "RackCore.hpp"
#include "RackState.hpp"
#include <type_traits>

namespace retrorack {
// Single serialized non-RT owner. Factory must create a NEW module configured
// with all saved values before returning; never edit a published DSP instance.
// This models accepted configuration, not live automation or DSP history.
class RackSession final {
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
            auto graph = std::make_unique<RackGraph>();
            graph->masterWet = candidate.masterWet;
            graph->entries.reserve(candidate.modules.size());
            for (const auto& module : candidate.modules) {
                auto instance = factory(module);
                if (!instance || instance->id() != module.id) return Result::factoryFailed;
                graph->entries.push_back({std::move(instance), module.bypass});
            }
            const auto result = core_.submit(graph);
            if (result == RackCore::Submit::busy) return Result::busy;
            if (result != RackCore::Submit::accepted) return Result::invalid;
            // Commit accepted model only after graph publication. No fallible work below.
            static_assert(std::is_nothrow_move_assignable_v<RackState>);
            state_ = std::move(candidate);
            generation_ = core_.lastSubmitted();
            return Result::accepted;
        } catch (...) { return Result::factoryFailed; }
    }
    template<class Catalog>
    bool save(const Catalog& catalog, std::vector<std::uint8_t>& bytes) const noexcept {
        return RackStateCodec::encode(state_, catalog, bytes);
    }
private:
    RackCore& core_;
    RackState state_;
    std::uint64_t generation_ = 0;
};
} // namespace retrorack
