#include "../src/ProjectPcmRecords.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <source_location>
#include <vector>
namespace pp=mda_rack::project_pcm;
using namespace mda_rack::voc_seed;
static void check(bool b,std::source_location loc=std::source_location::current()){
    if(!b){std::fprintf(stderr,"%u: failed\n",loc.line());std::abort();}
}
// Independent wire writer and CRC oracle; do not generate bytes using
// the reader's constants or checksum implementation.
static void put(std::uint8_t* p,std::uint32_t v){for(unsigned i=0;i<4;++i)p[i]=std::uint8_t(v>>(8*i));}
static void seal(std::vector<std::uint8_t>& bytes){
    std::uint32_t c=0xffffffffu;
    for(std::size_t i=0;i<bytes.size()-4;++i){c^=bytes[i];for(int j=0;j<8;++j)c=(c>>1)^((c&1)?0xedb88320u:0u);}
    put(bytes.data()+bytes.size()-4,~c);
}
int main(){
    unsigned accepted=0,rejected=0;
    // Exercise every order, every legal seed endpoint, both fixed and
    // tracking modes, and the untouched constructor exception.
    std::array<unsigned,4> order{0,1,2,3};
    do{
        for(float mode:{.25f,.5f,1.f})for(float seed:{-1.f,0.f,.5f,1.f}){
            std::vector<std::uint8_t> bytes(24+4*58+4);
            put(bytes.data(),0x3452444du);put(bytes.data()+4,920);put(bytes.data()+8,0x3f800000u);
            put(bytes.data()+16,(1u<<3)|(1u<<9)|(1u<<11)|(1u<<31));put(bytes.data()+20,4);
            constexpr std::array<unsigned,4> type{26,32,30,26},bank{31,3,9,11};
            unsigned vocOffset=0;
            for(unsigned i=0;i<4;++i){
                const auto j=order[i];auto* row=bytes.data()+24+58*i;
                row[0]=std::uint8_t(type[j]);row[1]=std::uint8_t(bank[j]);
                if(type[j]==26){
                    const std::array<float,5> params{mode,.5f,.2f,.5f,.35f};
                    for(unsigned k=0;k<5;++k)put(row+2+4*k,std::bit_cast<std::uint32_t>(params[k]));
                    put(row+22,std::bit_cast<std::uint32_t>(seed));
                    if(j==0)vocOffset=24+58*i;
                }
            }
            seal(bytes);std::uint32_t loops=0x1234,boxes=0x5678;
            const bool valid=mode!=.25f||seed==-1.f||seed==.5f;
            check(pp::legacyLayout(bytes,loops,&boxes)==valid);
            if(valid){check(loops==(1u<<3)&&boxes==(1u<<9));++accepted;}
            else{check(loops==0x1234&&boxes==0x5678);++rejected;}
            // Corrupt seeds with a repaired checksum must be rejected;
            // replacing MDR4 with MDR1 retains old structural readability.
            for(auto bad:{0x7fc00000u,0x7f800000u,0xbf000000u,0x3f800001u}){
                auto broken=bytes;put(broken.data()+vocOffset+22,bad);seal(broken);
                loops=0x1234;boxes=0x5678;
                check(!pp::legacyLayout(broken,loops,&boxes)&&loops==0x1234&&boxes==0x5678);++rejected;
            }
            auto legacy=bytes;put(legacy.data(),0x3152444du);
            for(unsigned i=0;i<4;++i)if(legacy[24+58*i]==26)put(legacy.data()+24+58*i+22,0);
            seal(legacy);check(pp::legacyLayout(legacy,loops,&boxes)&&loops==(1u<<3)&&boxes==(1u<<9));++accepted;
            auto corrupt=legacy;corrupt.back()^=1;check(!pp::legacyLayout(corrupt,loops,&boxes));++rejected;
            for(unsigned i=0;i<4;++i){
                auto truncated=std::span(legacy).first(legacy.size()-1-i);
                check(!pp::legacyLayout(truncated,loops,&boxes));++rejected;
            }
        }
    }while(std::next_permutation(order.begin(),order.end()));
    std::vector<std::uint8_t> noVoc(24+58+4);put(noVoc.data(),0x3452444du);put(noVoc.data()+16,1);put(noVoc.data()+20,1);seal(noVoc);
    std::uint32_t loops{},boxes{};check(!pp::legacyLayout(noVoc,loops,&boxes));++rejected;
    std::printf("%u accepted configurations, %u deterministic rejections, all 24 row orders, legacy compatibility and independent CRC PASS\n",accepted,rejected);
}
