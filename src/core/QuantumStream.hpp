#pragma once
#include <array>
#include <cstddef>
#include <span>
#include <type_traits>

namespace retrorack {
// Single audio owner. Renderer consumes exactly 64 interleaved stereo frames.
// This stream introduces exactly one quantum of latency, independent of rack length.
// Graph publication, DSP latency, automation and tail handling are separate contracts.
class QuantumStream final {
public:
    static constexpr std::size_t frames = 64;
    using Block = std::array<float, frames * 2>;

    void reset() noexcept { block_.fill(0.0f); cursor_ = 0; }
    std::size_t remainingFrames() const noexcept { return frames - cursor_/2; }
    template <class Render>
    bool process(std::span<float> stereo, Render&& render) noexcept {
        static_assert(std::is_nothrow_invocable_v<Render&, Block&>);
        if (stereo.size() % 2 != 0) return false;
        for (std::size_t i = 0; i < stereo.size(); i += 2) {
            const float left = stereo[i], right = stereo[i + 1];
            stereo[i] = block_[cursor_]; stereo[i + 1] = block_[cursor_ + 1];
            block_[cursor_] = left; block_[cursor_ + 1] = right;
            cursor_ += 2;
            if (cursor_ == block_.size()) { render(block_); cursor_ = 0; }
        }
        return true;
    }
private:
    Block block_{};
    std::size_t cursor_ = 0;
};
} // namespace retrorack
