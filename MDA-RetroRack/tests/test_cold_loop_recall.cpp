#include "../src/ProjectLoopState.hpp"
#include <numbers>
#include <cstdio>
#include <cstdlib>
using namespace mda_rack;
static void check(bool b){if(!b)std::abort();}
static LooplexAdapter::Snapshot capture(LooplexAdapter& loop){LooplexAdapter::Snapshot s;check(loop.requestSnapshot()&&loop.serviceSnapshot()&&loop.copySnapshot(s)&&loop.releaseSnapshot());return s;}
int main(){
    using namespace project_pcm;
    unsigned cases=0;
    for(unsigned src:{44100u,48000u,96000u})for(unsigned target:{44100u,48000u,96000u}){
        std::vector<int16_t> pcm(2*(src/100));
        for(unsigned i=0;i<src/100;++i){
            // High frequency for 96 kHz: a hidden conversion via the default
            // 44.1 kHz would erase it even if the actual host also uses 96 kHz.
            pcm[2*i]=int16_t(std::lround(12000*std::sin(2*std::numbers::pi_v<double>*(src==96000?30000:10000)*i/src)));
            pcm[2*i+1]=int16_t(std::lround(6000*std::sin(2*std::numbers::pi_v<double>*700*i/src)));
        }
        std::vector<std::uint8_t> c(configHeader+configRow+4);
        put32(c.data(),legacyMagic);put32(c.data()+4,920);put32(c.data()+8,0x3f800000u);put32(c.data()+16,8);put32(c.data()+20,1);
        c[configHeader]=looplexType;c[configHeader+1]=3;
        put32(c.data()+c.size()-4,crc32(Bytes(c).first(c.size()-4)));
        std::array<Record,1> rows{{{3,{src,10,pcm}}}};
        std::vector<std::uint8_t> state;View view;
        check(encode(c,rows,8192,state)&&inspect(state,8192,view));
        float staged=0;
        check(project_loops::preparationRate(view,3,44100,false,staged)&&staged==src);
        check(!project_loops::preparationRate(view,7,44100,false,staged)&&staged==src);
        LooplexAdapter cold(staged);check(cold.prepare(staged)&&project_loops::restoreStaged(view,3,cold));
        check(capture(cold).samples==pcm);
        check(project_loops::preparationRate(view,3,float(target),true,staged)&&staged==target);
        LooplexAdapter active(staged);check(active.prepare(staged)&&project_loops::restoreStaged(view,3,active));
        auto direct=capture(active);check(direct.rate==target&&direct.samples.size()==2*(target/100));
        LooplexAdapter after(target);check(after.prepare(target)&&project_loops::migrateQuiescent(cold,after));
        check(capture(after).samples==direct.samples&&capture(cold).samples==pcm);
        if(src==target)check(direct.samples==pcm);
        check(inspect(c,8192,view)&&project_loops::preparationRate(view,3,float(target),false,staged)&&staged==target);
        ++cases;
    }
    std::printf("%u cold/active project recall rate pairs, exact original PCM, single-conversion and legacy controls PASS\n",cases);
}
