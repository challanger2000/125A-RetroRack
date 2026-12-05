#pragma once
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <span>

namespace looplex_host_oracle {
// Independent fixture contract; no production state parser or DSP headers.
inline constexpr unsigned rate=96000, blockFrames=128, blocks=80, frames=blockFrames*blocks;
inline constexpr float left(unsigned block) noexcept {return float(block%7+1)/32.f;}
inline constexpr float right(unsigned block) noexcept {return -float(block%5+1)/16.f;}
inline std::uint32_t le32(const std::uint8_t* p) noexcept {
    return std::uint32_t(p[0])|std::uint32_t(p[1])<<8|std::uint32_t(p[2])<<16|std::uint32_t(p[3])<<24;
}
inline std::uint32_t crc(std::span<const std::uint8_t> bytes) noexcept {
    std::uint32_t c=0xffffffffu;
    for(auto byte:bytes){c^=byte;for(unsigned i=0;i<8;++i)c=(c>>1)^((c&1)?0xedb88320u:0u);}
    return ~c;
}
inline std::int16_t sample(std::span<const std::uint8_t> bytes,std::size_t index) noexcept {
    const auto* p=bytes.data()+12+86+20+2*index;
    return std::bit_cast<std::int16_t>(std::uint16_t(std::uint16_t(p[0])|(std::uint16_t(p[1])<<8)));
}
inline bool valid(std::span<const std::uint8_t> bytes,std::span<const std::uint8_t> config,unsigned expectedRate=rate) noexcept {
    constexpr std::size_t start=12+86;
    if(config.size()!=86||bytes.size()!=start+20+4*frames+4)return false;
    const auto* p=bytes.data();
    if(le32(p)!=0x3252444du||le32(p+4)!=86||le32(p+8)!=1||
       !std::equal(config.begin(),config.end(),bytes.begin()+12)||
       le32(p+start)!=0||le32(p+start+4)!=12+4*frames||le32(p+start+8)!=expectedRate||
       le32(p+start+12)!=10||le32(p+start+16)!=frames||
       crc(bytes.first(bytes.size()-4))!=le32(p+bytes.size()-4))return false;
    for(unsigned i=0;i<frames;++i){
        if(std::abs(int(sample(bytes,2*i))-int(32768*left(i/blockFrames)))>2||
           std::abs(int(sample(bytes,2*i+1))-int(32768*right(i/blockFrames)))>2)return false;
    }
    return true;
}
inline bool playback(std::span<const std::uint8_t> validated,std::span<const float> pcm,unsigned block) noexcept {
    if(validated.size()!=12+86+20+4*frames+4||pcm.size()!=2*blockFrames)return false;
    const auto base=2*(block%blocks)*blockFrames;
    for(unsigned i=0;i<pcm.size();++i)
        if(pcm[i]!=float(sample(validated,base+i))/32768.f)return false;
    return true;
}
}
