#pragma once
#include <array>
#include <cmath>

// mda SpecMeter polyphase analysis, copyright (c) 2008 Paul Kellett, MIT.
namespace mda_rack {
struct Spectrum {
    struct Channel {
        std::array<float, 13> bands{};
        float peak{}, hold{}, trough{1.e-7f}, meanSquare{};
    };
    std::array<Channel, 2> channels{};
    float correlation{};
};

class SpecMeterDSP {
    static constexpr float silence = 1.e-8f;
    struct Channel {
        std::array<std::array<float, 6>, 13> octave{};
        float peak{}, squares{};

        float integrate(float value, unsigned band) noexcept {
            auto& stage = octave[band];
            const auto p = stage[0] + .208f * value;
            stage[0] = stage[1];
            stage[1] = value - .208f * p;
            const auto q = stage[2] + stage[4] * .682f;
            stage[2] = stage[3];
            stage[3] = stage[4] - .682f * q;
            stage[4] = value;
            stage[5] += std::abs(p - q);
            return p + q;
        }

        void publish(Spectrum::Channel& data, float inverseWindow) noexcept {
            peak = std::fmin(peak, 2.f);
            if (peak == 0.f) {
                data.peak = data.meanSquare = 0.f;
            } else {
                // Stored peak and hold use the original controller's half scale.
                if (peak >= 2.f * data.peak) {
                    data.peak = .5f * peak;
                    data.hold = peak;
                } else {
                    data.hold *= .95f;
                    data.peak = std::fmin(data.peak, data.hold);
                }
                data.meanSquare += .2f * (inverseWindow * squares - data.meanSquare);
            }
            peak = squares = 0.f;
            float decay = .08f;
            for (std::size_t i = 0; i < octave.size(); ++i) {
                auto& band = data.bands[i];
                auto& accum = octave[i][5];
                band += decay * (inverseWindow * accum - band);
                band = std::fmin(band, 2.f);
                accum = silence;
                decay *= 1.1f;
            }
        }
    };

    std::array<Channel, 2> channels{};
    unsigned index{};
    unsigned topBand, window;
    float inverseWindow;
    float denormal = silence, correlation{};
    Spectrum readings{};

public:
    explicit SpecMeterDSP(float rate) noexcept
        : topBand(rate > 64000.f ? 12u : 11u),
          window(rate > 64000.f ? 4096u : 2048u),
          inverseWindow(1.f / static_cast<float>(window)) {}

    void setParameter(int, float) noexcept {}
    const Spectrum& spectrum() const noexcept { return readings; }

    bool finite() const noexcept {
        for (const auto& channel : channels) {
            if (!std::isfinite(channel.squares))
                return false;
            for (const auto& band : channel.octave)
                for (auto v : band)
                    if (!std::isfinite(v))
                        return false;
        }
        for (const auto& channel : readings.channels)
            if (!std::isfinite(channel.meanSquare))
                return false;
        return true;
    }

    void processReplacing(const float** in, float** out, int frames) noexcept {
        denormal = -denormal;
        for (int n = 0; n < frames; ++n) {
            const float l = in[0][n], r = in[1][n];
            out[0][n] = l;
            out[1][n] = r;
            float values[] = {l + denormal, r + denormal};
            if (values[0] * values[1] > 0.f)
                correlation += inverseWindow;
            for (std::size_t c = 0; c < channels.size(); ++c) {
                auto& channel = channels[c];
                float value = values[c];
                channel.peak = std::fmax(channel.peak, std::abs(value));
                channel.squares += value * value;
                unsigned mask = index << 1, band = topBand;
                do {
                    value = channel.integrate(value, band--);
                    mask >>= 1;
                } while (mask & 1);
            }
            if (++index == window) {
                index = 0;
                for (std::size_t c = 0; c < channels.size(); ++c)
                    channels[c].publish(readings.channels[c], inverseWindow);
                readings.correlation += .1f * (correlation - readings.correlation);
                correlation = silence;
            }
        }
    }
};
}
