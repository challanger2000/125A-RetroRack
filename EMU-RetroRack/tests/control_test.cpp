#include "RackCore.hpp"
#include <cstdio>
#include <cstdlib>
#include <limits>
using namespace retrorack;
static void check(bool b,const char* why){if(!b){std::fprintf(stderr,"%s\n",why);std::exit(1);}}
struct Effect final: RackModule {
    float mul=1, add=0; unsigned writes=0;
    Effect(std::uint64_t id,float m,float a):RackModule(id),mul(m),add(a){}
    bool setParameter(std::uint32_t key,float v) noexcept override {
        if(key!=4 || v<0 || v>8 || !std::isfinite(v))return false;
        mul=v;++writes;return true;
    }
    void render(QuantumStream::Block& b) noexcept override { for(auto& x:b)x=x*mul+add; }
};
static void submit(RackCore& r,std::initializer_list<RackEntry> entries){auto g=std::make_unique<RackGraph>();g->entries=entries;check(r.submit(g)==RackCore::Submit::accepted,"submit");}
static auto run(RackCore& r,std::span<const ControlPoint> controls={}){QuantumStream::Block b;b.fill(1);auto report=r.renderQuantum(b,controls);return std::pair{b,report};}
static bool all(const QuantumStream::Block& b,float x){for(float s:b)if(s!=x)return false;return true;}
int main(){
    RackCore r;auto a=std::make_shared<Effect>(1,2.f,0.f),b=std::make_shared<Effect>(2,1.f,3.f);submit(r,{{a},{b}});
    std::array<ControlPoint,2> initial{{{1,1,4,4},{1,1,4,5}}};auto [pcm,report]=run(r,initial);check(all(pcm,8)&&report.accepted==2&&a->writes==2,"first quantum ordered controls");r.collect();
    std::array<ControlPoint,5> invalid{{{1,1,7,3},{1,3,4,3},{1,2,4,9},{1,1,4,std::numeric_limits<float>::quiet_NaN()},{0,1,4,3}}};auto bad=run(r,invalid);check(all(bad.first,8)&&bad.second.rejected==5&&a->writes==2&&b->writes==0,"invalid events mutate DSP");
    submit(r,{{b},{a}});std::array<ControlPoint,1> future{{{2,1,4,2}}};auto fade=run(r,future);check(fade.second.rejected==1&&fade.first[126]==1&&a->writes==2,"future generation prematurely applied");
    std::array<ControlPoint,2> reorder{{{1,1,4,7},{2,1,4,3}}};auto newGraph=run(r,reorder);check(newGraph.second.accepted==1&&newGraph.second.rejected==1&&newGraph.first[126]==12&&a->writes==3&&b->writes==0,"reorder routes to stable instance");
    check(all(run(r).first,12),"settled order");r.collect();
    std::vector<ControlPoint> many(RackCore::maxControlPoints+1,{2,1,4,1});auto over=run(r,many);check(over.second.overBudget&&over.second.rejected==many.size()&&all(over.first,12)&&a->writes==3,"overbudget must not touch DSP");
    many.pop_back();auto at=run(r,many);check(at.second.accepted==many.size()&&all(at.first,4)&&a->writes==3+many.size(),"valid max batch");
    auto fresh=std::make_shared<Effect>(1,2.f,0.f);submit(r,{{fresh}});run(r);std::array<ControlPoint,1> stale{{{2,1,4,7}}};auto replacement=run(r,stale);check(replacement.first[126]==2&&replacement.second.rejected==1&&fresh->writes==0,"stale generation on restored ID");
    std::puts("control generation, identity, ordering, DSP output, malformed/bounded rejection PASS");
}
