#pragma once
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

namespace retrorack {
// Non-realtime value model. IDs survive reorder; never derive them from positions.
struct ParameterState {
    std::uint32_t key{};
    float value{}; // exact original value, not normalized host value
    bool operator==(const ParameterState&) const = default;
};
inline constexpr std::uint32_t maxPresetOrigin=512; // catalog limit, 0 means no recorded origin
struct ModuleState {
    std::uint64_t id{};
    std::array<std::uint8_t,16> type{};
    std::array<std::uint8_t,32> imageHash{};
    bool bypass{}, collapsed{};
    std::vector<ParameterState> parameters;
    std::uint32_t presetOrigin{}; // 1-based original factory preset; presentation metadata only
    bool operator==(const ModuleState&) const = default;
};
struct RackState {
    std::uint64_t nextId = 1;
    float masterWet = 1.0f;
    std::vector<ModuleState> modules;
    bool operator==(const RackState&) const = default;
};
class RackStateCodec final {
    using Bytes = std::vector<std::uint8_t>;
    static constexpr std::size_t maxModules = 64, maxParameters = 64;
    static constexpr std::size_t maxBytes = 28 + maxModules*(64 + maxParameters*8);
    template<class T> static void put(Bytes& out, T n) {
        for (std::size_t i=0;i<sizeof(T);++i) out.push_back(static_cast<std::uint8_t>(n>>(i*8)));
    }
    struct Reader {
        std::span<const std::uint8_t> data;
        std::size_t pos{};
        template<class T> bool get(T& n) noexcept {
            if (data.size()-pos<sizeof(T)) return false;
            n=0;
            for(std::size_t i=0;i<sizeof(T);++i) n|=static_cast<T>(data[pos++])<<(i*8);
            return true;
        }
        template<std::size_t N> bool get(std::array<std::uint8_t,N>& a) noexcept {
            if(data.size()-pos<N) return false;
            for(auto& x:a) x=data[pos++];
            return true;
        }
    };
    static std::uint32_t crc(std::span<const std::uint8_t> data) noexcept {
        std::uint32_t c=0xffffffffu;
        for(auto x:data){ c^=x; for(int k=0;k<8;++k) c=(c>>1)^((0u-(c&1u))&0xedb88320u); }
        return ~c;
    }
    template<class A> static bool nonzero(const A& a) noexcept { for(auto x:a) if(x) return true; return false; }
public:
    // Catalog must validate exact type, image identity, keys, ranges, enumeration
    // and completeness, rejecting triggers as persistent values. No fallback.
    template<class Catalog> static bool valid(const RackState& state,const Catalog& catalog) {
        if(!state.nextId || !std::isfinite(state.masterWet) || state.masterWet<0 || state.masterWet>1 || state.modules.size()>maxModules) return false;
        for(std::size_t i=0;i<state.modules.size();++i){
            const auto& m=state.modules[i];
            if(!m.id || m.id>=state.nextId || !nonzero(m.type) || !nonzero(m.imageHash) || m.parameters.size()>maxParameters || m.presetOrigin>maxPresetOrigin) return false;
            for(std::size_t j=0;j<i;++j) if(state.modules[j].id==m.id) return false;
            for(std::size_t j=0;j<m.parameters.size();++j){
                const auto& p=m.parameters[j];
                if(!std::isfinite(p.value) || (j && m.parameters[j-1].key>=p.key)) return false;
            }
            if(!catalog(m)) return false;
        }
        return true;
    }
    template<class Catalog> static bool encode(const RackState& s,const Catalog& catalog,Bytes& dest) {
        try {
            if(!valid(s,catalog)) return false;
            Bytes out;
            bool hasOrigin=false;for(const auto& m:s.modules)hasOrigin|=m.presetOrigin!=0;
            // V2 uses formerly reserved flag bits, without changing record size.
            // Emit the legacy V1 bytes exactly when no origin is recorded.
            put(out,0x31525241u); put(out,hasOrigin?2u:1u); put(out,s.nextId); put(out,std::bit_cast<std::uint32_t>(s.masterWet));
            put(out,static_cast<std::uint32_t>(s.modules.size()));
            for(const auto& m:s.modules){
                put(out,m.id); out.insert(out.end(),m.type.begin(),m.type.end()); out.insert(out.end(),m.imageHash.begin(),m.imageHash.end());
                put(out,static_cast<std::uint32_t>(m.bypass)|(static_cast<std::uint32_t>(m.collapsed)<<1)|(m.presetOrigin<<2));
                put(out,static_cast<std::uint32_t>(m.parameters.size()));
                for(const auto& p:m.parameters){put(out,p.key);put(out,std::bit_cast<std::uint32_t>(p.value));}
            }
            put(out,crc(out)); dest.swap(out); return true;
        } catch(...) {return false;}
    }
    template<class Catalog> static bool decode(std::span<const std::uint8_t> bytes,const Catalog& catalog,RackState& dest) {
        try {
            if(bytes.size()<28 || bytes.size()>maxBytes) return false;
            auto payload=bytes.first(bytes.size()-4);
            Reader checksum{bytes.last(4)}; std::uint32_t expected{};
            if(!checksum.get(expected) || expected!=crc(payload)) return false;
            Reader r{payload}; RackState s; std::uint32_t magic{},version{},wet{},count{};
            if(!r.get(magic)||magic!=0x31525241u||!r.get(version)||(version!=1&&version!=2)||!r.get(s.nextId)||!r.get(wet)||!r.get(count)||count>maxModules) return false;
            s.masterWet=std::bit_cast<float>(wet);
            s.modules.reserve(count);
            for(std::uint32_t i=0;i<count;++i){
                ModuleState m;std::uint32_t flags{},n{};
                if(!r.get(m.id)||!r.get(m.type)||!r.get(m.imageHash)||!r.get(flags)||(version==1&&flags>3)||(version==2&&(flags>>2)>maxPresetOrigin)||!r.get(n)||n>maxParameters) return false;
                m.bypass=(flags&1u)!=0; m.collapsed=(flags&2u)!=0; m.presetOrigin=flags>>2;
                m.parameters.reserve(n);
                for(std::uint32_t j=0;j<n;++j){ParameterState p;std::uint32_t bits{};if(!r.get(p.key)||!r.get(bits))return false;p.value=std::bit_cast<float>(bits);m.parameters.push_back(p);}
                s.modules.push_back(std::move(m));
            }
            if(r.pos!=payload.size()||!valid(s,catalog)) return false;
            dest=std::move(s);return true;
        } catch(...) {return false;}
    }
};
} // namespace retrorack
