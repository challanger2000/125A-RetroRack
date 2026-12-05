#include "../src/ProjectCaptureMailbox.hpp"
#include <cstdio>
#include <cstdlib>
#include <source_location>
#include <thread>
using namespace mda_rack;
using namespace project_loops;
namespace pp=project_pcm;
static void check(bool b,std::source_location loc=std::source_location::current()){
    if(!b){std::fprintf(stderr,"%u: check failed\n",loc.line());std::abort();}
}
static std::vector<uint8_t> config(bool reorder=false,bool seeded=false){
    std::vector<uint8_t> c(pp::configHeader+4*pp::configRow+4);
    pp::put32(c.data(),seeded?voc_seed::configMagic:pp::legacyMagic);pp::put32(c.data()+4,920);pp::put32(c.data()+8,0x3f800000u);
    pp::put32(c.data()+16,(1u<<3)|(1u<<9)|(1u<<11)|(1u<<15));pp::put32(c.data()+20,4);
    const std::array<std::array<uint8_t,2>,4> rows{{{30,9},{32,3},{30,11},{0,15}}};
    for(unsigned i=0;i<rows.size();++i)std::copy(rows[reorder?3-i:i].begin(),rows[reorder?3-i:i].end(),c.begin()+pp::configHeader+i*pp::configRow);
    if(seeded){
        auto* row=c.data()+pp::configHeader+(reorder?0:3)*pp::configRow;
        row[0]=26;
        const voc_seed::Controls controls{.5f,.5f,.2f,.5f,.35f};
        for(unsigned k=0;k<controls.size();++k)pp::put32(row+2+4*k,std::bit_cast<uint32_t>(controls[k]));
        pp::put32(row+22,std::bit_cast<uint32_t>(.75f));
    }
    pp::put32(c.data()+c.size()-4,pp::crc32(pp::Bytes(c).first(c.size()-4)));return c;
}
static void record(BeatBoxDSP& box,unsigned voice,float level,unsigned count){
    box.setParameter(10,voice==0?.5f:voice==1?.7f:1.f);
    std::vector<float> l(count,level),r(count,-level*.5f),a(count),b(count);
    const float* in[]{l.data(),r.data()};float* out[]{a.data(),b.data()};
    box.processReplacing(in,out,int(count));box.setParameter(10,0.f);check(box.finite());
}
static std::vector<uint8_t> kitBytes(const BeatBoxDSP& box){
    std::vector<uint8_t> bytes;check(beatbox_wire::encode(box.kit(),1280024,bytes));return bytes;
}
static void verify(const std::vector<uint8_t>& bytes,const std::vector<uint8_t>& c,const std::vector<uint8_t>& a,const std::vector<uint8_t>& b,std::span<const int16_t> pcm){
    pp::View v;check(pp::inspect(bytes,bytes.size(),v)&&v.mixed&&!v.legacy&&pp::get32(bytes.data())==0x3352444d);
    check(std::equal(v.configuration.begin(),v.configuration.end(),c.begin(),c.end()));
    check(std::equal(v.payloads[9].begin(),v.payloads[9].end(),a.begin(),a.end()));
    check(std::equal(v.payloads[11].begin(),v.payloads[11].end(),b.begin(),b.end()));
    check(v.payloads[15].empty());recorded_pcm::Owned loop;
    check(recorded_pcm::decode(v.payloads[3],loop)&&std::equal(loop.samples.begin(),loop.samples.end(),pcm.begin(),pcm.end()));
    auto fresh=std::make_unique<BeatBoxDSP>(48000.f);check(restoreBeatBoxStaged(v,9,*fresh)&&kitBytes(*fresh)==a);
    check(restoreBeatBoxStaged(v,11,*fresh)&&kitBytes(*fresh)==b);
    float rate=0;check(beatBoxPreparationRate(v,9,44100,false,rate)&&rate==48000);
    check(beatBoxPreparationRate(v,9,44100,true,rate)&&rate==44100&&!beatBoxPreparationRate(v,3,48000,true,rate));
}
int main(){
    LooplexAdapter loop(48000);check(loop.prepare(48000));
    auto a=std::make_unique<BeatBoxDSP>(48000),b=std::make_unique<BeatBoxDSP>(48000);
    auto ac=std::make_unique<BeatBoxCapture>(),bc=std::make_unique<BeatBoxCapture>();a->attachCapture(*ac);b->attachCapture(*bc);
    const std::array<Entry,3> rows{{{9,nullptr,ac.get()},{3,&loop},{11,nullptr,bc.get()}}};
    std::array<int16_t,514> pcm{},changed{};pcm.fill(1024);changed.fill(-2048);
    AudioEpoch epoch;CaptureMailbox box;unsigned cases=0,rejections=0;
    std::vector<uint8_t> data;
    for(unsigned i=0;i<24;++i){
        epoch.begin();record(*a,2,.25f,257+i);record(*b,1,.5f,511+i);check(loop.restoreRecordedPcm({48000,10,pcm}));epoch.end();
        const auto first=kitBytes(*a),second=kitBytes(*b),c=config(i%2!=0,i>=12);
        check(box.begin(rows));box.service([]{});check(box.ready());
        epoch.begin();record(*a,2,.125f,63);record(*b,1,.375f,61);check(loop.restoreRecordedPcm({48000,10,changed})==false);epoch.end();
        // Looplex exclusive restore rejects a retained snapshot. BeatBox
        // actual overwrites are accepted and old kit pages remain frozen.
        check(box.encode(c,2097152,data));verify(data,c,first,second,pcm);
        auto old=data;check(!box.encode(c,data.size()-1,data)&&data==old);++rejections;
        box.cancel();check(box.idle()&&ac->idle()&&bc->idle());
        check(loop.restoreRecordedPcm({48000,10,changed}));
        const auto nowA=kitBytes(*a),nowB=kitBytes(*b);const auto token=epoch.read();
        check(encodeLiveIfUnchanged(c,rows,2097152,epoch,token,data));verify(data,c,nowA,nowB,changed);
        old=data;epoch.begin();check(!encodeLiveIfUnchanged(c,rows,2097152,epoch,epoch.read(),data)&&data==old);epoch.end();++rejections;
        check(!encodeLiveIfUnchanged(c,rows,2097152,epoch,token,data)&&data==old);++rejections;
        // The same encoder's final epoch check must reject a real recording
        // change after it already copied the first BeatBox payload.
        unsigned copied=0;auto begin=epoch.read();
        check(!encodeRows(c,rows,2097152,[](const LooplexAdapter& l,Shape& s){return l.describeLive(s.rate,s.seconds,s.frames);},
            [&](const LooplexAdapter& l,const Shape& s,std::span<uint8_t> dest){
                const bool result=l.writeLiveLE(s.rate,s.seconds,dest);++copied;
                std::thread audio([&]{epoch.begin();record(*a,2,.75f,127);epoch.end();});audio.join();return result;
            },[&]{return epoch.unchanged(begin);},data)&&copied==1&&data==old);++rejections;
        // Reject missing/incorrect records, even with no corruption of CRC.
        check(!encodeLiveIfUnchanged(c,std::span(rows).subspan(1),2097152,epoch,epoch.read(),data)&&data==old);++rejections;
        auto malformed=data;const auto firstRecord=pp::envelopeHeader+c.size();pp::put32(malformed.data()+firstRecord,3);
        pp::put32(malformed.data()+malformed.size()-4,pp::crc32(pp::Bytes(malformed).first(malformed.size()-4)));
        pp::View view;check(!pp::inspect(malformed,2097152,view));++rejections;
        malformed=data;pp::put32(malformed.data()+firstRecord+8+24,0x7fc00000);
        pp::put32(malformed.data()+malformed.size()-4,pp::crc32(pp::Bytes(malformed).first(malformed.size()-4)));
        check(!pp::inspect(malformed,2097152,view));++rejections;
        // Pre-existing capture must not be cancelled by failed mixed group.
        check(bc->request());check(box.begin(rows));box.service([]{});check(!box.ready());box.cancel();check(ac->idle()&&!bc->idle()&&bc->cancel());++rejections;
        if(i>=12){
            // Mutate only the VocInput history, with both enclosing CRCs
            // repaired. Neither the parser nor encoder may accept it.
            auto badConfig=c;const auto offset=pp::configHeader+(i%2?0:3)*pp::configRow+22;
            pp::put32(badConfig.data()+offset,0x7fc00000u);
            pp::put32(badConfig.data()+badConfig.size()-4,pp::crc32(pp::Bytes(badConfig).first(badConfig.size()-4)));
            auto malformed=data;
            std::copy(badConfig.begin(),badConfig.end(),malformed.begin()+pp::envelopeHeader);
            pp::put32(malformed.data()+malformed.size()-4,pp::crc32(pp::Bytes(malformed).first(malformed.size()-4)));
            pp::View view;check(pp::inspect(data,2097152,view));
            const auto prior=view.configuration.data();
            check(!pp::inspect(malformed,2097152,view)&&view.configuration.data()==prior);++rejections;
            check(!encodeLiveIfUnchanged(badConfig,rows,2097152,epoch,epoch.read(),data)&&data==old);++rejections;
        }
        ++cases;
    }
    const auto c=config();std::array<pp::Record,1> oldRecords{{{3,{48000,10,pcm}}}};
    check(pp::encode(c,oldRecords,2097152,data));pp::View v;check(pp::inspect(data,2097152,v)&&!v.mixed&&!v.legacy);
    auto factory=std::make_unique<BeatBoxDSP>(44100);auto factoryBefore=kitBytes(*factory);check(restoreBeatBoxStaged(v,9,*factory)&&kitBytes(*factory)==factoryBefore);
    check(pp::inspect(c,2097152,v)&&v.legacy&&restoreBeatBoxStaged(v,11,*factory));
    // MDR4 inside the old Looplex-only envelope, with legacy BeatBox factory.
    const auto seededConfig=config(false,true);
    check(pp::encode(seededConfig,oldRecords,2097152,data)&&pp::inspect(data,2097152,v)&&!v.mixed&&!v.legacy);
    check(std::equal(v.configuration.begin(),v.configuration.end(),seededConfig.begin(),seededConfig.end()));
    check(restoreBeatBoxStaged(v,9,*factory)&&kitBytes(*factory)==factoryBefore);
    // Parameter-only mailbox requests must be explicitly opted in. Service
    // exactly once; a cancelled request must never invoke its callback.
    unsigned callbacks=0;
    check(!box.begin({}));check(box.begin({},true));box.cancel();
    box.service([&]{++callbacks;});check(callbacks==0&&box.idle());
    check(box.begin({},true));box.service([&]{++callbacks;});box.service([&]{++callbacks;});
    check(callbacks==1&&box.ready());box.cancel();check(box.idle());
    std::printf("%u mixed rack round trips, %u deterministic rejections, MDR1/MDR2/MDR3/MDR4 compatibility and parameter-only mailbox PASS\n",cases,rejections);
}
