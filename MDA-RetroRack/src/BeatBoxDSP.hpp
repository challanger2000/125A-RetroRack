#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <span>
#include "BeatBoxCapture.hpp"

// mda BeatBox DSP, copyright (c) 2008 Paul Kellett, MIT.
namespace mda_rack {
// Full-precision kit view. Borrowed data: exclusive quiescent ownership only.
struct BeatBoxKit {
    float rate{};
    unsigned recorded{}; // bit 0 hat, bit 1 kick, bit 2 stereo snare
    std::span<const float> hats,kicks,snareLeft,snareRight;
};
inline bool validBeatBoxKitShape(float rate,unsigned recorded,std::size_t hats,std::size_t kicks,std::size_t snare) noexcept {
    if(!std::isfinite(rate)||rate<44100.f||rate>96000.f||recorded>7)return false;
    const auto monoLimit=BeatBoxCapture::monoCapacity-2;
    const auto snareLimit=BeatBoxCapture::snareCapacity-2;
    return hats>0&&hats<=monoLimit&&kicks>0&&kicks<=monoLimit&&snare>0&&snare<=snareLimit
        &&((recorded&1)||hats==5000)&&((recorded&2)||kicks==14000)&&((recorded&4)||snare==7000);
}
inline bool validBeatBoxKit(BeatBoxKit kit) noexcept {
    if(!validBeatBoxKitShape(kit.rate,kit.recorded,kit.hats.size(),kit.kicks.size(),kit.snareLeft.size())
       ||kit.snareLeft.size()!=kit.snareRight.size())return false;
    for(auto samples:{kit.hats,kit.kicks,kit.snareLeft,kit.snareRight})
        for(float value:samples)if(!std::isfinite(value))return false;
    return true;
}
class BeatBoxDSP {
    std::array<float, BeatBoxCapture::monoCapacity> hats{}, kicks{};
    std::array<float, BeatBoxCapture::snareCapacity> snareLeft{}, snareRight{};
    std::array<double, 12> p{.30, .45, .50, .46, .15, .50, .50, .70, .50, 0., 0., 0.};
    const float rate;
    const int hatSize, snareSize;
    const int kickDelay, snareDelay;
    const float dynamicsAttack, dynamicsRelease;
    int hatPosition{}, kickPosition{}, snarePosition{}, hatDelay{};
    int hatSamples{5000}, kickSamples{14000}, snareSamples{7000};
    int snarePreview{}, kickPreview{};
    int record{}, recordPosition{};
    unsigned recordedVoices{};
    BeatBoxCapture* capture{};
    void publishKitShape() noexcept {
        if(capture)capture->publish(rate,recordedVoices,unsigned(hatSamples),unsigned(kickSamples),unsigned(snareSamples));
    }
    // Exclusive control owner, before publication of a new Instance.
    void refreshCapture() noexcept {
        if(!capture)return;
        unsigned channel=0;
        for(auto samples:{kit().hats,kit().kicks,kit().snareLeft,kit().snareRight}){
            for(std::size_t i=0;i<samples.size();++i)capture->write(channel,i,samples[i]);
            ++channel;
        }
        publishKitShape();
    }
    float hatThreshold{}, kickThreshold{}, snareThreshold{};
    float hatLevel{}, kickLevel{}, snareLevel{}, mix{}, dynamics{};
    float previous{}, envelope{};
    float kickState1{}, kickState2{}, snareState1{}, snareState2{};
    float kickCos{}, kickSin{}, snareCos{}, snareSin{};
    std::uint32_t randomState{1};

    float noise() noexcept {
        randomState = randomState * 214013u + 2531011u;
        return static_cast<float>(static_cast<int>((randomState >> 16) & 32767u) % 2000 - 1000);
    }

    void generate() noexcept {
        float e = .00012f, o = 0.f, o1 = 0.f, o2 = 0.f, phase = .2f;
        float decay = static_cast<float>(std::pow(10.0, -36.0 / rate));
        for (int n = 0; n < hatSamples; ++n) {
            o = noise();
            hats[n] = e * (2.f * o1 - o2 - o);
            e *= decay;
            o2 = o1;
            o1 = o;
        }

        decay = static_cast<float>(std::pow(10.0, -3.8 / rate));
        float increment = 1588.f / rate;
        e = .5f;
        for (int n = 0; n < kickSamples; ++n) {
            kicks[n] = e * std::sin(phase);
            e *= decay;
            phase = std::fmod(phase + increment * e, 6.2831853f);
        }

        decay = static_cast<float>(std::pow(10.0, -15.0 / rate));
        e = .38f;
        for (int n = 0; n < snareSamples; ++n) {
            o = .3f * o + noise();
            snareLeft[n] = snareRight[n] =
                static_cast<float>(e * (std::sin(static_cast<double>(phase)) + .0004 * o));
            e *= decay;
            phase = static_cast<float>(std::fmod(phase + .025, 6.2831853));
        }
    }

