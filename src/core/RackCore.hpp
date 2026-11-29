#pragma once
#include "QuantumStream.hpp"
#include <atomic>
#include <cmath>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

namespace retrorack {
// Each module belongs to exactly one rack. Only its audio owner may render it.
// This prototype accepts only zero-intrinsic-latency DSP; the adapter must
// establish latency and tail contracts before real effects are enabled.
class RackModule {
public:
    explicit RackModule(std::uint64_t id) noexcept : id_(id) {}
    virtual ~RackModule() = default;
    RackModule(const RackModule&) = delete;
    RackModule& operator=(const RackModule&) = delete;
    std::uint64_t id() const noexcept { return id_; }
    void process(QuantumStream::Block& block, bool bypass) noexcept {
        const auto dry = block;
        render(block); // state stays warm even at zero wet
        const float target = bypass ? 0.0f : 1.0f;
        if (!initialized_) { wet_ = target; initialized_ = true; }
        const float start = wet_;
        for (std::size_t frame = 0; frame < QuantumStream::frames; ++frame) {
            const float w = frame + 1 == QuantumStream::frames ? target :
                start + (target - start) * (static_cast<float>(frame + 1) / QuantumStream::frames);
            for (std::size_t ch = 0; ch < 2; ++ch) {
                auto i = frame * 2 + ch;
                if (w == 0.0f) block[i] = dry[i];
                else if (w != 1.0f) block[i] = dry[i] + w * (block[i] - dry[i]);
            }
        }
        wet_ = target;
    }
protected:
    virtual void render(QuantumStream::Block&) noexcept = 0;
private:
    const std::uint64_t id_;
    float wet_ = 1.0f;
    bool initialized_ = false;
};
struct RackEntry { std::shared_ptr<RackModule> module; bool bypass = false; };
struct RackGraph {
    std::vector<RackEntry> entries;
    float masterWet = 1.0f;
};

// One serialized control producer and one audio consumer. Control calls
// submit/collect; audio calls renderQuantum. Stop both before destruction.
// Graphs are immutable after submission; no shared_ptr operations on audio.
class RackCore final {
public:
    // Provisional bounded-work engineering cap, not a released product limit.
    static constexpr std::size_t maxModules = 64;
    RackCore() : active_(new RackGraph) {}
    ~RackCore() { delete active_; delete pending_.load(); delete retired_.load(); }
    RackCore(const RackCore&) = delete;
    RackCore& operator=(const RackCore&) = delete;
    enum class Submit { accepted, invalid, busy };
    static bool valid(const RackGraph& graph) noexcept {
        if (graph.entries.size() > maxModules || !std::isfinite(graph.masterWet) ||
            graph.masterWet < 0 || graph.masterWet > 1) return false;
        for (std::size_t i = 0; i < graph.entries.size(); ++i) {
            const auto& a = graph.entries[i].module;
            if (!a || a->id() == 0) return false;
            for (std::size_t j = 0; j < i; ++j)
                if (a->id() == graph.entries[j].module->id()) return false;
        }
        return true;
    }
    Submit submit(std::unique_ptr<RackGraph>& graph) noexcept {
        if (!graph || !valid(*graph)) return Submit::invalid;
        if (pending_.load(std::memory_order_acquire)) return Submit::busy;
        // Only this producer can publish; consumer can only clear the slot.
        pending_.store(graph.release(), std::memory_order_release);
        return Submit::accepted;
    }
    void collect() noexcept { delete retired_.exchange(nullptr, std::memory_order_acq_rel); }
    void renderQuantum(QuantumStream::Block& block) noexcept {
        if (!retired_.load(std::memory_order_acquire)) {
            if (auto* next = pending_.exchange(nullptr, std::memory_order_acq_rel)) {
                auto* old = std::exchange(active_, next);
                retired_.store(old, std::memory_order_release);
            }
        }
        const auto dry = block;
        for (const auto& entry : active_->entries) entry.module->process(block, entry.bypass);
        const float target = active_->masterWet;
        const float start = masterWet_;
        for (std::size_t frame = 0; frame < QuantumStream::frames; ++frame) {
            const float w = frame + 1 == QuantumStream::frames ? target :
                start + (target - start) * (static_cast<float>(frame + 1) / QuantumStream::frames);
            for (std::size_t ch = 0; ch < 2; ++ch) {
                auto i = frame * 2 + ch;
                if (w == 0.0f) block[i] = dry[i];
                else if (w != 1.0f) block[i] = dry[i] + w * (block[i] - dry[i]);
            }
        }
        masterWet_ = target;
    }
private:
    static_assert(std::atomic<RackGraph*>::is_always_lock_free);
    RackGraph* active_; // audio only until quiescent destruction
    std::atomic<RackGraph*> pending_{nullptr}, retired_{nullptr};
    float masterWet_ = 1.0f;
};
} // namespace retrorack
