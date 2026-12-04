#include "LooplexHostOracle.hpp"
#include "../src/ProjectLoopState.hpp"
#include <cstdio>
#include <cstdlib>
using namespace mda_rack;
namespace oracle=looplex_host_oracle;
static void check(bool b){if(!b)std::abort();}
static std::vector<uint8_t> legacy(){
    using namespace project_pcm;
    std::vector<uint8_t> c(configHeader+configRow+4);
    put32(c.data(),legacyMagic);put32(c.data()+4,920);put32(c.data()+8,0x3f800000u);
    put32(c.data()+16,1);put32(c.data()+20,1);c[configHeader]=looplexType;
    for(unsigned k=0;k<14;++k)put32(c.data()+configHeader+2+4*k,std::bit_cast<uint32_t>(k==3||k==5||k==6?1.f:k==4?.5f:0.f));
    put32(c.data()+c.size()-4,crc32(Bytes(c).first(c.size()-4)));return c;
}
int main(){
    auto config=legacy();LooplexAdapter loop(oracle::rate);check(loop.prepare(oracle::rate));
    std::array<float,oracle::blockFrames> l{},r{},a{},b{};
    const float* in[]{l.data(),r.data()};float* out[]{a.data(),b.data()};
    loop.setParameter(2,1);
    for(unsigned block=0;block<oracle::blocks;++block){
        l.fill(oracle::left(block));r.fill(oracle::right(block));
        loop.processReplacing(in,out,int(l.size()));check(loop.finite()&&a==l&&b==r);
    }
    loop.setParameter(2,0);
    project_loops::Capture capture;const std::array<project_loops::Entry,1> rows{{{0,&loop}}};
    std::vector<uint8_t> bytes;check(capture.captureAtBoundary(rows)&&capture.encode(config,65536,bytes));capture.release();
    check(bytes.size()>32768&&oracle::valid(bytes,config));
    // Independent validation must detect a plausible wrong sample even with repaired CRC.
    auto altered=bytes;altered[118]^=0x40;project_pcm::put32(altered.data()+altered.size()-4,oracle::crc(std::span(altered).first(altered.size()-4)));
    check(!oracle::valid(altered,config));altered=bytes;altered.pop_back();check(!oracle::valid(altered,config));
    project_pcm::View view;check(project_pcm::inspect(bytes,65536,view));
    LooplexAdapter fresh(oracle::rate);check(fresh.prepare(oracle::rate)&&project_loops::restoreStaged(view,0,fresh));
    l.fill(0);r.fill(0);std::array<float,2*oracle::blockFrames> pcm{};
    for(unsigned block=0;block<2*oracle::blocks;++block){
        fresh.processReplacing(in,out,int(l.size()));check(fresh.finite());
        for(unsigned i=0;i<l.size();++i){pcm[2*i]=a[i];pcm[2*i+1]=b[i];}
        check(oracle::playback(bytes,pcm,block));
        if(block==0){pcm[0]+=.01f;check(!oracle::playback(bytes,pcm,block));}
    }
    std::printf("%zu byte envelope, %u recorded stereo frames, %u replayed frames; independent wire/PCM oracles and negative controls PASS\n",bytes.size(),oracle::frames,2*oracle::frames);
}
