#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <new>
#include <span>
#include <vector>

namespace mda_rack::project_stream {
// Non-audio-thread transport only. The caller supplies the actual project
// byte budget; this does not establish a total process memory budget.
enum class StreamStatus { ok, eof, error };
struct Transfer { StreamStatus status; std::int32_t count; };
inline constexpr std::size_t chunkBytes=32768;
inline constexpr std::size_t signedLimit=std::numeric_limits<std::int32_t>::max();

// The read callback returns the SDK status and actual byte count translated
// to Transfer. SDK FileStream can return kResultFalse with valid final
// partial bytes. Consume those bytes, then confirm zero-byte termination.
// A short successful read is not EOF. Only publish on success.
template<class Read>
bool readAll(Read read,std::size_t budget,std::vector<std::uint8_t>& out) {
    if(budget==0||budget>signedLimit)return false;
    try {
        std::vector<std::uint8_t> next;
        std::array<std::uint8_t,chunkBytes> scratch;
        for(;;){
            // At the exact budget, probe one byte without growing the buffer.
            const auto remaining=budget-next.size();
            const auto requested=static_cast<std::int32_t>(remaining?std::min(chunkBytes,remaining):1u);
            const auto r=read(scratch.data(),requested);
            if(r.count<0||r.count>requested||
               (r.status!=StreamStatus::ok&&r.status!=StreamStatus::eof))return false;
            if(r.count==0){
                if(next.empty())return false;
                out.swap(next);return true;
            }
            const auto received=static_cast<std::size_t>(r.count);
            if(received>remaining)return false;
            const auto required=next.size()+received;
            if(required>next.capacity()){
                const auto growth=next.capacity()+std::min(next.capacity(),budget-next.capacity());
                next.reserve(std::max(required,growth));
            }
            next.insert(next.end(),scratch.begin(),scratch.begin()+r.count);
        }
    } catch(const std::bad_alloc&) {return false;}
}

// Preserve the existing MDA strict-write contract: every chunk must be
// fully accepted. The host stream may contain a partial prefix on
// failure; callers must propagate failure and not claim a committed save.
template<class Write>
bool writeAll(Write write,std::span<const std::uint8_t> bytes,std::size_t budget) {
    if(bytes.empty()||budget>signedLimit||bytes.size()>budget)return false;
    std::size_t offset=0;
    while(offset<bytes.size()){
        const auto requested=static_cast<std::int32_t>(std::min(chunkBytes,bytes.size()-offset));
        const auto r=write(bytes.data()+offset,requested);
        if(r.status!=StreamStatus::ok||r.count!=requested)return false;
        offset+=static_cast<std::size_t>(r.count);
    }
    return true;
}
}
