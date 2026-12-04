#include "../src/ProjectLoopState.hpp"
#include <cstdio>
#include <cstdlib>
#include <numbers>
#include <chrono>
#include <string_view>
using namespace mda_rack;
static void check(bool b){if(!b)std::abort();}
static constexpr double pi=std::numbers::pi_v<double>;
static int16_t tone(unsigned n,unsigned rate,unsigned hz,double amp) {
    return int16_t(std::lround(amp*std::sin(2*pi*hz*n/rate)));
}
static LooplexAdapter::Snapshot capture(LooplexAdapter& loop) {
    LooplexAdapter::Snapshot s;check(loop.requestSnapshot()&&loop.serviceSnapshot()&&loop.copySnapshot(s)&&loop.releaseSnapshot());return s;
}
int main(int argc,char** argv){
    unsigned conversions=0,constantCases=0,edgeCases=0;
    double worst=0,alias=0;
    for(unsigned src:{44100u,48000u,96000u})for(unsigned dst:{44100u,48000u,96000u}){
        // 10 ms periodic fixture, exact 100 Hz fundamental. Independent stereo tones.
        for(unsigned freq:{100u,1000u,10000u,17000u}){
            std::vector<int16_t> pcm(2*(src/100));
            for(unsigned i=0;i<src/100;++i){pcm[2*i]=tone(i,src,freq,12000);pcm[2*i+1]=tone(i,src,700,6000);}
            recorded_pcm::Owned out;
            check(recorded_pcm::convertRate({src,11,pcm},dst,out)&&out.rate==dst&&out.seconds==11&&out.samples.size()==2*(dst/100));
            if(src==dst)check(pcm==out.samples);
            double error=0,energy=0;
            for(unsigned i=0;i<dst/100;++i){
                double left=12000*std::sin(2*pi*freq*i/dst),right=6000*std::sin(2*pi*700*i/dst);
                error+=std::pow(out.samples[2*i]-left,2)+std::pow(out.samples[2*i+1]-right,2);
                energy+=left*left+right*right;
            }
            const double ratio=std::sqrt(error/energy);worst=std::max(worst,ratio);check(ratio<.001);++conversions;
        }
        for(unsigned frames:{0u,1u,2u,17u,441u}){
            std::vector<int16_t> pcm(2*frames);
            for(unsigned i=0;i<frames;++i){pcm[2*i]=-32768;pcm[2*i+1]=32767;}
            recorded_pcm::Owned out;check(recorded_pcm::convertRate({src,10,pcm},dst,out));
            const auto expect=frames?std::max(1u,(frames*dst+src/2)/src):0u;
            check(out.samples.size()==2*expect&&out.rate==dst&&out.seconds==10);
            for(unsigned i=0;i<expect;++i)check(out.samples[2*i]==-32768&&out.samples[2*i+1]==32767);
            ++constantCases;
        }
        if(src>dst){
            // Above target Nyquist, below source Nyquist: alias must be removed.
            const unsigned hz=((src+dst)/4/100)*100;
            std::vector<int16_t> pcm(2*(src/100));
            for(unsigned i=0;i<src/100;++i)pcm[2*i]=tone(i,src,hz,12000);
            recorded_pcm::Owned out;check(recorded_pcm::convertRate({src,10,pcm},dst,out));
            double sq=0;for(unsigned i=0;i<dst/100;++i){sq+=double(out.samples[2*i])*out.samples[2*i];check(out.samples[2*i+1]==0);}
            const double ratio=std::sqrt(sq/(dst/100))/(12000/std::sqrt(2.));alias=std::max(alias,ratio);check(ratio<.001);
        }
        LooplexAdapter from(src),to(dst);check(from.prepare(src)&&to.prepare(dst));
        std::vector<int16_t> pcm(2*(src/100));for(unsigned i=0;i<src/100;++i){pcm[2*i]=tone(i,src,1000,12000);pcm[2*i+1]=tone(i,src,700,6000);}
        check(from.restoreRecordedPcm({src,11,pcm}));
        check(from.requestSnapshot());check(!project_loops::migrateQuiescent(from,to));check(from.serviceSnapshot()&&from.releaseSnapshot());
        check(project_loops::migrateQuiescent(from,to));
        check(capture(from).samples==pcm);
        auto saved=capture(to);check(saved.rate==dst&&saved.seconds==11&&saved.samples.size()==2*(dst/100));
        std::vector<float> z(dst/100),l(dst/100),r(dst/100);const float* in[]{z.data(),z.data()};float* out[]{l.data(),r.data()};
        to.processReplacing(in,out,int(z.size()));check(to.finite());
        for(unsigned i=0;i<z.size();++i){check(l[i]==float(saved.samples[2*i])/32768.f&&r[i]==float(saved.samples[2*i+1])/32768.f);check(std::abs(l[i]-tone(i,dst,1000,12000)/32768.f)<.0003f&&std::abs(r[i]-tone(i,dst,700,6000)/32768.f)<.0003f);}
        // Exercise the real versioned project envelope on the new target rate.
        using namespace project_pcm;
        std::vector<std::uint8_t> config(configHeader+configRow+4);
        put32(config.data(),legacyMagic);put32(config.data()+4,920);
        put32(config.data()+8,0x3f800000u);put32(config.data()+16,8);put32(config.data()+20,1);
        config[configHeader]=looplexType;config[configHeader+1]=3;
        put32(config.data()+config.size()-4,crc32(Bytes(config).first(config.size()-4)));
        const std::array<Record,1> records{{{3,{src,11,pcm}}}};
        std::vector<std::uint8_t> state;View view;
        check(encode(config,records,8192,state)&&inspect(state,8192,view));
        to.finishRecall();check(project_loops::restoreStaged(view,3,to));
        check(capture(to).samples==saved.samples);
        to.processReplacing(in,out,int(z.size()));check(to.finite());
        for(unsigned i=0;i<z.size();++i)check(l[i]==float(saved.samples[2*i])/32768.f&&r[i]==float(saved.samples[2*i+1])/32768.f);
        ++edgeCases;
    }
    // A nonstandard rate/length ratio requiring phase interpolation.
    {
        constexpr unsigned src=44101,dst=48013,frames=1234;
        constexpr unsigned dest=(frames*dst+src/2)/src;
        static_assert(dest/std::gcd(frames,dest)>1024);
        std::vector<int16_t> pcm(2*frames);
        for(unsigned i=0;i<frames;++i){pcm[2*i]=tone(i,frames,251,12000);pcm[2*i+1]=tone(i,frames,7,6000);}
        recorded_pcm::Owned out;check(recorded_pcm::convertRate({src,10,pcm},dst,out)&&out.samples.size()==2*dest);
        for(unsigned i=0;i<dest;++i){check(std::abs(int(out.samples[2*i])-tone(i,dest,251,12000))<=2);check(std::abs(int(out.samples[2*i+1])-tone(i,dest,7,6000))<=2);}
    }
    recorded_pcm::Owned out{1,2,{3,4}};
    std::array<int16_t,3> bad{1,2,3};check(!recorded_pcm::convertRate({48000,10,bad},96000,out));
    check(!recorded_pcm::convertRate({48000,10,{}},32000,out));check(!recorded_pcm::convertRate({48000,201,{}},96000,out));
    check(out.rate==1&&out.seconds==2&&out.samples==std::vector<int16_t>({3,4}));
    std::printf("%u tone conversions, %u edge/DC cases, %u real adapter migrations; max relative RMS error %.9g, max alias ratio %.9g PASS\n",conversions,constantCases,edgeCases,worst,alias);
    if(argc==2&&std::string_view(argv[1])=="--full"){
        std::vector<int16_t> pcm(2u*96000u*200u);
        for(std::size_t i=0;i<pcm.size();i+=2){pcm[i]=12345;pcm[i+1]=-23456;}
        const auto start=std::chrono::steady_clock::now();
        check(recorded_pcm::convertRate({96000,200,pcm},44100,out)&&out.samples.size()==2u*44100u*200u);
        const auto stop=std::chrono::steady_clock::now();
        for(std::size_t i=0;i<out.samples.size();i+=2)check(out.samples[i]==12345&&out.samples[i+1]==-23456);
        std::printf("200s full-capacity synthetic 96->44.1 kHz, %zu stereo frames, exact DC, %.3f seconds conversion PASS\n",out.samples.size()/2,std::chrono::duration<double>(stop-start).count());
    }
}
