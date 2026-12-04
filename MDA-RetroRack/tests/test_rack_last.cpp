#include "../src/RackPilot.hpp"
#include <cstdlib>
#include <iostream>
#include <string_view>

using namespace mda_rack;
void require(bool ok, const char* message) {
    if (!ok) {
        std::cerr << message << '\n';
        std::abort();
    }
}

void analyzer(float rate) {
    RackKernel meter(Fx::SpecMeter);
    require(meter.prepare(rate)&&meter.count()==0, "analyzer initialized without writable controls");
    std::array<float, 4096> left{}, right{}, a{}, b{};
    left.fill(.25f);
    right.fill(-.5f);
    const auto window = rate>64000 ? 4096u:2048u;
    require(meter.process(std::span(left).first(window),std::span(right).first(window),
                          std::span(a).first(window),std::span(b).first(window)), "analyzer render");
    const auto& m=*meter.spectrum();
    require(std::equal(left.begin(),left.begin()+window,a.begin())&&
            std::equal(right.begin(),right.begin()+window,b.begin()), "output transparency");
    require(std::abs(m.channels[0].peak-.125f)<1e-6f&&
            std::abs(m.channels[1].peak-.25f)<1e-6f, "left/right peak");
    require(std::abs(m.channels[0].meanSquare-.0125f)<1e-6f&&
            std::abs(m.channels[1].meanSquare-.05f)<1e-6f, "first window RMS smoother");
    require(m.correlation==0.f&&meter.finite(), "anticorrelation and finite readings");
    for(std::size_t i=0;i<window;++i){
        left[i]=i%2?.25f:-.25f;
        right[i]=left[i]*.5f;
    }
    require(meter.process(left,right,a,b)&&m.correlation>.08f,"positive correlation");
    require(m.channels[0].bands[rate>64000?12:11]>m.channels[0].bands[7], "Nyquist energy in high band");
}

void dynamics(float rate) {
    RackKernel d(Fx::Dynamics);
    require(d.prepare(rate)&&d.count()==10,"Dynamics preparation");
    std::array<float,1024> l{},r{},a{},b{};
    l.fill(.43320331f);
    r.fill(-.5f*l[0]);
    require(d.set(0,.60f)&&d.set(1,0.f)&&d.set(2,.10f)&&d.set(4,1.f),"pole pressure controls");
    for(int q=0;q<32;++q)
        require(d.process(l,r,a,b)&&d.finite(),"finite Dynamics near original pole");
    const float threshold=std::pow(10.f,2.f*.6f-2.f);
    const float expected=l[0]*std::pow(10.f,.2f)*std::pow(l[0]/threshold,.3f);
    require(std::abs(a.back()-expected)<.001f&&b.back()==-.5f*a.back(),"pole-free stereo upward expansion");
    require(d.set(9,0.f)&&d.process(l,r,a,b)&&a==l&&b==r, "zero wet must be dry");

    std::fill(l.begin(),l.end(),.2f);
    std::fill(r.begin(),r.end(),-.25f);
    require(d.set(1,.4f)&&d.set(9,1.f),"ordinary compression");
    d.reset();
    for(int q=0;q<32;++q)
        require(d.process(l,r,a,b)&&d.finite(),"finite ordinary compression");
    const float compress=std::pow(10.f,.2f)/(1.f+.5f*(.25f/threshold-1.f));
    require(std::abs(a.back()-.2f*compress)<.001f&&std::abs(b.back()+.25f*compress)<.001f,"ordinary gain law");
}

void drums(float rate) {
    RackKernel a(Fx::BeatBox), b(Fx::BeatBox);
    require(a.prepare(rate)&&b.prepare(rate)&&a.count()==12,"BeatBox preparation");
    std::array<float,512> l{},r{},x{},y{},p{},q{};
    l[31]=.8f;
    r[31]=-.2f;
    a.set(11,.5f); b.set(11,.5f);
    bool didRender=false;
    for(int n=0;n<100;++n) {
        require(a.process(l,r,x,y)&&b.process(l,r,p,q)&&a.finite()&&b.finite(),"BeatBox stereo");
        require(x==p&&y==q,"isolated deterministic BeatBox voices");
        for(std::size_t i=0;i<l.size();++i)
            didRender|=x[i]!=.5f*l[i];
    }
    require(didRender,"BeatBox detects and synthesizes drum");
    require(a.set(10,1.f)&&a.process(l,r,x,y)&&x[31]==.3f&&x==y,"stereo sample recording monitor");
    a.finishRecall();
    require(a.process(l,r,x,y)&&x[31]!=.3f,"transient record mode not replayed on recall");
}

