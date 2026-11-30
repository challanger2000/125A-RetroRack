#include "BridgeProvider.hpp"
#include "HostRuntime.hpp"
#include <iostream>
using namespace retrorack;
static void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
int wmain(int argc,wchar_t** argv){
    if(argc!=3)return 2;
    try {
        auto path=std::filesystem::absolute(argv[1]);auto hash=std::filesystem::path(argv[2]).string();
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
