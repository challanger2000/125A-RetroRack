#pragma once
#include <cstddef>
#include <cstdio>
#include <vector>

namespace allocation_oracle {
// MSVC STL 17.14 xmemory manually aligns non-overaligned vector
// allocations >= 4096 bytes to 32 bytes; operator new sees the raw request.
// This is allocator bookkeeping, not a second PCM buffer.
constexpr std::size_t msvcRequest(std::size_t payload,std::size_t pointerBytes,bool debug) noexcept {
    return payload<4096?payload:payload+31+(debug?2:1)*pointerBytes;
}
static_assert(msvcRequest(4095,8,false)==4095);
static_assert(msvcRequest(4096,8,false)==4135);
static_assert(msvcRequest(4096,8,true)==4143);
constexpr std::size_t vectorRequest(std::size_t payload) noexcept {
#if defined(_MSVC_STL_VERSION) && (defined(_M_IX86) || defined(_M_X64))
#ifdef _DEBUG
    return msvcRequest(payload,sizeof(void*),true);
#else
    return msvcRequest(payload,sizeof(void*),false);
#endif
#else
    return payload;
#endif
}
inline bool matches(std::size_t calls,std::size_t rawBytes,std::size_t payload) noexcept {
    const auto expectedCalls=payload?1u:0u;
    const auto expectedBytes=vectorRequest(payload);
    if(calls==expectedCalls&&rawBytes==expectedBytes)return true;
    std::fprintf(stderr,"allocation mismatch: payload=%zu calls=%zu expected=%u rawBytes=%zu expected=%zu\n",payload,calls,expectedCalls,rawBytes,expectedBytes);
    return false;
}
}
