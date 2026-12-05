#pragma once
#include <array>
#include <bit>
#include <cstdint>
namespace mda_rack::setter_history {
// Only these original kernels distinguish constructor coefficients from
// applying an identical set of defaults through a setter.
inline constexpr unsigned limiter=5,thruZero=14,lane=5;
inline constexpr std::uint32_t flag=0x40000000u;
inline constexpr bool applies(unsigned type) noexcept {return type==limiter||type==thruZero;}
inline constexpr std::array<float,5> defaults(unsigned type) noexcept {
    return type==limiter?std::array<float,5>{.60f,.60f,.50f,.15f,.40f}:
                         std::array<float,5>{.3f,.43f,.47f,.3f,1.f};
}
template<class Controls> bool defaultValues(unsigned type,const Controls& p) noexcept {
    if(!applies(type))return false;
    const auto d=defaults(type);
    for(unsigned i=0;i<d.size();++i)if(p[i]!=d[i])return false;
    return true;
}
}