void looper(float rate) {
    RackKernel d(Fx::Looplex);
    require(d.count()==7&&d.prepare(rate),"Looplex preparation");
    std::array<float,64> l{},r{},a{},b{};
    l.fill(.125f);
    r.fill(-.25f);
    require(d.set(2,1.f)&&d.process(l,r,a,b)&&a==l&&b==r,"first pass is monitored");
    require(d.set(2,0.f),"close loop");
    l.fill(0.f);
    r.fill(0.f);
    require(d.process(l,r,a,b),"loop playback");
    for(std::size_t i=0;i<a.size();++i)
        require(std::abs(a[i]-.125f)<.0001f&&std::abs(b[i]+.25f)<.0001f,"recorded stereo");
    require(d.set(1,1.f)&&d.process(l,r,a,b)&&a==l&&b==r,"logical clear does not leak old recording");
}

void rezFilter(float rate) {
    RackKernel f(Fx::RezFilter), g(Fx::RezFilter);
    require(f.prepare(rate)&&g.prepare(rate)&&f.count()==10,"RezFilter preparation");
    for (auto* filter : {&f,&g}) {
        filter->set(1,1.f);
        filter->set(3,.5f);
        filter->set(6,.5f);
        filter->set(9,1.f);
        filter->set(0,.978774726f);
    }
    std::array<float,256> l{},r{},a{},b{},c{},d{};
    l[0]=.001f;
    require(f.process(l,r,a,b)&&f.finite()&&a==b,"formerly unstable upper endpoint");
    require(a[0]==.0005f&&a[1]==0.f,"unit-cutoff transfer at any Q");
    float peak=0.f;
    for (unsigned i=0;i<8192;++i) {
        const float cutoff=i%2?.658280551f:.875595033f;
        f.set(0,cutoff); g.set(0,cutoff);
        const float input=i==0?.001f:0.f;
        const auto in=std::span<const float>(&input,1);
        require(f.process(in,in,std::span(a).first(1),std::span(b).first(1))&&f.finite(),"switching poles");
        require(g.process(in,in,std::span(c).first(1),std::span(d).first(1))&&g.finite(),"second switching instance");
        require(a[0]==b[0]&&a[0]==c[0]&&a[0]==d[0],"deterministic stereo switching");
        peak=std::max(peak,std::abs(a[0]));
    }
    require(peak>0.f&&peak<.01f,"known resonant switching trajectory stays bounded");
}


int main(int argc,char** argv) {
    if(argc==2 && std::string_view(argv[1])=="negative"){
        RackKernel meter(Fx::SpecMeter);
        std::array<float,2048> l{},r{},a{},b{};
        l.fill(.25f);
        require(meter.process(l,r,a,b),"negative fixture render");
        require(meter.spectrum()->channels[0].peak==0.f,"negative: silence oracle detects live signal");
        return 0;
    }
    for(float sampleRate : {44100.f,48000.f,96000.f}){
        analyzer(sampleRate);
        dynamics(sampleRate);
        drums(sampleRate);
        looper(sampleRate);
        rezFilter(sampleRate);
    }
    auto rack=std::make_unique<Rack>();
    require(rack->prepare(48000.f),"rack preparation");
    for (auto type : {Fx::Dynamics,Fx::BeatBox,Fx::SpecMeter}) require(rack->add(type)!=0,"rack module create");
    const auto state=rack->snapshot();
    require(rack->restore(state)&&rack->size()==3,"last adapters rack recall");
    std::cout << "15 effect/rate probes plus transactional Rack recall\n";
}
