// Diagnostic only. Do not equate finite output with fidelity PASS.
// Build separately; output one row per effect/rate/partition.
#include "../src/RackKernel.hpp"
#include "PartitionProbe.hpp"
#include <cstdio>
#include <memory>
int main(){
    unsigned failures=0,rows=0;
    for(unsigned fx=0;fx<35;++fx)for(unsigned rate:{44100u,48000u,88200u,96000u})for(unsigned segment:{512u,128u,32u,1u}){
        try{
            auto make=[=]{
                auto d=std::make_unique<mda_rack::RackKernel>(static_cast<mda_rack::Fx>(fx));
                if(!d->prepare(float(rate)))throw std::runtime_error("prepare failure");
                return d;
            };
            auto render=[](auto& d,const float* l,const float* r,float* a,float* b,unsigned n){
                return d.process({l,n},{r,n},{a,n},{b,n})&&d.finite();
            };
            const auto res=mda_rack::partition_probe::compare(rate,512,segment,make,render);
            std::printf("fx=%u rate=%u segment=%u changed=%zu peak=%.9g rms=%.9g reference_rms=%.9g\n",fx,rate,segment,res.changed,res.peak,res.rms,res.referenceRms);
            if(segment==512&&res.changed)++failures;
            ++rows;
        }catch(const std::exception& e){++failures;std::printf("fx=%u rate=%u segment=%u ERROR %s\n",fx,rate,segment,e.what());}
    }
    std::printf("diagnostic rows=%u errors=%u; differences require individual investigation, no fidelity PASS\n",rows,failures);
    return failures||rows!=560?1:0;
}
