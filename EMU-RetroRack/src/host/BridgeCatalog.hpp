#pragma once
#include "Backend.hpp"
#include <stdexcept>
namespace retrorack::bridge {
// Versioned, generic data-only provider catalog. No effect-specific data.
class Reader {
    std::span<const std::uint8_t> bytes_;std::size_t pos_=0;
public:
    explicit Reader(std::span<const std::uint8_t> bytes):bytes_(bytes){}
    std::span<const std::uint8_t> take(std::size_t n){if(n>bytes_.size()-pos_)throw std::runtime_error("truncated catalog");auto v=bytes_.subspan(pos_,n);pos_+=n;return v;}
    std::uint32_t u(){auto b=take(4);return std::uint32_t(b[0])|(std::uint32_t(b[1])<<8)|(std::uint32_t(b[2])<<16)|(std::uint32_t(b[3])<<24);}
    float f(){return std::bit_cast<float>(u());}
    std::string str(){auto n=u();if(n>1024)throw std::runtime_error("oversize catalog string");auto b=take(n);if(b.empty())return {};for(auto c:b)if(!c)throw std::runtime_error("catalog string contains NUL");return {reinterpret_cast<const char*>(b.data()),b.size()};}
    bool complete()const{return pos_==bytes_.size();}
};
inline std::vector<EffectDescription> parseCatalog(std::span<const std::uint8_t> bytes){
    if(bytes.size()<8||bytes.size()>1048576)throw std::runtime_error("catalog size");
    Reader r(bytes);if(r.u()!=0x31435252u)throw std::runtime_error("catalog version");auto count=r.u();if(!count||count>128)throw std::runtime_error("catalog effect count");
    std::vector<EffectDescription> effects;effects.reserve(count);
    for(std::uint32_t i=0;i<count;++i){EffectDescription e;auto id=r.take(16);std::copy(id.begin(),id.end(),e.type.begin());auto hash=r.take(32);std::copy(hash.begin(),hash.end(),e.imageHash.begin());
        if(std::all_of(id.begin(),id.end(),[](auto v){return v==0;})||std::all_of(hash.begin(),hash.end(),[](auto v){return v==0;}))throw std::runtime_error("catalog identity");
        for(const auto& old:effects)if(e.type==old.type)throw std::runtime_error("duplicate type");
        e.name=r.str();e.category=r.str();if(e.name.empty()||e.category.empty())throw std::runtime_error("catalog name");auto n=r.u();if(n>64)throw std::runtime_error("catalog parameter count");
        for(std::uint32_t j=0;j<n;++j){ParameterDescription p;auto& d=p.domain;d.key=r.u();auto kind=r.u();if(kind>2)throw std::runtime_error("catalog parameter kind");d.kind=static_cast<ParameterKind>(kind);d.minimum=r.f();d.maximum=r.f();d.initial=r.f();d.step=r.f();d.choices=r.u();
            if(!d.valid()||(j&&e.parameters.back().domain.key>=d.key))throw std::runtime_error("catalog parameter domain");
            p.name=r.str();p.unit=r.str();if(p.name.empty())throw std::runtime_error("catalog parameter name");auto choices=r.u();if(choices>256)throw std::runtime_error("catalog choice count");
            for(std::uint32_t k=0;k<choices;++k)p.choices.push_back(r.str());
            // Some providers attach legacy display labels to scalar controls;
            // only choice controls use those labels. Require exact enum count.
            if(d.kind==ParameterKind::choice&&choices!=d.choices)throw std::runtime_error("catalog choice labels");
            e.parameters.push_back(std::move(p));}
        auto np=r.u();if(np>512)throw std::runtime_error("catalog preset count");for(std::uint32_t p=0;p<np;++p){PresetDescription preset;preset.name=r.str();auto nv=r.u();if(preset.name.empty()||nv>64)throw std::runtime_error("catalog preset fields");for(std::uint32_t k=0;k<nv;++k)preset.values.push_back({r.u(),r.f()});auto m=e.defaults();m.parameters=preset.values;if(!e.matches(m))throw std::runtime_error("catalog preset invalid");e.presets.push_back(std::move(preset));}
        if(!e.matches(e.defaults()))throw std::runtime_error("catalog defaults invalid");
        effects.push_back(std::move(e));}
    if(!r.complete())throw std::runtime_error("trailing catalog bytes");
    return effects;
}
}
