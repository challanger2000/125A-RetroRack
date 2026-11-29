#pragma once
#include "RackState.hpp"
#include <optional>
#include <algorithm>
namespace retrorack {
// Fixed host IDs refer to slots, never to the rack's current row. A slot is
// explicitly assigned once per project; retired slots remain inert forever.
struct LaneIdentity {
    std::uint64_t moduleId{};
    std::array<std::uint8_t,16> type{};
    std::array<std::uint8_t,32> imageHash{};
    std::uint32_t key{};
    bool operator==(const LaneIdentity&) const = default;
};
class AutomationLanes final {
public:
    static constexpr std::size_t capacity=144;
    enum class Status:std::uint8_t { unused, active, retired };
    struct Lane { Status status{}; LaneIdentity identity{}; bool operator==(const Lane&)const=default; };
    using Bytes=std::vector<std::uint8_t>;
    const auto& lanes()const noexcept{return lanes_;}
    bool operator==(const AutomationLanes&)const=default;
    static bool matches(const LaneIdentity& id,const ModuleState& m)noexcept {
        return id.moduleId && id.moduleId==m.id && id.type==m.type && id.imageHash==m.imageHash &&
            std::any_of(m.parameters.begin(),m.parameters.end(),[&](const auto& p){return p.key==id.key;});
    }
    static bool present(const LaneIdentity& id,const RackState& state)noexcept {
        return std::any_of(state.modules.begin(),state.modules.end(),[&](const auto& m){return matches(id,m);});
    }
    std::optional<std::size_t> find(const LaneIdentity& id)const noexcept {
        for(std::size_t i=0;i<capacity;++i)if(lanes_[i].status==Status::active&&lanes_[i].identity==id)return i;
        return {};
    }
    std::optional<std::size_t> bind(const LaneIdentity& id,const RackState& state)noexcept {
        if(!present(id,state))return {};
        if(auto existing=find(id))return existing;
        for(std::size_t i=0;i<capacity;++i)if(lanes_[i].status==Status::unused){lanes_[i]={Status::active,id};return i;}
        return {};
    }
    void retire(std::size_t i)noexcept {if(i<capacity&&lanes_[i].status==Status::active)lanes_[i]={Status::retired,{}};}
    void retireMissing(const RackState& state)noexcept {
        for(std::size_t i=0;i<capacity;++i)if(lanes_[i].status==Status::active&&!present(lanes_[i].identity,state))retire(i);
    }
    // Chain files contain rack contents, not DAW automation. Even identical
    // numeric IDs and type/hash may belong to a different imported chain.
    void retireAll()noexcept {for(std::size_t i=0;i<capacity;++i)retire(i);}
    bool valid(const RackState& state)const noexcept {
        for(std::size_t i=0;i<capacity;++i){const auto& lane=lanes_[i];
            if(lane.status==Status::active){
                if(!present(lane.identity,state))return false;
                for(std::size_t j=0;j<i;++j)if(lanes_[j].status==Status::active&&lanes_[j].identity==lane.identity)return false;
            }else if((lane.status!=Status::unused&&lane.status!=Status::retired)||lane.identity!=LaneIdentity{})return false;
        }
        return true;
    }
    // Fixed-width little-endian extension, separate from existing chain codec.
    static constexpr std::size_t encodedSize=12+capacity*61;
    bool encode(const RackState& state,Bytes& dest)const noexcept {
        try{if(!valid(state))return false;Bytes bytes;bytes.reserve(encodedSize);
            put(bytes,0x31414c52u);put(bytes,static_cast<std::uint32_t>(capacity));
            for(const auto& lane:lanes_){bytes.push_back(static_cast<std::uint8_t>(lane.status));const auto& id=lane.identity;
                put(bytes,id.moduleId);bytes.insert(bytes.end(),id.type.begin(),id.type.end());bytes.insert(bytes.end(),id.imageHash.begin(),id.imageHash.end());put(bytes,id.key);}
            put(bytes,crc(bytes));dest.swap(bytes);return true;
        }catch(...){return false;}
    }
    static bool decode(std::span<const std::uint8_t> bytes,const RackState& state,AutomationLanes& dest)noexcept {
        if(bytes.size()!=encodedSize)return false;
        std::size_t pos=0;std::uint32_t magic{},count{},checksum{};
        if(!get(bytes,pos,magic)||magic!=0x31414c52u||!get(bytes,pos,count)||count!=capacity)return false;
        AutomationLanes candidate;
        for(auto& lane:candidate.lanes_){lane.status=static_cast<Status>(bytes[pos++]);auto& id=lane.identity;
            if(!get(bytes,pos,id.moduleId))return false;
            for(auto& x:id.type)x=bytes[pos++];
            for(auto& x:id.imageHash)x=bytes[pos++];
            if(!get(bytes,pos,id.key))return false;
        }
        if(!get(bytes,pos,checksum)||pos!=bytes.size()||checksum!=crc(bytes.first(bytes.size()-4))||!candidate.valid(state))return false;
        dest=candidate;return true;
    }
private:
    std::array<Lane,capacity> lanes_{};
    template<class T>static void put(Bytes& out,T value){for(std::size_t i=0;i<sizeof(T);++i)out.push_back(static_cast<std::uint8_t>(value>>(i*8)));}
    template<class T>static bool get(std::span<const std::uint8_t> bytes,std::size_t& pos,T& value)noexcept {
        if(bytes.size()-pos<sizeof(T))return false;
        value=0;for(std::size_t i=0;i<sizeof(T);++i)value|=static_cast<T>(bytes[pos++])<<(i*8);return true;
    }
    static std::uint32_t crc(std::span<const std::uint8_t> bytes)noexcept {
        std::uint32_t c=0xffffffffu;for(auto x:bytes){c^=x;for(int k=0;k<8;++k)c=(c>>1)^((0u-(c&1u))&0xedb88320u);}return ~c;
    }
};
}
