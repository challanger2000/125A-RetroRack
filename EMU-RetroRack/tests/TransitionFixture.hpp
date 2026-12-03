#pragma once
#include "Backend.hpp"
#include <functional>
namespace retrorack::test {
struct TransitionFixture;
struct TransitionModule final:RackModule {
    TransitionFixture& fixture;
    float gain;
    TransitionModule(const ModuleState& m,TransitionFixture& f):RackModule(m.id),fixture(f),gain(m.parameters[0].value){}
    bool setParameter(std::uint32_t key,float v)noexcept override;
    void render(QuantumStream::Block& pcm)noexcept override;
};
struct TransitionFixture final:Backend {
    std::vector<EffectDescription> list;
    std::function<bool()> onSetter;
    std::function<void()> onRender;
    TransitionFixture(){EffectDescription e;e.type[0]=1;e.imageHash[0]=2;e.name="Gain";e.parameters.push_back({{1,ParameterKind::continuous,0,8,2,0,0},"Gain","",{}});e.presets.push_back({"Three",{{1,3}}});list.push_back(e);}
    const std::vector<EffectDescription>& effects()const noexcept override{return list;}
    std::shared_ptr<RackModule> create(const ModuleState& m,int)override{return std::make_shared<TransitionModule>(m,*this);}
    bool supportsRate(int rate)const noexcept override{return rate==48000;}
};
inline bool TransitionModule::setParameter(std::uint32_t key,float v)noexcept {
    if(key!=1)return false;
    if(id()==1&&fixture.onSetter){auto callback=std::exchange(fixture.onSetter,{});if(!callback())return false;}
    gain=v;return true;
}
inline void TransitionModule::render(QuantumStream::Block& pcm)noexcept {
    for(auto& x:pcm)x*=gain;
    if(id()==1&&fixture.onRender){auto callback=std::exchange(fixture.onRender,{});callback();}
}
}
