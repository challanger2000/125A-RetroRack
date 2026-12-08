#define main stockHostMain
#include "vst3_host.cpp"
#undef main

static Stream orderingProject(bool reverse){
    Stream state;
    for (auto v : {0x3152444du,920u,0x3f800000u,0u,9u,2u}) encode32(state,v);
    auto row=[&](bool drive){
        state.data.push_back(0);
        state.data.push_back(drive?0:3);
        for(unsigned k=0;k<14;++k)encodeFloat(state,k==0&&drive?1.f:k==2?(drive?.5f:.75f):0.f);
    };
    row(!reverse);
    row(reverse);
    encode32(state,crc32(state.data));
    return state;
}
int main(int argc,char** argv){
    try{
        require(argc==2,"pass module");
        const auto signedRoot=[](double x){return std::copysign(std::sqrt(std::abs(x)),x);};
        const auto gain=std::sqrt(10.);
        unsigned tests=0;
        for(auto rate:{44100.,48000.,50000.,64000.,88200.,96000.})
          for(auto mode:{kRealtime,kOffline})
            for(bool reversed:{false,true}){
                Host host(argv[1]);
                auto state=orderingProject(reversed);
                require(host.recall(state),"admit two independent bank identities");
                host.start(rate,mode);
                const auto pcm=host.run(nullptr,.09f,-.16f);
                const auto predict=[&](double x){return reversed?signedRoot(gain*x):gain*signedRoot(x);};
                for(unsigned i=0;i<128;++i){
                    require(std::abs(double(pcm[2*i])-predict(.09))<4e-6&&
                            std::abs(double(pcm[2*i+1])-predict(-.16))<4e-6,"serial order complete PCM");
                }
                require(host.state().data==state.data,"serialized bank IDs and row order");
                std::printf("rate=%.0f mode=%d reverse=%d PCM=(%.9g,%.9g) expected=(%.9g,%.9g)\n",
                    rate,int(mode),reversed,pcm[0],pcm[1],predict(.09),predict(-.16));
                ++tests;
                host.close();
            }
        std::printf("24 noncommuting-order hosts, %u stereo frames checked\n",128*tests);
        return tests!=24;
    }catch(const std::exception& e){std::fprintf(stderr,"%s\n",e.what());return 1;}
}
