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
// Independent sample-domain oracle. Encode a host block with its first
// sample, breakpoints (including both sides of a jump), and its endpoint.
// A second profile deliberately transmits ONLY block endpoints for a ramp,
// relying on the implicit -1 point defined by VST3.
static double held(const Points& points,int at,double initial){for(auto p:points)if(p.offset<=at)initial=p.value;return initial;}
static double curve(int lane,int at,bool ramp){
    if(ramp)return lane==0?.25+static_cast<double>(at+1)/1024.0:.375-static_cast<double>(at+1)/2048.0;
    return held(lane==0?timelineA:timelineB,at,lane==0?.25:.375);
}
static Points encode(int lane,int pos,int n,bool ramp){Points out;
    if(ramp){out.push_back({n-1,curve(lane,pos+n-1,true)});return out;}
    for(int k=0;k<n;++k){const auto at=pos+k;const auto v=curve(lane,at,false);
        if(k==0||k==n-1||v!=curve(lane,at-1,false)||v!=curve(lane,at+1,false))out.push_back({k,v});}
    return out;
}
static Pcm run(std::span<const int> sizes,bool ramp){Fixture f;HostLaneBus bus;HostRuntime h(f,48000,&bus);check(h.append(0)==HostRuntime::Result::accepted,"append");RackState state;check(h.snapshot(state),"snapshot");auto m=state.modules[0];AutomationLanes lanes;check(lanes.bind({m.id,m.type,m.imageHash,1},state)==0&&lanes.bind({m.id,m.type,m.imageHash,2},state)==1&&h.syncAutomationBindings(lanes,state),"bind");
    TimedHostBlock timed;Pcm pcm{};std::array<float,frames> l{},r{};l.fill(1);r.fill(-2);
    auto apply=[&](std::span<const TimedHostBlock::Change> changes)noexcept{std::array<HostLaneBus::Write,2> writes{};std::size_t n=0;for(auto c:changes){if(c.parameter<2||c.parameter>3||n==2)return false;writes[n++]={c.parameter-2,c.normalized};}return bus.setBatch(std::span(writes).first(n));};
    int pos=0;std::size_t block=0;while(pos<frames){int n=std::min(sizes[block++%sizes.size()],frames-pos);check(timed.begin(n,h.remainingFrames()),"begin");Points a=encode(0,pos,n,ramp),b=encode(1,pos,n,ramp);
        check(timed.add(2,queue(a),bus.get(0))&&timed.add(3,queue(b),bus.get(1)),"host queues");check(timed.run(n,[&]()noexcept{return h.remainingFrames();},[&](int at,int len)noexcept{h.process(l.data()+pos+at,r.data()+pos+at,static_cast<std::size_t>(len));},apply)&&timed.finish(apply),"timed rendering");pos+=n;}
    for(int i=0;i<frames;++i){pcm[2*i]=l[i];pcm[2*i+1]=r[i];}
    check(h.snapshot(state)&&state.modules[0].parameters[0].value==static_cast<float>(curve(0,frames-1,ramp)*8)&&state.modules[0].parameters[1].value==static_cast<float>(curve(1,frames-1,ramp)*8),"last host value saved");return pcm;}
static Pcm reference(bool ramp){Pcm expected{};for(int i=64;i<frames;++i){const auto boundary=(i-64)/64*64;expected[2*i]=static_cast<float>(curve(0,boundary,ramp)*8);expected[2*i+1]=-2*static_cast<float>(curve(1,boundary,ramp)*8);}return expected;}
static void denseReadCount(){
    TimedHostBlock t;check(t.configure(65536)&&!t.configure(65537),"bounded cache configuration");
    struct Dense {int count;std::uint64_t reads=0;};
    auto read=[](void* context,int i,int& offset,double& value)noexcept{
        auto& d=*static_cast<Dense*>(context);if(i<0||i>=d.count)return false;
        ++d.reads;offset=i;value=i%2?.75:.25;return true;
    };
    for(int blockFrames:{64,512,65536}){
        Dense d{blockFrames};check(t.begin(blockFrames),"dense begin");
        for(std::size_t k=0;k<TimedHostBlock::capacity;++k)check(t.add(k,{&d,blockFrames,read},.25),"dense registration");
        const auto expected=static_cast<std::uint64_t>(blockFrames)*TimedHostBlock::capacity;
        check(d.reads==expected,"each host point read exactly once during registration");
        unsigned groups=0;bool valuesOk=true;
        auto apply=[&](std::span<const TimedHostBlock::Change> changes)noexcept{
            const float expectedValue=groups==static_cast<unsigned>(blockFrames/64)?.75f:.25f;
            if(changes.size()!=TimedHostBlock::capacity)valuesOk=false;
            for(std::size_t k=0;k<changes.size();++k)if(changes[k].parameter!=k||changes[k].normalized!=expectedValue)valuesOk=false;
            ++groups;return valuesOk;
        };
        check(t.run(blockFrames,[]()noexcept{return std::size_t(64);},[](int,int)noexcept{},apply)&&t.finish(apply),"dense cache schedule");
        check(valuesOk&&groups==static_cast<unsigned>(blockFrames/64+1)&&d.reads==expected,"exact scheduled values without re-reading host points");
        std::printf("dense %d frames: %llu reads, %u coherent groups\n",blockFrames,static_cast<unsigned long long>(d.reads),groups);
    }
}
int main(){denseReadCount();for(bool ramp:{false,true}){const auto oracle=reference(ramp);for(const auto& sizes:std::array<std::vector<int>,5>{{{512},{128},{64},{1,63,7,127,3,65,257},{17,9,38,5,11,101}}})check(run(sizes,ramp)==oracle,"absolute timeline PCM differs with host partition");}
    TimedHostBlock t;Points invalid{{3,.5},{2,.25}},outside{{64,.5}},nonfinite{{0,NAN}},valid{{0,.75},{63,.25}};check(t.begin(64)&&!t.add(2,queue(invalid),.25)&&!t.add(2,queue(outside),.25)&&!t.add(2,queue(nonfinite),.25),"malformed queues rejected before use");check(t.add(2,queue(valid),.25)&&!t.add(2,queue(valid),.25),"duplicate queue rejected");float result=-1;auto apply=[&](std::span<const TimedHostBlock::Change> c)noexcept{if(c.size()!=1)return false;result=c[0].normalized;return true;};check(t.advanceThrough(0,apply)&&result==.75f&&t.advanceThrough(63,apply)&&result==.25f&&t.finish(apply)&&!t.active(),"multiple explicit points and finish");Points flush{{0,.5}};check(t.begin(0)&&t.add(2,queue(flush),.25)&&t.finish(apply)&&result==.5f,"zero-frame flush");std::puts("timed host automation: exact stereo PCM for jumps and implicit ramps over 5 partitions, validation and flush PASS");}
