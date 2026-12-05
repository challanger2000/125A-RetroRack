// Audit-only strengthened copy; no change to the primary regression yet.
#pragma once
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <span>

namespace beatbox_host_oracle {
using Bytes=std::span<const std::uint8_t>;
inline constexpr unsigned blockFrames=128, blocks=8, frames=blocks*blockFrames;
inline constexpr float left(unsigned voice,unsigned block) noexcept {return float(voice+1)/8.f+float(block/2)/32.f;}
inline constexpr float right(unsigned voice,unsigned block) noexcept {return -.5f*left(voice,block);}
inline constexpr float sample(unsigned channel,unsigned block) noexcept {
    return channel<2?.5f*(left(channel,block)+right(channel,block)):channel==2?left(2,block):right(2,block);
}
inline std::uint32_t word(const std::uint8_t* p) noexcept {
    return std::uint32_t(p[0])|std::uint32_t(p[1])<<8|std::uint32_t(p[2])<<16|std::uint32_t(p[3])<<24;
}
inline std::uint32_t crc(Bytes bytes) noexcept {
    std::uint32_t c=0xffffffffu;
    for(auto byte:bytes){c^=byte;for(unsigned i=0;i<8;++i)c=(c>>1)^((c&1)?0xedb88320u:0u);}
    return ~c;
}
struct Kit {
    Bytes payload;
    unsigned length{};
    float at(unsigned channel,unsigned i) const noexcept {
        return i<length?std::bit_cast<float>(word(payload.data()+24+4*(channel*length+i))):0.f;
    }
};
// Independent parser for this single-bank recording fixture, not a general
// project reader. Enforce exact config, bank, type, lengths, CRC and PCM.
inline bool inspect(Bytes state,Bytes config,float rate,Kit& out) noexcept {
    if(rate!=48000.f&&rate!=96000.f)return false;
    const unsigned n=rate==48000.f?frames:2*frames;
    constexpr std::size_t start=12+86;
    if(config.size()!=86||state.size()!=start+8+24+16*n+4)return false;
    const auto* p=state.data();
    if(word(p)!=0x3352444du||word(p+4)!=86||word(p+8)!=1||
       !std::equal(config.begin(),config.end(),state.begin()+12)||word(p+start)!=0||
       word(p+start+4)!=24+16*n||crc(state.first(state.size()-4))!=word(p+state.size()-4))return false;
    auto payload=state.subspan(start+8,24+16*n);
    p=payload.data();
    if(word(p)!=0x314b4242u||word(p+4)!=std::bit_cast<std::uint32_t>(rate)||word(p+8)!=7||
       word(p+12)!=n||word(p+16)!=n||word(p+20)!=n)return false;
    Kit kit{payload,n};
    for(unsigned ch=0;ch<4;++ch){
        for(unsigned i=0;i<n;++i){
            auto value=kit.at(ch,i);
            if(!std::isfinite(value))return false;
            if(rate==48000.f&&value!=sample(ch,i/blockFrames))return false;
        }
        if(rate==96000.f)for(unsigned b=0;b<blocks;b+=2){
            // Interior of a constant plateau, away from either sinc edge.
            if(std::abs(kit.at(ch,2*(b+1)*blockFrames)-sample(ch,b))>1.e-6f)return false;
        }
    }
    out=kit;return true;
}
inline bool playback(const Kit& kit,std::span<const float> pcm,unsigned first) noexcept {
    if(pcm.size()!=2*blockFrames)return false;
    constexpr float gain=1.0001f;
    for(unsigned i=0;i<blockFrames;++i){
        if(!std::isfinite(pcm[2*i])||!std::isfinite(pcm[2*i+1]))return false;
        const auto j=first+i+1;
        float drums=gain*kit.at(0,j);drums+=gain*kit.at(1,j);
        if(std::abs(pcm[2*i]-(drums+gain*kit.at(2,j)))>1.e-6f||
           std::abs(pcm[2*i+1]-(drums+gain*kit.at(3,j)))>1.e-6f)return false;
    }
    return true;
}
}
