#pragma once
#include "ProjectState.hpp"
#include <string_view>
namespace retrorack {
// Non-RT, bounded VST3 state transport. Only the exact empty private trailer
// produced by the pinned JUCE wrapper is accepted; legacy raw RRP1/2/3 works.
class ProjectStream final {
    static constexpr std::string_view marker="JUCEPrivateData";
public:
    static constexpr std::size_t trailerBytes=16+marker.size();
    static constexpr std::size_t maxBytes=ProjectCodec::maxBytes+trailerBytes;
    static std::span<const std::uint8_t> payload(std::span<const std::uint8_t> bytes)noexcept {
        ProjectState state;
        if(ProjectCodec::decode(bytes,state))return bytes;
        if(bytes.size()<=trailerBytes)return {};
        const auto trailer=bytes.last(trailerBytes);
        if(!std::all_of(trailer.begin(),trailer.begin()+16,[](auto x){return x==0;})||
           !std::equal(marker.begin(),marker.end(),trailer.begin()+16))return {};
        auto raw=bytes.first(bytes.size()-trailerBytes);
        return ProjectCodec::decode(raw,state)?raw:std::span<const std::uint8_t>{};
    }
    template<class Read,class Restore>
    static bool read(Read&& read,Restore&& restore)noexcept {
        try{
            std::vector<std::uint8_t> bytes;
            std::array<std::uint8_t,4096> chunk{};
            while(true){
                const auto request=static_cast<int>(std::min(chunk.size(),maxBytes+1-bytes.size()));
                int received=0;
                if(!read(chunk.data(),request,received)||received<0||received>request)return false;
                if(!received)break;
                bytes.insert(bytes.end(),chunk.begin(),chunk.begin()+received);
                if(bytes.size()>maxBytes)return false;
            }
            const auto raw=payload(bytes);
            return !raw.empty()&&restore(raw);
        }catch(...){return false;}
    }
    template<class Write>
    static bool write(std::span<std::uint8_t> bytes,Write&& write)noexcept {
        if(bytes.empty()||bytes.size()>maxBytes)return false;
        int written=0;const auto expected=static_cast<int>(bytes.size());
        try{return write(bytes.data(),expected,written)&&written==expected;}catch(...){return false;}
    }
};
}
