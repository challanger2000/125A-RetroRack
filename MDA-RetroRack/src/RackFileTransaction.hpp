#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include "ProjectStream.hpp"

namespace mda_rack::rack_file {
inline constexpr std::size_t chunkBytes=64*1024;
// The destination is not touched until the temporary file has been completely
// written, flushed, closed and independently read back. No second project-sized
// allocation. Transaction destruction discards the temporary file on failure.
template<class Transaction>
bool replaceVerified(Transaction& io,std::span<const std::uint8_t> bytes){
    if(bytes.empty()||!io.openWrite())return false;
    for(std::size_t at=0;at<bytes.size();){
        const auto count=std::min(chunkBytes,bytes.size()-at);
        if(!io.write(bytes.subspan(at,count)))return false;
        at+=count;
    }
    if(!io.finishWrite()||!io.openRead(bytes.size()))return false;
    std::array<std::uint8_t,chunkBytes> check;
    for(std::size_t at=0;at<bytes.size();){
        const auto count=std::min(chunkBytes,bytes.size()-at);
        const auto part=std::span(check).first(count);
        if(!io.read(part)||!std::equal(part.begin(),part.end(),bytes.begin()+at))return false;
        at+=count;
    }
    return io.finishRead()&&io.commit();
}
// A file may change after the initial size query. Bound all actual reads by
// that size, reject premature EOF and probe for trailing data. Keep the
// previous destination on any transport/size/allocation failure.
template<class Read>
bool readVerified(Read read,std::int64_t size,std::size_t budget,std::vector<std::uint8_t>& out){
    if(size<=0||budget>project_stream::signedLimit||static_cast<std::uint64_t>(size)>budget)return false;
    std::vector<std::uint8_t> next;
    const auto expected=static_cast<std::size_t>(size);
    if(!project_stream::readAll(read,expected,next)||next.size()!=expected)return false;
    out.swap(next);return true;
}
}
