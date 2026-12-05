#pragma once
#include <cmath>
namespace mda_rack::output_trim {
// 0 = mute; 0 < normalized <= 1 maps linearly in dB from -80 to 0.
// Exact unity is an identity path, not a limiter.
inline float gain(float normalized) noexcept {
    if(normalized<=0.f)return 0.f;
    if(normalized>=1.f)return 1.f;
    return std::pow(10.f,4.f*(normalized-1.f));
}
inline float decibels(float normalized) noexcept {return 80.f*(normalized-1.f);}
}
