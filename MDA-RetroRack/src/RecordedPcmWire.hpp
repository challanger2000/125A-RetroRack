#pragma once
#include "../research/portable-pilot/LooplexDSP.hpp"
#include <bit>
#include <new>

namespace mda_rack::recorded_pcm {
// Exclusive control-thread codec for a length-delimited project record.
// LE32 sample rate, LE32 capacity seconds, LE32 stereo frame count,
// followed by exactly frameCount pairs of signed LE16 PCM samples.
// The enclosing versioned project stream owns record identity and CRC.
inline constexpr std::size_t headerBytes=12;
struct Owned {
    unsigned rate{}, seconds{};
    std::vector<std::int16_t> samples;
    mda_loop::RecordedPcm view() const noexcept { return {rate,seconds,samples}; }
};
inline bool valid(unsigned rate,unsigned seconds,std::size_t frames) noexcept {
    return rate>=8000 && rate<=192000 && seconds>=10 && seconds<=200
        && frames<=std::size_t(rate)*seconds;
}
inline void put32(std::uint8_t* p,std::uint32_t v) noexcept {
    for(unsigned i=0;i<4;++i)p[i]=static_cast<std::uint8_t>(v>>(8*i));
}
inline std::uint32_t get32(const std::uint8_t* p) noexcept {
    std::uint32_t v=0;
    for(unsigned i=0;i<4;++i)v|=std::uint32_t(p[i])<<(8*i);
    return v;
}
inline bool encode(mda_loop::RecordedPcm pcm,std::vector<std::uint8_t>& out) {
    if(pcm.samples.size()%2 || !valid(pcm.rate,pcm.seconds,pcm.samples.size()/2))return false;
    try {
        std::vector<std::uint8_t> next(headerBytes+pcm.samples.size()*2);
        put32(next.data(),pcm.rate);put32(next.data()+4,pcm.seconds);
        put32(next.data()+8,static_cast<std::uint32_t>(pcm.samples.size()/2));
        for(std::size_t i=0;i<pcm.samples.size();++i){
            const auto v=std::bit_cast<std::uint16_t>(pcm.samples[i]);
            next[headerBytes+2*i]=static_cast<std::uint8_t>(v);
            next[headerBytes+2*i+1]=static_cast<std::uint8_t>(v>>8);
        }
        out.swap(next);return true;
    } catch(const std::bad_alloc&) { return false; }
}
inline bool decode(std::span<const std::uint8_t> bytes,Owned& out) {
    if(bytes.size()<headerBytes)return false;
    const auto rate=get32(bytes.data()),seconds=get32(bytes.data()+4),frames=get32(bytes.data()+8);
    if(!valid(rate,seconds,frames)||bytes.size()-headerBytes!=std::size_t(frames)*4)return false;
    try {
        Owned next{rate,seconds,std::vector<std::int16_t>(std::size_t(frames)*2)};
        for(std::size_t i=0;i<next.samples.size();++i){
            const auto v=static_cast<std::uint16_t>(unsigned(bytes[headerBytes+2*i]) | (unsigned(bytes[headerBytes+2*i+1])<<8));
            next.samples[i]=std::bit_cast<std::int16_t>(v);
        }
        out.samples.swap(next.samples);out.rate=rate;out.seconds=seconds;return true;
    } catch(const std::bad_alloc&) { return false; }
}
}
