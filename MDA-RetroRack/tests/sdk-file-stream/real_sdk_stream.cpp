// Real Steinberg SDK FileStream and ReadOnlyBStream, not a local mock.
// Use the same public host and independent wire fixtures as the main suite.
#define main mda_existing_host_main
#include "../vst3_host.cpp"
#undef main
#include "public.sdk/source/vst/vstpresetfile.h"
#include <filesystem>
#include <fstream>
#include <iterator>

namespace {
struct ReleaseStream {
    IBStream* stream;
    ~ReleaseStream(){if(stream)stream->release();}
};
void writeFixture(const std::filesystem::path& path,const Stream& state){
    std::ofstream out(path,std::ios::binary|std::ios::trunc);
    out.write(reinterpret_cast<const char*>(state.data.data()),std::streamsize(state.data.size()));
    out.close();require(bool(out),"write file fixture");
}
void readState(Host& h,const std::filesystem::path& path,bool bounded,
               std::size_t length,bool accepted){
    ReleaseStream raw{Steinberg::Vst::FileStream::open(path.string().c_str(),"rb")};
    require(raw.stream,"SDK FileStream open");
    if(bounded){
        Steinberg::Vst::ReadOnlyBStream slice(raw.stream,0,static_cast<Steinberg::TSize>(length));
        require((h.component->setState(&slice)==kResultOk)==accepted,"SDK bounded stream recall result");
    }else{
        require((h.component->setState(raw.stream)==kResultOk)==accepted,"SDK direct stream recall result");
    }
}
void verifyMixed(Host& h){
    for(unsigned b=0;b<5;++b){
        auto pcm=h.run(nullptr,0.f,0.f);
        for(unsigned i=0;i<128;++i)for(unsigned ch=0;ch<2;++ch){
            const unsigned at=b*128+i;
            const double clip=at+1<codex_state::snareFrames?(1.+.0001)*codex_state::snare(ch,at+1):0.;
            const double loop=double(codex_state::loopWord(ch,at%codex_state::loopFrames))/32768.;
            const double want=(clip+loop)*codex_state::masterMix*std::pow(10.,4.*(double(codex_state::trimNormal)-1.));
            require(std::isfinite(pcm[2*i+ch])&&std::abs(double(pcm[2*i+ch])-want)<2.e-7,"SDK recorded playback");
        }
    }
}
}
int main(int argc,char** argv){
    try{
        require(argc==3,"module and new scratch directory required");
        const std::filesystem::path dir(argv[2]);
        require(std::filesystem::create_directory(dir),"scratch directory must be new");
        struct Cleanup{std::filesystem::path path;~Cleanup(){std::error_code e;std::filesystem::remove_all(path,e);}} cleanup{dir};
        unsigned accepted=0,rejected=0;
        for(unsigned rate:{44100u,48000u,88200u,96000u}){
            for(bool mixed:{false,true}){
                const auto before=project(.5f,.5f);
                const auto desired=mixed?codex_state::authoredMixedProject(rate):project(.75f,.5f);
                const auto input=dir/"input.state";
                writeFixture(input,desired);
                for(bool bounded:{false,true}){
                    Host h(argv[1]);require(h.recall(before),"initial state");h.start(rate);
                    expect(h.run(),1.f);
                    readState(h,input,bounded,desired.data.size(),true);
                    require(h.state().data==desired.data,"SDK recall exact state bytes");
                    if(mixed)verifyMixed(h);else expect(h.run(),std::sqrt(10.f));
                    const auto saved=dir/"saved.state";
                    {
                        ReleaseStream raw{Steinberg::Vst::FileStream::open(saved.string().c_str(),"wb")};
                        require(raw.stream&&h.component->getState(raw.stream)==kResultOk,"SDK actual file save");
                    }
                    std::ifstream in(saved,std::ios::binary);
                    std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(in)),{});
                    require(in.is_open()&&!in.bad()&&bytes==desired.data,"actual SDK saved bytes");
                    ++accepted;
                    auto wrong=desired;wrong.data.back()^=1;
                    const auto bad=dir/"bad.state";writeFixture(bad,wrong);
                    readState(h,bad,bounded,wrong.data.size(),false);
                    require(h.state().data==desired.data,"CRC rollback");
                    wrong=desired;wrong.data.pop_back();writeFixture(bad,wrong);
                    readState(h,bad,bounded,wrong.data.size(),false);
                    require(h.state().data==desired.data,"truncated file rollback");
                    rejected+=2;h.close();
                }
            }
        }
        require(accepted==16&&rejected==32,"actual SDK stream coverage");
        std::printf("CODEX_REAL_SDK_STREAM accepted=%u rejected=%u exact state and audio PASS\n",accepted,rejected);
        return 0;
    }catch(const std::exception& e){std::fprintf(stderr,"SDK_STREAM_FAIL %s\n",e.what());return 1;}
}
