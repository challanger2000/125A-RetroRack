#include "HostRuntime.hpp"
#include <cstdio>
#include <cstdlib>
#include <limits>
using namespace retrorack;
static void check(bool b,const char* why){if(!b){std::fprintf(stderr,"%s\n",why);std::exit(1);}}
struct Gain final:RackModule{float gain;explicit Gain(const ModuleState& m):RackModule(m.id),gain(m.parameters[0].value){}bool setParameter(std::uint32_t k,float v)noexcept override{if(k!=0)return false;gain=v;return true;}void render(QuantumStream::Block& b)noexcept override{for(auto& x:b)x*=gain;}};
struct TestBackend final:Backend{std::vector<EffectDescription> list;TestBackend(){EffectDescription e;e.type[0]=1;e.imageHash[0]=2;e.name="Gain";e.parameters.push_back({{0,ParameterKind::continuous,0,8,2,0,0},"Gain","",{}});e.presets.push_back({"Triple",{{0,3}}});list.push_back(e);}const std::vector<EffectDescription>& effects()const noexcept override{return list;}std::shared_ptr<RackModule> create(const ModuleState& m,int)override{return std::make_shared<Gain>(m);}bool supportsRate(int rate)const noexcept override{return rate==48000;}};
static bool all(std::span<const float> a,float x){for(float v:a)if(v!=x)return false;return true;}
int main(){TestBackend backend;HostRuntime host(backend,48000);using R=HostRuntime::Result;check(host.append(0)==R::accepted&&host.append(0)==R::accepted,"stopped append");check(host.parameter(1,0,3)==R::accepted,"stopped parameter");std::vector<std::uint8_t> bytes;check(host.save(bytes),"save stopped");HostRuntime fresh(backend,48000);check(fresh.restore(bytes)==R::accepted,"restore");std::array<float,192> l{},r{};l.fill(1);r.fill(-2);fresh.process(l.data(),r.data(),13);fresh.process(l.data()+13,r.data()+13,179);check(all(std::span(l).first(64),0)&&all(std::span(r).first(64),0)&&all(std::span(l).subspan(64),6)&&all(std::span(r).subspan(64),-12),"planar stream latency and PCM");l.fill(1);r.fill(-2);fresh.process(l.data(),r.data(),192,{},true);check(l[0]==1+5*63.f/64&&l[63]==1&&r[63]==-2&&all(std::span(l).subspan(64),1),"latency-aligned bypass ramp");l.fill(1);r.fill(-2);fresh.process(l.data(),r.data(),192,{},false);check(l[0]==1+5.f/64&&l[63]==6&&r[63]==-12,"bypass return");check(fresh.preset(2,0)==R::accepted,"preset");l.fill(1);r.fill(-2);fresh.process(l.data(),r.data(),192);l.fill(1);r.fill(-2);fresh.process(l.data(),r.data(),192);check(all(l,9)&&all(r,-18),"preset planar PCM");// Host override is latched at input quantum start and the serialized value is the host value.
    HostRuntime automated(backend,48000);check(automated.append(0)==R::accepted,"automation fixture");
    std::array<float,192> al{},ar{};al.fill(1);ar.fill(-2);
    automated.process(al.data(),ar.data(),63,{},false,.25f);
    automated.process(al.data()+63,ar.data()+63,129,{},false,.75f);
    check(all(std::span(al).first(64),0)&&all(std::span(al).subspan(64,64),1.25f),"master override latched at input boundary");
    check(al[128]==1.25f+.5f/64&&al[191]==1.75f&&ar[191]==-3.5f,"master override ramp");
    check(automated.save(bytes,.75f),"save host master override");
    HostRuntime reopened(backend,48000);check(reopened.restore(bytes)==R::accepted,"recall host master override");
    al.fill(1);ar.fill(-2);reopened.process(al.data(),ar.data(),192);
    check(all(std::span(al).subspan(64),1.75f)&&all(std::span(ar).subspan(64),-3.5f),"recalled master PCM");
    auto saved=bytes;check(!automated.save(bytes,std::numeric_limits<float>::quiet_NaN())&&bytes==saved,"invalid master save rollback");
    std::puts("host planar stereo, stopped recall, 64-frame delay, bypass and preset PCM PASS");}
