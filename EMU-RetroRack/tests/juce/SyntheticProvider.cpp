#include "Provider.hpp"
#include <stdexcept>
namespace retrorack::plugin {
namespace {
class TestModule final:public RackModule{
    float gain_;
    unsigned triggers_=0;
    const bool observeTempo_;float bpm_=120.f;
public:
    explicit TestModule(const ModuleState& m,bool observeTempo):RackModule(m.id),gain_(m.parameters.at(0).value),observeTempo_(observeTempo){}
    bool setParameter(std::uint32_t key,float v)noexcept override{if(key!=0||!std::isfinite(v)||v<0||v>8)return false;gain_=v;return true;}
    bool trigger(std::uint32_t key)noexcept override{if(key!=1)return false;++triggers_;return true;}
    void setTempo(float bpm)noexcept override{bpm_=bpm;}
    bool resetDSP()noexcept override{triggers_=0;return true;}
    void render(QuantumStream::Block& b)noexcept override{for(auto& x:b)x=x*gain_*(observeTempo_?bpm_/60.f:1.f)+static_cast<float>(triggers_);}
};
class TestBackend final:public Backend{
    std::vector<EffectDescription> list_;
    const bool observeTempo_;
public:
    explicit TestBackend(bool observeTempo=false):observeTempo_(observeTempo){EffectDescription e;e.type[0]=1;e.imageHash[0]=2;e.name="Synthetic Gain (TEST ONLY)";e.category="Test";
        e.parameters.push_back({{0,ParameterKind::continuous,0,8,2,0,0},"Gain","",{}});e.parameters.push_back({{1,ParameterKind::trigger,0,1,0,0,0},"Trigger","",{}});e.presets.push_back({"Triple",{{0,3}}});list_.push_back(std::move(e));}
    const std::vector<EffectDescription>& effects()const noexcept override{return list_;}
    bool supportsRate(int r)const noexcept override{return r==44100||r==48000||r==96000;}
    std::shared_ptr<RackModule> create(const ModuleState& m,int rate)override{if(!supportsRate(rate)||!validates(m))throw std::runtime_error("invalid synthetic state");return std::make_shared<TestModule>(m,observeTempo_);}
};
}
std::unique_ptr<Backend> createSyntheticTestBackend(){return std::make_unique<TestBackend>();}
std::unique_ptr<Backend> createTempoTestBackend(){return std::make_unique<TestBackend>(true);}
#if RETRO_SYNTHETIC_BACKEND
std::unique_ptr<Backend> createBackend(){return createSyntheticTestBackend();}
#endif
}
