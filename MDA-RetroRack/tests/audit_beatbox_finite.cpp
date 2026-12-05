// Audit-only strengthened copy; exercises real BeatBox DSP and state.
#include "AuditBeatBoxFiniteOracle.hpp"
#include <limits>
#include "../src/ProjectLoopState.hpp"
#include <cstdio>
#include <cstdlib>
#include <source_location>
using namespace mda_rack;
namespace oracle=beatbox_host_oracle;
namespace pp=project_pcm;
static void check(bool b,std::source_location loc=std::source_location::current()){
    if(!b){std::fprintf(stderr,"%u: check failed\n",loc.line());std::abort();}
}
static std::vector<uint8_t> config(){
    std::vector<uint8_t> c(pp::configHeader+pp::configRow+4);
    pp::put32(c.data(),pp::legacyMagic);pp::put32(c.data()+4,920);pp::put32(c.data()+8,0x3f800000u);
    pp::put32(c.data()+16,1);pp::put32(c.data()+20,1);c[24]=30;
    for(unsigned k=0;k<14;++k)pp::put32(c.data()+26+4*k,std::bit_cast<uint32_t>(k==2||k==5||k==8?.5f:0.f));
    pp::put32(c.data()+c.size()-4,pp::crc32(pp::Bytes(c).first(c.size()-4)));return c;
}
int main(){
    const auto c=config();auto source=std::make_unique<BeatBoxDSP>(48000);
    auto cap=std::make_unique<BeatBoxCapture>();source->attachCapture(*cap);
    std::array<float,128> l{},r{},a{},b{};const float* in[]{l.data(),r.data()};float* out[]{a.data(),b.data()};
    for(unsigned voice=0;voice<3;++voice){
        source->setParameter(10,voice==0?.5f:voice==1?.7f:1.f);
        for(unsigned block=0;block<oracle::blocks;++block){
            l.fill(oracle::left(voice,block));r.fill(oracle::right(voice,block));source->processReplacing(in,out,128);
            for(unsigned i=0;i<128;++i)check(a[i]==.5f*(l[i]+r[i])&&b[i]==a[i]);
        }
    }
    source->setParameter(10,0.f);source->finishRecall();
    project_loops::Capture capture;std::array<project_loops::Entry,1> rows{{{0,nullptr,cap.get()}}};
    std::vector<uint8_t> state;check(capture.captureAtBoundary(rows)&&capture.encode(c,65536,state));capture.release();
    oracle::Kit original;check(oracle::inspect(state,c,48000,original));
    pp::View v;check(pp::inspect(state,65536,v));
    unsigned frames=0,invalidRejected=0,finiteRejected=0;
    for(float rate:{48000.f,96000.f}){
        auto fresh=std::make_unique<BeatBoxDSP>(rate);check(project_loops::restoreBeatBoxStaged(v,0,*fresh));
        auto mirror=std::make_unique<BeatBoxCapture>();fresh->attachCapture(*mirror);rows[0].box=mirror.get();
        std::vector<uint8_t> saved;check(capture.captureAtBoundary(rows)&&capture.encode(c,65536,saved));capture.release();
        oracle::Kit kit;check(oracle::inspect(saved,c,rate,kit));
        if(rate==48000)check(saved==state);
        l.fill(0);r.fill(0);
        for(unsigned first=0;first<kit.length+256;first+=128){
            fresh->processReplacing(in,out,128);std::array<float,256> pcm{};
            for(unsigned i=0;i<128;++i){pcm[2*i]=a[i];pcm[2*i+1]=b[i];}
            check(oracle::playback(kit,pcm,first));frames+=128;
            if(first==0){
                const auto correct=pcm;
                for(unsigned j=0;j<pcm.size();++j){
                    for(float invalid:{std::numeric_limits<float>::quiet_NaN(),std::numeric_limits<float>::infinity(),-std::numeric_limits<float>::infinity()}){
                        pcm=correct;pcm[j]=invalid;check(!oracle::playback(kit,pcm,first));++invalidRejected;
                    }
                    pcm=correct;pcm[j]+=.01f;check(!oracle::playback(kit,pcm,first));++finiteRejected;
                }
                pcm=correct;pcm.fill(std::numeric_limits<float>::quiet_NaN());
                check(!oracle::playback(kit,pcm,first));++invalidRejected;
                check(oracle::playback(kit,correct,first));
            }
        }
    }
    check(invalidRejected==1538&&finiteRejected==512);
    std::printf("BEATBOX_FINITE_ORACLE invalid_rejected=%u finite_rejected=%u real_playback_frames=%u\n",invalidRejected,finiteRejected,frames);
    auto bad=state;bad[12+86+8+24]^=0x40;pp::put32(bad.data()+bad.size()-4,oracle::crc(std::span(bad).first(bad.size()-4)));
    check(!oracle::inspect(bad,c,48000,original));
    std::printf("BeatBox independent host oracle: 3072 recorded, %u replayed stereo frames, 48/96 kHz, repaired CRC and PCM negatives PASS\n",frames);
}