    void update() noexcept {
        hatThreshold = std::pow(10.f, static_cast<float>(2.f * p[0] - 2.f));
        hatDelay = static_cast<int>((.04 + .20 * p[1]) * rate);
        snareThreshold = static_cast<float>(40.0 * std::pow(10.f, static_cast<float>(2.f * p[6] - 2.f)));
        kickThreshold = static_cast<float>(220.0 * std::pow(10.f, static_cast<float>(2.f * p[3] - 2.f)));
        hatLevel = static_cast<float>(.0001f + p[2] * p[2] * 4.f);
        kickLevel = static_cast<float>(.0001f + p[5] * p[5] * 4.f);
        snareLevel = static_cast<float>(.0001f + p[8] * p[8] * 4.f);
        const auto snareFrequency = static_cast<float>(std::pow(10.0, -3.0 + 2.2 * p[7]));
        const auto kickFrequency = static_cast<float>(std::pow(10.0, -3.0 + 2.2 * p[4]));
        snareCos = static_cast<float>(std::cos(3.1415927 * snareFrequency));
        snareSin = static_cast<float>(std::sin(3.1415927 * snareFrequency));
        kickCos = static_cast<float>(std::cos(3.1415927 * kickFrequency));
        kickSin = static_cast<float>(std::sin(3.1415927 * kickFrequency));
        mix = static_cast<float>(p[11]);
        dynamics = static_cast<float>(p[9]);
    }

    float monitor(float left, float right) noexcept {
        // Never store nonfinite input in the persistent kit. Preserve the
        // original mono average unless the intermediate finite-input sum overflows.
        if (!std::isfinite(left) || !std::isfinite(right))
            return std::numeric_limits<float>::quiet_NaN();
        const float sum = left + right;
        const float input = std::isfinite(sum) ? .5f * sum : .5f * left + .5f * right;
        if (recordPosition == 0 && std::abs(input) < .004f)
            return 0.f;
        switch (record) {
            case 2:
                if (recordPosition == hatSize - 2) return 0.f;
                if(capture)capture->write(0,recordPosition,input);
                hats[recordPosition++] = input;
                hatSamples = recordPosition;
                recordedVoices |= 1;
                break;
            case 3:
                if (recordPosition == hatSize - 2) return 0.f;
                if(capture)capture->write(1,recordPosition,input);
                kicks[recordPosition++] = input;
                kickSamples = recordPosition;
                recordedVoices |= 2;
                break;
            case 4:
                if (recordPosition == snareSize - 2) return 0.f;
                if(capture){capture->write(2,recordPosition,left);capture->write(3,recordPosition,right);}
                snareLeft[recordPosition] = left;
                snareRight[recordPosition++] = right;
                snareSamples = recordPosition;
                recordedVoices |= 4;
                break;
            default:
                break;
        }
        return input;
    }

    static int advance(int pos, int delay, int limit, float value, float threshold) noexcept {
        return pos > delay && value > threshold ? 0 : std::min(pos + 1, limit - 2);
    }

public:
    explicit BeatBoxDSP(float sr) noexcept
        : rate(sr), hatSize(sr > 49000.f ? 40000 : 20000),
          snareSize(sr > 49000.f ? 120000 : 60000),
          kickDelay(static_cast<int>(.10 * sr)), snareDelay(static_cast<int>(.12 * sr)),
          dynamicsAttack(static_cast<float>(std::pow(10.0, -1000.0 / sr))),
          dynamicsRelease(static_cast<float>(std::pow(10.0, -6.0 / sr))) {
        generate();
        update();
    }

