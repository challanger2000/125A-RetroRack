#include "BridgeProvider.hpp"
#include "PackedOriginals.hpp"
#include "HostRuntime.hpp"
#include <iostream>
using namespace retrorack;
static void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
static void packedArchiveSmoke(const std::filesystem::path& base){
    namespace pack=plugin::archive;
    struct TestDirectory {
        std::filesystem::path path;
        ~TestDirectory(){std::error_code ec;std::filesystem::remove_all(path,ec);}
    } test{base/(std::wstring(L"pack-test-")+juce::Uuid().toString().toWideCharPointer())};
    check(std::filesystem::create_directory(test.path),"test directory");
    const auto makePack=[&](bool invalid){
        juce::ZipFile::Builder builder;
        for(std::size_t i=0;i<pack::names.size();++i){
            std::vector<std::uint8_t> data(257+i,static_cast<std::uint8_t>(i+1));
            const auto name=invalid&&i==0?juce::String("../outside.dll"):juce::String(pack::names[i]);
            builder.addEntry(std::make_unique<juce::MemoryInputStream>(data.data(),data.size(),true),9,name,juce::Time(2020,0,1,0,0));
        }
        juce::MemoryOutputStream out;
        check(builder.writeToStream(out,nullptr),"fixture archive write");
        const auto* start=static_cast<const std::uint8_t*>(out.getData());
        return std::vector<std::uint8_t>(start,start+out.getDataSize());
    };
    const auto bytes=makePack(false),malformed=makePack(true);
    const auto path=test.path/L"RetroRack.dat",badPath=test.path/L"invalid.dat";
    pack::writeNew(path,bytes);pack::writeNew(badPath,malformed);
    auto a=pack::PackedOriginals::open(path,pack::sha256(bytes));
    auto b=pack::PackedOriginals::open(path,pack::sha256(bytes));
    const auto dir=a->directory();
    check(a==b&&std::filesystem::is_directory(dir),"instances do not share verified stage");
    std::size_t count=0;for(const auto& item:std::filesystem::directory_iterator(dir)){check(item.is_regular_file(),"staged nonfile");++count;}
    check(count==23,"staged file count");
    for(std::size_t i=0;i<pack::names.size();++i){
        pack::FileHandle file(CreateFileW((dir/pack::names[i]).c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr));
        check(file.valid()&&pack::readBounded(file.get())==std::vector<std::uint8_t>(257+i,static_cast<std::uint8_t>(i+1)),"staged bytes differ");
        pack::FileHandle write(CreateFileW((dir/pack::names[i]).c_str(),GENERIC_WRITE,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr));
        check(!write.valid(),"staged file writable");
    }
    const auto reject=[&](const std::filesystem::path& file,std::string_view hash){
        bool failed=false;try{(void)pack::PackedOriginals::open(file,hash);}catch(const std::exception&){failed=true;}check(failed,"invalid archive accepted");
    };
    reject(path,std::string(64,'0'));
    reject(badPath,pack::sha256(malformed));
    reject(test.path/L"missing.dat",pack::sha256(bytes));
    a.reset();check(std::filesystem::exists(dir),"stage removed while referenced");
    b.reset();check(!std::filesystem::exists(dir),"stage not cleaned after last reference");
    std::cout<<"NATIVE_PACKED_ORIGINALS_PASS: 23 exact payloads, shared stage, denied writes, hash/path/missing negatives, cleanup\\n";
}
int wmain(int argc,wchar_t** argv){
    if(argc!=3)return 2;
    try {
        auto path=std::filesystem::absolute(argv[1]);auto hash=std::filesystem::path(argv[2]).string();
        packedArchiveSmoke(path);
        bool rejected=false;try{plugin::loadBridgeBackend(path,std::string(64,'0'));}catch(...){rejected=true;}check(rejected,"bad SHA accepted");
        rejected=false;try{plugin::loadBridgeBackend(path/L"missing",hash);}catch(...){rejected=true;}check(rejected,"missing engine accepted");
        auto backend=plugin::loadBridgeBackend(path,hash);check(backend->effects().size()==1&&backend->effects()[0].presets.size()==1,"catalog");
        HostRuntime host(*backend,48000);check(host.append(0)==HostRuntime::Result::accepted,"append");check(host.parameter(1,0,3)==HostRuntime::Result::accepted,"parameter");
        std::vector<std::uint8_t> bytes;check(host.save(bytes),"save");HostRuntime fresh(*backend,48000);check(fresh.restore(bytes)==HostRuntime::Result::accepted,"restore");
        std::array<float,192> l{},r{},a{},b{};l.fill(1);r.fill(-2);a=l;b=r;host.process(l.data(),r.data(),192);fresh.process(a.data(),b.data(),13);fresh.process(a.data()+13,b.data()+13,179);
        for(std::size_t i=0;i<l.size();++i)check(l[i]==(i<64?0.f:3.f)&&r[i]==(i<64?0.f:-6.f)&&l[i]==a[i]&&r[i]==b[i],"bridge PCM");
        l.fill(2345);r.fill(-2);host.process(l.data(),r.data(),64);
        l.fill(0);r.fill(0);host.process(l.data(),r.data(),192);
        check(l[191]==1&&r[191]==1,"fixture tail positive control");
        host.resetAudioTimeline();l.fill(0);r.fill(0);host.process(l.data(),r.data(),192);
        for(std::size_t i=0;i<l.size();++i)check(l[i]==0&&r[i]==0,"bridge reset must clear effect history");
        l.fill(1);r.fill(-2);host.process(l.data(),r.data(),192);
        check(l[191]==3&&r[191]==-6,"bridge reset preserves gain");
        check(host.parameter(1,0,9)==HostRuntime::Result::invalid,"invalid parameter");
        l.fill(1234);r.fill(-2);host.process(l.data(),r.data(),64);
        check(host.hasRenderFailure(),"engine failure status ignored");
        l.fill(1);r.fill(-2);host.process(l.data(),r.data(),64);check(l[0]==1234&&r[0]==-2,"finite failed output must be dry");
        check(host.recoverFailures()==HostRuntime::Result::accepted,"bridge recovery");
        for(int i=0;i<5;++i){l.fill(1);r.fill(-2);host.process(l.data(),r.data(),64);}
        check(!host.hasRenderFailure()&&l[0]==3&&r[0]==-6,"recovered bridge PCM");
        std::cout<<"NATIVE_GENERIC_BRIDGE_PASS: hash rejection, catalog, create, control, recall, partition and exact stereo PCM\n";return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
