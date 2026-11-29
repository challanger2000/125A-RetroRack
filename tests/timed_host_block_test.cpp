#include "TimedHostBlock.hpp"
#include "HostRuntime.hpp"
#include <cstdio>
#include <cstdlib>
using namespace retrorack;
static void check(bool b,const char* why){if(!b){std::fprintf(stderr,"%s\n",why);std::exit(1);}}
struct Module final:RackModule {
    float a,b;explicit Module(const ModuleState& m):RackModule(m.id),a(m.parameters[0].value),b(m.parameters[1].value){}
    bool setParameter(std::uint32_t key,float v)noexcept override{if(key==1)a=v;else if(key==2)b=v;else return false;return true;}
    void render(QuantumStream::Block& pcm)noexcept override{for(std::size_t i=0;i<pcm.size();i+=2){pcm[i]*=a;pcm[i+1]*=b;}}
};
struct Fixture final:Backend {
    std::vector<EffectDescription> list;
    Fixture(){EffectDescription e;e.type[0]=1;e.imageHash[0]=2;e.name="Pair";e.parameters.push_back({{1,ParameterKind::continuous,0,8,2,0,0},"A","",{}});e.parameters.push_back({{2,ParameterKind::continuous,0,8,3,0,0},"B","",{}});list.push_back(e);}
    const std::vector<EffectDescription>& effects()const noexcept override{return list;}
    std::shared_ptr<RackModule> create(const ModuleState& m,int)override{return std::make_shared<Module>(m);}
    bool supportsRate(int r)const noexcept override{return r==48000;}
};
struct Point {int offset;double value;};
using Points=std::vector<Point>;
static bool read(void* ctx,int i,int& offset,double& v)noexcept {const auto& points=*static_cast<Points*>(ctx);if(i<0||static_cast<std::size_t>(i)>=points.size())return false;offset=points[static_cast<std::size_t>(i)].offset;v=points[static_cast<std::size_t>(i)].value;return true;}
static TimedHostBlock::Queue queue(Points& p){return {&p,static_cast<int>(p.size()),read};}
static constexpr int frames=512;
using Pcm=std::array<float,frames*2>;
static const Points timelineA{{0,.5},{1,.25},{63,.75},{64,.125},{65,.375},{127,.5},{129,.875},{256,.25},{383,.5},{448,.75}};
static const Points timelineB{{17,.5},{64,.75},{90,.125},{128,.5},{191,.625},{192,.875},{255,.25},{320,.5},{447,.125}};
static Pcm run(std::span<const int> sizes){Fixture f;HostLaneBus bus;HostRuntime h(f,48000,&bus);check(h.append(0)==HostRuntime::Result::accepted,"append");RackState state;check(h.snapshot(state),"snapshot");auto m=state.modules[0];AutomationLanes lanes;check(lanes.bind({m.id,m.type,m.imageHash,1},state)==0&&lanes.bind({m.id,m.type,m.imageHash,2},state)==1&&h.syncAutomationBindings(lanes,state),"bind");
    TimedHostBlock timed;Pcm pcm{};std::array<float,frames> l{},r{};l.fill(1);r.fill(-2);
    auto apply=[&](std::span<const TimedHostBlock::Change> changes)noexcept{std::array<HostLaneBus::Write,2> writes{};std::size_t n=0;for(auto c:changes){if(c.parameter<2||c.parameter>3||n==2)return false;writes[n++]={c.parameter-2,c.normalized};}return bus.setBatch(std::span(writes).first(n));};
    int pos=0;std::size_t block=0;while(pos<frames){int n=std::min(sizes[block++%sizes.size()],frames-pos);check(timed.begin(n),"begin");Points a,b;for(auto p:timelineA)if(p.offset>=pos&&p.offset<pos+n)a.push_back({p.offset-pos,p.value});for(auto p:timelineB)if(p.offset>=pos&&p.offset<pos+n)b.push_back({p.offset-pos,p.value});
        check(timed.add(2,queue(a))&&timed.add(3,queue(b)),"host queues");check(timed.run(n,[&]()noexcept{return h.remainingFrames();},[&](int at,int len)noexcept{h.process(l.data()+pos+at,r.data()+pos+at,static_cast<std::size_t>(len));},apply)&&timed.finish(apply),"timed rendering");pos+=n;}
    for(int i=0;i<frames;++i){pcm[2*i]=l[i];pcm[2*i+1]=r[i];}
    check(h.snapshot(state)&&state.modules[0].parameters[0].value==6&&state.modules[0].parameters[1].value==1,"last host value saved");return pcm;}
static Pcm reference(){Pcm expected{};for(int i=64;i<frames;++i){const auto boundary=(i-64)/64*64;float a=2,b=3;for(auto p:timelineA)if(p.offset<=boundary)a=static_cast<float>(p.value*8);for(auto p:timelineB)if(p.offset<=boundary)b=static_cast<float>(p.value*8);expected[2*i]=a;expected[2*i+1]=-2*b;}return expected;}
int main(){const auto oracle=reference();for(const auto& sizes:std::array<std::vector<int>,5>{{{512},{128},{64},{1,63,7,127,3,65,257},{17,9,38,5,11,101}}})check(run(sizes)==oracle,"absolute timeline PCM differs with host partition");
    TimedHostBlock t;Points invalid{{3,.5},{2,.25}},outside{{64,.5}},nonfinite{{0,NAN}},valid{{0,.75},{63,.25}};check(t.begin(64)&&!t.add(2,queue(invalid))&&!t.add(2,queue(outside))&&!t.add(2,queue(nonfinite)),"malformed queues rejected before use");check(t.add(2,queue(valid))&&!t.add(2,queue(valid)),"duplicate queue rejected");float result=-1;auto apply=[&](std::span<const TimedHostBlock::Change> c)noexcept{if(c.size()!=1)return false;result=c[0].normalized;return true;};check(t.advanceThrough(0,apply)&&result==.75f&&t.advanceThrough(63,apply)&&result==.25f&&t.finish(apply)&&!t.active(),"multiple explicit points and finish");Points flush{{0,.5}};check(t.begin(0)&&t.add(2,queue(flush))&&t.finish(apply)&&result==.5f,"zero-frame flush");std::puts("timed host automation: exact stereo PCM over 5 partitions, multiple points, validation and flush PASS");}