    void finishRecall() noexcept { snarePreview = kickPreview = recordPosition = record = 0; }
    // Quiescent source; destination is an unpublished same-rate replacement.
    // Copy only the kit, never detector, preview or recording transport state.
    bool copyKitFrom(const BeatBoxDSP& source) noexcept {
        if(rate != source.rate)return false;
        hats = source.hats;
        kicks = source.kicks;
        snareLeft = source.snareLeft;
        snareRight = source.snareRight;
        hatSamples = source.hatSamples;
        kickSamples = source.kickSamples;
        snareSamples = source.snareSamples;
        recordedVoices = source.recordedVoices;
        refreshCapture();return true;
    }
    // Source and destination must be quiescent; destination is normally staged
    // and finishRecall has already cleared recording/preview transport.
    BeatBoxKit kit() const noexcept {
        return {rate,recordedVoices,std::span(hats).first(hatSamples),std::span(kicks).first(kickSamples),
                std::span(snareLeft).first(snareSamples),std::span(snareRight).first(snareSamples)};
    }
    bool restoreKit(BeatBoxKit saved) noexcept {
        if(saved.rate!=rate||!validBeatBoxKit(saved))return false;
        auto copy=[](auto& dest,std::span<const float> src){
            if(dest.data()!=src.data())std::copy(src.begin(),src.end(),dest.begin());
        };
        copy(hats,saved.hats);copy(kicks,saved.kicks);
        copy(snareLeft,saved.snareLeft);copy(snareRight,saved.snareRight);
        hatSamples=int(saved.hats.size());kickSamples=int(saved.kicks.size());snareSamples=int(saved.snareLeft.size());
        recordedVoices=saved.recorded;finishRecall();refreshCapture();return true;
    }
    // Attach once, while both owners are quiescent, to preallocated storage.
    void attachCapture(BeatBoxCapture& storage) noexcept {
        capture=&storage;refreshCapture();
    }
    void setParameter(int index, float value) noexcept {
        if (p[static_cast<std::size_t>(index)] == value)
            return;
        p[static_cast<std::size_t>(index)] = value;
        if (index == 4) kickPreview = static_cast<int>(2 * rate);
        if (index == 7) snarePreview = static_cast<int>(2 * rate);
        if (index == 10) {
            const auto next = static_cast<int>(4.9 * value);
            if (next != record) {
                record = next;
                recordPosition = 0;
            }
        }
        update();
    }

    bool finite() const noexcept {
        for (float value : {previous, envelope, kickState1, kickState2, snareState1, snareState2})
            if (!std::isfinite(value))
                return false;
        return true;
    }

    void processReplacing(const float** in, float** out, int frames) noexcept {
        for (int n = 0; n < frames; ++n) {
            const float l = in[0][n], r = in[1][n];
            const bool auditionKick = kickPreview > 0;
            const bool auditionSnare = snarePreview > 0;
            kickPreview -= auditionKick;
            snarePreview -= auditionSnare;
            if (record != 0) {
                out[0][n] = out[1][n] = monitor(l, r);
                continue;
            }

            const float sum = l + r, high = sum - previous;
            previous = sum;
            // Original mdaBeatBox.cpp constructor and dynamics envelope law.
            envelope = sum < envelope ? envelope * dynamicsRelease : sum - dynamicsAttack * (sum - envelope);
            hatPosition = advance(hatPosition, hatDelay, std::max(hatSize,hatSamples+2), high, hatThreshold);
            const float low = sum + kickState1 * kickCos - kickState2 * kickSin;
            kickState2 = .991f * (kickState1 * kickSin + kickState2 * kickCos);
            kickState1 = .991f * low;
            kickPosition = advance(kickPosition, kickDelay, std::max(hatSize,kickSamples+2), low, kickThreshold);

            const float cosine = auditionKick ? kickCos : snareCos;
            const float sine = auditionKick ? kickSin : snareSin;
            const float mid = high + (.3f * sum) + snareState1 * cosine - snareState2 * sine;
            snareState2 = .991f * (snareState1 * sine + snareState2 * cosine);
            snareState1 = .991f * mid;
            snarePosition = advance(snarePosition, snareDelay, std::max(snareSize,snareSamples+2), mid, snareThreshold);

            if (auditionKick || auditionSnare) {
                out[0][n] = out[1][n] = mid * (auditionKick ? .03f : .08f);
                continue;
            }
            float drums = hatLevel * (hatPosition < hatSamples ? hats[hatPosition] : 0.f);
            drums += kickLevel * (kickPosition < kickSamples ? kicks[kickPosition] : 0.f);
            const float slope = 1.f + dynamics * (envelope + envelope - 1.f);
            const float thru = mix * l;
            out[0][n] = thru + slope * (drums + snareLevel * (snarePosition < snareSamples ? snareLeft[snarePosition] : 0.f));
            out[1][n] = mix * r + slope * (drums + snareLevel * (snarePosition < snareSamples ? snareRight[snarePosition] : 0.f));
        }
        if(record>=2&&record<=4)publishKitShape();
    }
};
}
