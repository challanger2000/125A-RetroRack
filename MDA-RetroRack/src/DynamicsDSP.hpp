#pragma once
#include <array>
#include <cmath>

// mda Dynamics DSP, copyright (c) 2008 Paul Kellett, MIT.
// Source identity and the negative-ratio correction are recorded in docs/RACK-ADAPTERS-13.md.
namespace mda_rack {
class DynamicsDSP {
    std::array<double, 10> parameters{.60, .40, .10, .18, .55, 1., 0., .10, .50, 1.};
    float threshold{}, ratio{}, trim{}, attack{}, release{}, limiter{}, gateThreshold{};
    float gateRelease{}, gateAttack{}, dry{};
    float envelope{}, limiterEnvelope{}, gateEnvelope{};
    bool extended{};

    void update() noexcept {
        const auto& p = parameters;
        threshold = std::pow(10.f, static_cast<float>(2.f * p[0] - 2.f));
        ratio = static_cast<float>(2.5f * p[1] - .5f);
        extended = ratio < 0.f || ratio > 1.f || p[5] <= .98 || p[6] >= .02;
        if (ratio > 1.f)
            ratio = 1.f + 16.f * (ratio - 1.f) * (ratio - 1.f);
        if (ratio < 0.f) {
            ratio *= .6f;
            if (threshold < .1f)
                ratio *= threshold * 15.f;
        }

        trim = std::pow(10.f, static_cast<float>(2.f * p[2])) * static_cast<float>(p[9]);
        attack = std::pow(10.f, static_cast<float>(-.002f - 2.f * p[3]));
        release = 1.f - std::pow(10.f, static_cast<float>(-2.f - 3.f * p[4]));
        limiter = p[5] > .98 ? 0.f
            : .99f * static_cast<float>(std::pow(10.f, int(30.0 * p[5] - 20.0) / 20.f));
        gateThreshold = p[6] < .02 ? 0.f : std::pow(10.f, static_cast<float>(3.f * p[6] - 3.f));
        gateRelease = 1.f - std::pow(10.f, static_cast<float>(-2.0 - 3.3 * p[8]));
        gateAttack = std::pow(10.f, static_cast<float>(-.002 - 3.0 * p[7]));
        dry = static_cast<float>(1.0 - p[9]);
    }

    float gain(float level) const noexcept {
        if (level <= threshold)
            return trim;
        const auto above = level / threshold;
        // The negative-ratio rational law has a pole. Its log-log slope at
        // threshold is -ratio, which the pole-free power law preserves.
        if (ratio < 0.f)
            return trim * std::pow(above, -ratio);
        return trim / (1.f + ratio * (above - 1.f));
    }

public:
    explicit DynamicsDSP(float) noexcept { update(); }

    void setParameter(int index, float value) noexcept {
        parameters[static_cast<std::size_t>(index)] = value;
        update();
    }

    bool finite() const noexcept {
        return std::isfinite(envelope) && std::isfinite(limiterEnvelope)
            && std::isfinite(gateEnvelope);
    }

    void processReplacing(const float** in, float** out, int frames) noexcept {
        float e = envelope, peak = limiterEnvelope, gate = gateEnvelope;
        for (int n = 0; n < frames; ++n) {
            const float left = in[0][n], right = in[1][n];
            const float level = std::fmax(std::abs(left), std::abs(right));
            e = level > e ? e + attack * (level - e) : e * release;
            float applied = gain(e);
            if (extended) {
                peak = level > e ? level : peak * release;
                const float limit = limiter == 0.f ? 1000.f : limiter;
                if (applied * peak > limit)
                    applied = limit / peak;
                gate = e > gateThreshold ? gate + gateAttack - gateAttack * gate : gate * gateRelease;
                applied *= gate;
            }
            out[0][n] = left * (applied + dry);
            out[1][n] = right * (applied + dry);
        }
        envelope = e < 1.e-10f ? 0.f : e;
        limiterEnvelope = peak < 1.e-10f ? 0.f : peak;
        gateEnvelope = gate < 1.e-10f ? 0.f : gate;
    }
};
}
