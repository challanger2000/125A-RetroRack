#pragma once
#include "BeatBoxDSP.hpp"
#include <bit>
#include <new>
#include <limits>
#include <utility>
#include <vector>

namespace mda_rack::beatbox_wire {
// BBK1: magic, IEEE float rate, recorded mask, hat/kick/snare lengths,
// followed by exact float32 LE samples (hat, kick, left snare, right snare).
// Enclosing project owns bank identity and CRC; this is a payload codec.
static_assert(sizeof(float)==4&&std::numeric_limits<float>::is_iec559);
inline constexpr std::uint32_t magic=0x314b4242;
inline constexpr std::size_t headerBytes=24;
inline void put32(std::uint8_t* p,std::uint32_t v) noexcept {
    for(unsigned i=0;i<4;++i)p[i]=static_cast<std::uint8_t>(v>>(8*i));
}
inline std::uint32_t get32(const std::uint8_t* p) noexcept {
    std::uint32_t v=0;for(unsigned i=0;i<4;++i)v|=std::uint32_t(p[i])<<(8*i);return v;
}
struct Owned {
    float rate{};
    unsigned recorded{};
    std::vector<float> hats,kicks,snareLeft,snareRight;
    BeatBoxKit view() const noexcept {return {rate,recorded,hats,kicks,snareLeft,snareRight};}
};
// The capture is ready and retained until this serialized reader returns.
// Never access the DSP's mutable arrays from this thread.
inline bool copyCaptured(const BeatBoxCapture& capture,Owned& out) {
    std::vector<uint32_t> words;
    if(!capture.copy(words)||words.size()!=BeatBoxCapture::words)return false;
    const auto rate=std::bit_cast<float>(words[0]);
    const auto mask=words[1],h=words[2],k=words[3],s=words[4];
    if(!validBeatBoxKitShape(rate,mask,h,k,s))return false;
    try {
        Owned next{rate,mask,std::vector<float>(h),std::vector<float>(k),std::vector<float>(s),std::vector<float>(s)};
        unsigned channel=0;
        for(auto* samples:{&next.hats,&next.kicks,&next.snareLeft,&next.snareRight}){
            const auto base=BeatBoxCapture::offsets[channel++];
            for(std::size_t i=0;i<samples->size();++i){
                const auto value=std::bit_cast<float>(words[base+i]);
                if(!std::isfinite(value))return false;
                (*samples)[i]=value;
            }
        }
        out=std::move(next);return true;
    }catch(const std::bad_alloc&){return false;}
}
inline bool encode(BeatBoxKit kit,std::size_t budget,std::vector<std::uint8_t>& out) {
    if(!validBeatBoxKit(kit))return false;
    const auto size=headerBytes+4*(kit.hats.size()+kit.kicks.size()+2*kit.snareLeft.size());
    if(size>budget)return false;
    try {
        std::vector<std::uint8_t> next(size);
        put32(next.data(),magic);put32(next.data()+4,std::bit_cast<std::uint32_t>(kit.rate));
        put32(next.data()+8,kit.recorded);put32(next.data()+12,std::uint32_t(kit.hats.size()));
        put32(next.data()+16,std::uint32_t(kit.kicks.size()));put32(next.data()+20,std::uint32_t(kit.snareLeft.size()));
        std::size_t offset=headerBytes;
        for(auto samples:{kit.hats,kit.kicks,kit.snareLeft,kit.snareRight})
            for(float value:samples){put32(next.data()+offset,std::bit_cast<std::uint32_t>(value));offset+=4;}
        out.swap(next);return true;
    }catch(const std::bad_alloc&){return false;}
}
inline bool decode(std::span<const std::uint8_t> bytes,Owned& out) {
    if(bytes.size()<headerBytes||get32(bytes.data())!=magic)return false;
    const auto rate=std::bit_cast<float>(get32(bytes.data()+4));
    const auto recorded=get32(bytes.data()+8),h=get32(bytes.data()+12),k=get32(bytes.data()+16),s=get32(bytes.data()+20);
    if(!validBeatBoxKitShape(rate,recorded,h,k,s)||bytes.size()!=headerBytes+4*(std::size_t(h)+k+2*std::size_t(s)))return false;
    // Validate all sample bits before allocating or modifying the destination.
    for(std::size_t offset=headerBytes;offset<bytes.size();offset+=4)
        if(!std::isfinite(std::bit_cast<float>(get32(bytes.data()+offset))))return false;
    try {
        Owned next{rate,recorded,std::vector<float>(h),std::vector<float>(k),std::vector<float>(s),std::vector<float>(s)};
        std::size_t offset=headerBytes;
        for(auto* samples:{&next.hats,&next.kicks,&next.snareLeft,&next.snareRight})
            for(auto& value:*samples){value=std::bit_cast<float>(get32(bytes.data()+offset));offset+=4;}
        out=std::move(next);return true;
    }catch(const std::bad_alloc&){return false;}
}
}
