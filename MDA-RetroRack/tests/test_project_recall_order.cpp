#include "../src/ProjectRecallOrder.hpp"
#include "../src/ProjectLoopState.hpp"
#include "../src/ProjectStream.hpp"
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <functional>
#include <thread>
#include <atomic>
using namespace mda_rack;
static void check(bool b){if(!b)std::abort();}
static std::vector<uint8_t> fixture(int16_t level){
    using namespace project_pcm;
    std::vector<uint8_t> c(configHeader+configRow+4);
    put32(c.data(),legacyMagic);put32(c.data()+4,920);put32(c.data()+8,0x3f800000u);put32(c.data()+16,8);put32(c.data()+20,1);
    c[configHeader]=looplexType;c[configHeader+1]=3;
    put32(c.data()+c.size()-4,crc32(Bytes(c).first(c.size()-4)));
    std::vector<int16_t> pcm(2*257);
    for(size_t i=0;i<257;++i){pcm[2*i]=level;pcm[2*i+1]=-level;}
    std::array<Record,1> rows{{{3,{48000,10,pcm}}}};
    std::vector<uint8_t> state;check(encode(c,rows,8192,state));return state;
}
// Portable fixture uses the actual transport, envelope and recorded PCM
// adapter. It mirrors Processor's serialized staging/publication policy,
// but does not instantiate JUCE or a public VST3 component.
struct Rack {
    std::mutex control;
    project_recall::Order order;
    std::unique_ptr<LooplexAdapter> active;
    std::vector<uint8_t> saved;
    bool recall(const std::vector<uint8_t>& input,std::function<void()> nested={}) {
        auto ticket=[&]{std::scoped_lock lock(control);return order.begin();}();
        std::vector<uint8_t> bytes;size_t pos=0;
        if(!project_stream::readAll([&](uint8_t* dest,int request){
            if(nested){auto callback=std::move(nested);callback();}
            auto n=std::min({size_t(request),input.size()-pos,size_t(7)});
            std::copy_n(input.data()+pos,n,dest);pos+=n;
            return project_stream::Transfer{project_stream::StreamStatus::ok,int(n)};
        },8192,bytes))return false;
        project_pcm::View v;if(!project_pcm::inspect(bytes,8192,v))return false;
        std::scoped_lock lock(control);
        if(!order.current(ticket))return false;
        auto next=std::make_unique<LooplexAdapter>(48000);
        if(!next->prepare(48000)||!project_loops::restoreStaged(v,3,*next))return false;
        active=std::move(next);saved=std::move(bytes);return true;
    }
    void expect(const std::vector<uint8_t>& state,int16_t level){
        std::scoped_lock lock(control);check(saved==state&&active);
        active->restartPlayback();std::array<float,513> z{},l{},r{};
        const float* in[]{z.data(),z.data()};float* out[]{l.data(),r.data()};
        active->processReplacing(in,out,int(z.size()));check(active->finite());
        for(size_t i=0;i<z.size();++i)check(l[i]==float(level)/32768.f&&r[i]==-float(level)/32768.f);
    }
};
int main(){
    project_recall::Order order;check(!order.current(0));auto one=order.begin(),two=order.begin();check(one!=two&&!order.current(one)&&order.current(two));
    Rack rack;const auto a=fixture(4096),b=fixture(8192),c=fixture(12345);auto bad=b;bad.back()^=1;
    check(rack.recall(a));rack.expect(a,4096);check(rack.recall(b));rack.expect(b,8192);check(rack.recall(a));rack.expect(a,4096);
    unsigned cases=0;
    for(unsigned i=0;i<20;++i){
        check(!rack.recall(a,[&]{check(rack.recall(b));rack.expect(b,8192);}));rack.expect(b,8192);++cases;
        check(!rack.recall(a,[&]{check(!rack.recall(bad));}));rack.expect(b,8192);++cases;
        check(!rack.recall(a,[&]{check(!rack.recall(b,[&]{check(rack.recall(c));}));}));rack.expect(c,12345);++cases;
        // Force two threads to interleave at the actual stream callback.
        std::atomic<bool> entered=false,proceed=false;bool older=true;
        std::thread t([&]{older=rack.recall(a,[&]{entered=true;while(!proceed.load())std::this_thread::yield();});});
        while(!entered.load())std::this_thread::yield();
        check(rack.recall(b));proceed=true;t.join();check(!older);rack.expect(b,8192);++cases;
    }
    std::printf("%u supersession cases, exact retained state and stereo playback; sequential controls PASS\n",cases);
}
