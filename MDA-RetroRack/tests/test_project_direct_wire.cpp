#include "../src/ProjectLoopState.hpp"
#include <cstdio>
#include <cstdlib>
#include <new>
#include <source_location>
#include "VectorAllocationOracle.hpp"
using namespace mda_rack;
using namespace mda_rack::project_loops;
static void check(bool b,std::source_location loc=std::source_location::current()){
    if(!b){std::fprintf(stderr,"%s:%u check failed\n",loc.file_name(),loc.line());std::abort();}
}
static thread_local bool track=false,fail=false;
static thread_local std::size_t calls=0,allocated=0;
void* operator new(std::size_t n){
    if(track){++calls;allocated+=n;if(fail)throw std::bad_alloc{};}
    if(void* p=std::malloc(n?n:1))return p;
    throw std::bad_alloc{};
}
void operator delete(void* p) noexcept {std::free(p);}
void operator delete(void* p,std::size_t) noexcept {std::free(p);}
static std::vector<uint8_t> config(){
    using namespace project_pcm;
    std::vector<uint8_t> c(configHeader+2*configRow+4);
    put32(c.data(),legacyMagic);put32(c.data()+4,920);put32(c.data()+8,0x3f800000u);
    put32(c.data()+16,(1u<<3)|(1u<<9));put32(c.data()+20,2);
    c[configHeader]=looplexType;c[configHeader+1]=9;
    c[configHeader+configRow]=looplexType;c[configHeader+configRow+1]=3;
    put32(c.data()+c.size()-4,crc32(Bytes(c).first(c.size()-4)));return c;
}
static uint16_t pattern(std::size_t i){return static_cast<uint16_t>(i*7919u+0x8000u);}
static void verify(const std::vector<uint8_t>& bytes,std::size_t frames,bool frozen){
    project_pcm::View v;check(project_pcm::inspect(bytes,bytes.size(),v));
    const auto a=v.payloads[3],b=v.payloads[9];
    check(a.size()==12+frames*4&&b.size()==12+4*257);
    check(project_pcm::get32(a.data())==96000&&project_pcm::get32(a.data()+4)==200);
    check(project_pcm::get32(b.data())==48000&&project_pcm::get32(b.data()+4)==10);
    for(std::size_t i=0;i<frames*2;++i){
        auto word=frozen?pattern(i):uint16_t(0x5555u);
        check(a[12+2*i]==uint8_t(word)&&a[13+2*i]==uint8_t(word>>8));
    }
    for(std::size_t i=0;i<514;++i){auto word=uint16_t(~pattern(i));check(b[12+2*i]==uint8_t(word)&&b[13+2*i]==uint8_t(word>>8));}
}
int main(){
    LooplexAdapter a(96000),b(48000);check(a.prepare(96000)&&b.prepare(48000));
    constexpr std::size_t frames=19200000;
    std::vector<int16_t> pcm(2*frames),other(514);
    for(std::size_t i=0;i<pcm.size();++i)pcm[i]=std::bit_cast<int16_t>(pattern(i));
    for(std::size_t i=0;i<other.size();++i)other[i]=std::bit_cast<int16_t>(uint16_t(~pattern(i)));
    check(a.restoreRecordedPcm({96000,200,pcm})&&b.restoreRecordedPcm({48000,10,other}));
    const std::array<Entry,2> rows{{{3,&a},{9,&b}}};const auto c=config();Capture capture;
    check(capture.captureAtBoundary(rows));
    // Actual overwrite via the DSP: modify the initial frozen pages.
    a.setParameter(2,1);std::array<float,513> l{},r{},x{},y{};l.fill(.25f);r.fill(-.25f);
    const float* in[]{l.data(),r.data()};float* out[]{x.data(),y.data()};a.processReplacing(in,out,int(l.size()));a.setParameter(2,0);check(a.finite());
    const auto bytesExpected=16+c.size()+40+4*(frames+257);
    std::vector<uint8_t> bytes{11,22};const auto old=bytes;
    calls=allocated=0;track=true;bool ok=capture.encode(c,bytesExpected-1,bytes);track=false;
    check(!ok&&bytes==old&&calls==0);
    calls=allocated=0;track=true;fail=true;ok=capture.encode(c,bytesExpected,bytes);track=false;fail=false;
    check(!ok&&bytes==old&&allocation_oracle::matches(calls,allocated,bytesExpected));
    calls=allocated=0;track=true;ok=capture.encode(c,bytesExpected,bytes);track=false;
    check(ok&&bytes.size()==bytesExpected&&allocation_oracle::matches(calls,allocated,bytesExpected));verify(bytes,frames,true);
    // Independent PCM view encoder must produce exactly the same wire format.
    const std::array<project_pcm::Record,2> records{{{3,{96000,200,pcm}},{9,{48000,10,other}}}};
    std::vector<uint8_t> reference;check(project_pcm::encode(c,records,bytesExpected,reference)&&bytes==reference);
    capture.release();std::fill(pcm.begin(),pcm.end(),int16_t(0x5555));check(a.restoreRecordedPcm({96000,200,pcm}));
    AudioEpoch epoch;calls=allocated=0;track=true;
    ok=encodeLiveIfUnchanged(c,rows,bytesExpected,epoch,epoch.read(),bytes);track=false;
    check(ok&&allocation_oracle::matches(calls,allocated,bytesExpected));verify(bytes,frames,false);
    check(!a.writeSnapshotLE(96000,200,std::span(bytes).first(4)));
    std::printf("%zu byte full-capacity stereo wire, exact independent LE oracle, one allocation, rollback and frozen/live paths PASS\n",bytesExpected);
}
