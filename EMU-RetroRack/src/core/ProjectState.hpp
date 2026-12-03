#pragma once
#include "AutomationLanes.hpp"
namespace retrorack {
// DAW project wrapper, distinct from portable rack/chain files. V1 and V2
// remain readable. Preserve the exact V2 layout if no lane was ever allocated.
struct ProjectState {
    int width=920,height=600;
    bool bypass=false;
    RackState rack;
    std::vector<std::uint8_t> rackBytes;
    AutomationLanes lanes;
    bool operator==(const ProjectState&)const=default;
};
class ProjectCodec final {
    using Bytes=std::vector<std::uint8_t>;
    static constexpr std::uint32_t v1=0x52525031,v2=0x52525032,v3=0x52525033;
    static bool validSize(std::uint32_t w,std::uint32_t h)noexcept{return w>=740&&w<=1400&&h>=320&&h<=1100;}
    static void put(Bytes& out,std::uint32_t v){for(unsigned i=0;i<4;++i)out.push_back(static_cast<std::uint8_t>(v>>(8*i)));}
    static std::uint32_t get(std::span<const std::uint8_t> b,std::size_t offset)noexcept {
        std::uint32_t v=0;for(unsigned i=0;i<4;++i)v|=std::uint32_t(b[offset+i])<<(8*i);return v;
    }
    static std::uint32_t crc(std::span<const std::uint8_t> bytes)noexcept {
        std::uint32_t c=0xffffffffu;for(auto x:bytes){c^=x;for(int k=0;k<8;++k)c=(c>>1)^((0u-(c&1u))&0xedb88320u);}return ~c;
    }
public:
    static constexpr std::size_t maxBytes=20+65536+AutomationLanes::encodedSize+4;
    static bool encode(int w,int h,bool bypass,std::span<const std::uint8_t> rackBytes,const AutomationLanes& lanes,Bytes& dest)noexcept {
        try{
            if(w<0||h<0||!validSize(static_cast<std::uint32_t>(w),static_cast<std::uint32_t>(h))||rackBytes.size()>65536)return false;
            RackState rack;if(!RackStateCodec::decode(rackBytes,[](const ModuleState&){return true;},rack)||!lanes.valid(rack))return false;
            const bool extended=std::any_of(lanes.lanes().begin(),lanes.lanes().end(),[](const auto& lane){return lane.status!=AutomationLanes::Status::unused;});
            Bytes out;out.reserve(20+rackBytes.size()+(extended?AutomationLanes::encodedSize+4:0));
            put(out,extended?v3:v2);put(out,static_cast<std::uint32_t>(w));put(out,static_cast<std::uint32_t>(h));put(out,bypass?1u:0u);put(out,static_cast<std::uint32_t>(rackBytes.size()));
            out.insert(out.end(),rackBytes.begin(),rackBytes.end());
            if(extended){Bytes extra;if(!lanes.encode(rack,extra))return false;out.insert(out.end(),extra.begin(),extra.end());put(out,crc(out));}
            dest.swap(out);return true;
        }catch(...){return false;}
    }
    static bool decode(std::span<const std::uint8_t> bytes,ProjectState& dest)noexcept {
        try{
            if(bytes.size()<16||bytes.size()>maxBytes)return false;
            const auto magic=get(bytes,0),w=get(bytes,4),h=get(bytes,8);if(!validSize(w,h)||(magic!=v1&&magic!=v2&&magic!=v3))return false;
            const std::size_t header=magic==v1?16:20;if(bytes.size()<header)return false;
            const auto bypass=magic==v1?0u:get(bytes,12),len=get(bytes,header-4);if(bypass>1||!len||len>65536)return false;
            const std::size_t extra=magic==v3?AutomationLanes::encodedSize+4:0;
            if(bytes.size()!=header+len+extra)return false;
            if(magic==v3&&get(bytes,bytes.size()-4)!=crc(bytes.first(bytes.size()-4)))return false;
            ProjectState candidate;candidate.width=static_cast<int>(w);candidate.height=static_cast<int>(h);candidate.bypass=bypass!=0;
            const auto payload=bytes.subspan(header,len);
            if(!RackStateCodec::decode(payload,[](const ModuleState&){return true;},candidate.rack))return false;
            if(magic==v3&&!AutomationLanes::decode(bytes.subspan(header+len,AutomationLanes::encodedSize),candidate.rack,candidate.lanes))return false;
            candidate.rackBytes.assign(payload.begin(),payload.end());dest=std::move(candidate);return true;
        }catch(...){return false;}
    }
};
}
