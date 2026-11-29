#pragma once
#include "RackSession.hpp"
#include "ParameterDomain.hpp"
#include <string>
namespace retrorack {
struct ParameterDescription { ParameterDomain domain; std::string name,unit; std::vector<std::string> choices; };
struct PresetDescription { std::string name; std::vector<ParameterState> values; };
struct EffectDescription {
    std::array<std::uint8_t,16> type{};
    std::array<std::uint8_t,32> imageHash{};
    std::string name,category;
    std::vector<ParameterDescription> parameters;
    std::vector<PresetDescription> presets;
    ModuleState defaults() const {ModuleState m;m.type=type;m.imageHash=imageHash;for(const auto& p:parameters)if(p.domain.kind!=ParameterKind::trigger)m.parameters.push_back({p.domain.key,p.domain.initial});return m;}
    bool matches(const ModuleState& m) const noexcept {
        if(m.type!=type||m.imageHash!=imageHash)return false;
        std::size_t n=0;
        for(const auto& p:parameters){const auto& d=p.domain;if(d.kind==ParameterKind::trigger)continue;if(n>=m.parameters.size()||m.parameters[n].key!=d.key||!d.accepts(m.parameters[n].value))return false;++n;}
        return n==m.parameters.size();
    }
};
class Backend {
public:
    virtual ~Backend()=default;
    virtual const std::vector<EffectDescription>& effects()const noexcept=0;
    virtual std::shared_ptr<RackModule> create(const ModuleState&,int rate)=0; // control owner only
    virtual bool supportsRate(int rate) const noexcept=0;
    virtual const char* diagnostic() const noexcept {return "";}
    const EffectDescription* find(const ModuleState& m)const noexcept {for(const auto& e:effects())if(e.type==m.type&&e.imageHash==m.imageHash)return &e;return nullptr;}
    bool validates(const ModuleState& m)const noexcept {const auto* e=find(m);return e&&e->matches(m);}
};
}
