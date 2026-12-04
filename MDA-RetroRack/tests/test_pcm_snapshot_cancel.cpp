#include "../research/portable-pilot/PcmSnapshot.hpp"
#include <cstdio>
#include <cstdlib>
#include <thread>
using mda_snapshot::Storage;
static void check(bool b){if(!b)std::abort();}
static uint32_t pattern(std::size_t i){return uint32_t(i*0x13579bdu)^0xa5a5a5a5u;}
int main(){
    Storage s(513);std::vector<uint32_t> out{123};
    for(std::size_t i=0;i<513;++i)s.write(i,pattern(i));
    check(!s.cancel());
    check(s.request());const auto stale=s.pendingRequest();check(stale!=0);
    check(s.cancel()&&!s.cancel()&&!s.copy(out)&&out==std::vector<uint32_t>{123});
    check(s.request());const auto fresh=s.pendingRequest();check(fresh!=0&&fresh!=stale);
    check(!s.service(stale,1)&&s.service(fresh,513));
    check(s.cancel()&&!s.copy(out));
    check(s.request()&&s.service(513)&&s.copy(out)&&out.size()==513);
    for(std::size_t i=0;i<513;++i)check(out[i]==pattern(i));
    check(s.release());
    // Race acknowledgement against cancellation and then accept a fresh request.
    // Both owners are serialized, and the old audio owner exits before new service.
    unsigned cancelled=0;
    for(unsigned i=0;i<2000;++i){
        check(s.request());const auto ticket=s.pendingRequest();
        std::atomic<bool> go=false;
        std::thread audio([&]{while(!go.load())std::this_thread::yield();s.service(ticket,1);s.write(0,pattern(0));});
        go.store(true);check(s.cancel());check(s.request());audio.join();
        check(!s.copy(out)&&!s.service(ticket,1));
        check(s.service(513)&&s.copy(out)&&out.size()==513);
        for(std::size_t j=0;j<513;++j)check(out[j]==pattern(j));
        check(s.release());++cancelled;
    }
    // Full product capacity: 200 seconds, 96 kHz, stereo words. The audio
    // owner overwrites every sample while the control owner copies the snapshot.
    constexpr std::size_t frames=200u*96000u;
    Storage full(frames);for(std::size_t i=0;i<frames;++i)full.write(i,pattern(i));
    check(full.request()&&full.service(frames));
    std::atomic<bool> go=false;
    std::thread writer([&]{while(!go.load())std::this_thread::yield();for(std::size_t i=0;i<frames;++i)full.write(i,~pattern(i));});
    go.store(true);check(full.copy(out));writer.join();check(out.size()==frames);
    for(std::size_t i=0;i<frames;++i)check(out[i]==pattern(i)&&full.read(i)==~pattern(i));
    check(full.release());
    std::printf("%u cancellation races, stale request rejection, stopped-host retry, %zu full-capacity stereo snapshot frames PASS\n",cancelled,frames);
}
