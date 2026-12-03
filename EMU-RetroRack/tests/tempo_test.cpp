#include "RackStream.hpp"
#include <cstdio>
#include <cstdlib>
#include <limits>
using namespace retrorack;
static void check(bool b,const char* why){if(!b){std::fprintf(stderr,"%s\n",why);std::exit(1);}}
struct TempoEffect final: RackModule {
    float bpm=120;unsigned changes=0;
    explicit TempoEffect(std::uint64_t id):RackModule(id){}
    void setTempo(float v) noexcept override {bpm=v;++changes;}
    void render(QuantumStream::Block& b) noexcept override {for(auto& x:b)x+=bpm;}
};
static void submit(RackCore& r,std::shared_ptr<TempoEffect> m){auto g=std::make_unique<RackGraph>();g->entries.push_back({std::move(m)});check(r.submit(g)==RackCore::Submit::accepted,"submit");}
static bool all(std::span<const float> b,float x){for(float s:b)if(s!=x)return false;return true;}
static auto block(RackCore& r,std::optional<double> bpm={}){QuantumStream::Block b{};r.renderQuantum(b,{},bpm);return b;}
int main(){RackCore r;auto a=std::make_shared<TempoEffect>(1);submit(r,a);check(all(block(r,90),90)&&a->changes==1,"initial tempo");r.collect();
    check(all(block(r),90)&&all(block(r,0),90)&&all(block(r,401),90)&&all(block(r,std::numeric_limits<double>::quiet_NaN()),90)&&a->changes==1,"missing/invalid tempo retains valid value");
    check(all(block(r,20),20)&&all(block(r,400),400)&&a->changes==3,"valid range endpoints");
    auto b=std::make_shared<TempoEffect>(2);submit(r,b);check(block(r)[126]==0&&block(r)[126]==400&&b->changes==1,"new graph inherits tempo");r.collect();
    RackCore separate;auto c=std::make_shared<TempoEffect>(1);submit(separate,c);check(all(block(separate),120)&&all(block(r),400),"instance isolation");
    RackCore q;auto d=std::make_shared<TempoEffect>(1);submit(q,d);RackStream stream(q);
    // First quantum starts at 90; 63+1 split supplies 180 midway, so the
    // 180 BPM value applies only to the next quantum. Output latency 64.
    std::array<float,126> first{};check(stream.process(first,90)&&all(first,0),"partial first quantum");
    std::array<float,2> boundary{};check(stream.process(boundary,180)&&all(boundary,0)&&d->bpm==90,"midquantum tempo deferred");
    std::array<float,128> next{};check(stream.process(next)&&all(next,90)&&d->bpm==180,"next quantum BPM and delay");
    check(stream.process({},240),"zero frame context update");next.fill(0);check(stream.process(next,0)&&all(next,180)&&d->bpm==240,"missing context retains zero frame update");
    std::array<float,3> bad{1,2,3};check(!stream.process(bad,300)&&bad==std::array<float,3>{1,2,3},"reject malformed before context mutation");
    next.fill(0);check(stream.process(next)&&all(next,240)&&d->bpm==240,"malformed callback rollback");
    stream.reset();next.fill(0);check(stream.process(next)&&all(next,0)&&d->bpm==120,"reset default and stream latency");
    std::puts("tempo range, missing context, independent instances, quantum boundary and reset PASS");
}
