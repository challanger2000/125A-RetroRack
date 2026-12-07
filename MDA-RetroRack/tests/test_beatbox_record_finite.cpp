#include "../src/BeatBoxDSP.hpp"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <memory>
#include <vector>
using namespace mda_rack;
static void check(bool b,const char* why){if(!b){std::fprintf(stderr,"BeatBox recording: %s\n",why);std::abort();}}
static void checkCapture(BeatBoxCapture& cap,bool frozen,BeatBoxKit k){
    const std::array<uint32_t,5> meta{std::bit_cast<uint32_t>(k.rate),k.recorded,uint32_t(k.hats.size()),uint32_t(k.kicks.size()),uint32_t(k.snareLeft.size())};
    for(size_t i=0;i<meta.size();++i){uint32_t word=0;check(cap.readWord(frozen,i,word)&&word==meta[i],"capture shape");}
    unsigned ch=0;for(auto a:{k.hats,k.kicks,k.snareLeft,k.snareRight}){
        for(size_t i=0;i<a.size();++i){uint32_t word=0;check(cap.readWord(frozen,BeatBoxCapture::offsets[ch]+i,word)&&word==std::bit_cast<uint32_t>(a[i])&&std::isfinite(a[i]),"capture PCM");}++ch;
    }
}
int main(){
    constexpr float max=std::numeric_limits<float>::max(),nan=std::numeric_limits<float>::quiet_NaN(),inf=std::numeric_limits<float>::infinity();
    unsigned scenes=0,invalid=0,large=0,ordinary=0;
    for(float rate:{44100.f,48000.f,88200.f,96000.f})for(float voice:{.5f,.7f,1.f})for(unsigned block:{1u,3u,12u}){
        auto d=std::make_unique<BeatBoxDSP>(rate);auto cap=std::make_unique<BeatBoxCapture>();d->attachCapture(*cap);
        const auto initial=d->kit();check(cap->request()&&cap->service(),"snapshot before recording");
        std::array<std::vector<float>,4> old;
        unsigned ch=0;for(auto a:{initial.hats,initial.kicks,initial.snareLeft,initial.snareRight})old[ch++]={a.begin(),a.end()};
        const BeatBoxKit saved{rate,initial.recorded,old[0],old[1],old[2],old[3]};
        d->setParameter(10,voice);
        const std::array<float,12> l{nan,.25f,max,-max,max,-max,.125f,inf,.5f,-inf,.375f,.25f};
        const std::array<float,12> r{.25f,-.125f,max,-max,-max*.25f,max*.25f,.125f,.25f,nan,.25f,-.125f,.5f};
        std::array<float,12>a{},b{};std::vector<float> mono,left,right;
        for(unsigned i=0;i<l.size();i+=block){const float* in[]{l.data()+i,r.data()+i};float* out[]{a.data()+i,b.data()+i};d->processReplacing(in,out,int(std::min<size_t>(block,l.size()-i)));}
        for(size_t i=0;i<l.size();++i){if(!std::isfinite(l[i])||!std::isfinite(r[i])){check(std::isnan(a[i])&&std::isnan(b[i]),"invalid input is fault output, not recorded");++invalid;continue;}
            // Independent double reference for otherwise overflowing float sums; normal inputs retain original float average.
            const double sum=double(l[i])+double(r[i]);const float expected=std::abs(sum)>double(max)?float(sum*.5):.5f*(l[i]+r[i]);
            check(std::isfinite(a[i])&&a[i]==expected&&a[i]==b[i],"finite exact recording monitor");
            mono.push_back(expected);left.push_back(l[i]);right.push_back(r[i]);if(std::abs(sum)>double(max))++large;else ++ordinary;
        }
        const auto k=d->kit();check(validBeatBoxKit(k),"recorded kit stays valid");
        auto same=[](std::span<const float> a,const std::vector<float>& b){return a.size()==b.size()&&std::equal(a.begin(),a.end(),b.begin());};
        if(voice==.5f)check(k.recorded==1&&same(k.hats,mono),"mono hat samples");
        if(voice==.7f)check(k.recorded==2&&same(k.kicks,mono),"mono kick samples");
        if(voice==1.f)check(k.recorded==4&&same(k.snareLeft,left)&&same(k.snareRight,right),"stereo snare samples");
        checkCapture(*cap,false,k);checkCapture(*cap,true,saved);check(cap->cancel(),"release snapshot");
        check(cap->request()&&cap->service(),"new snapshot");checkCapture(*cap,true,k);check(cap->cancel(),"release new snapshot");
        auto target=std::make_unique<BeatBoxDSP>(rate);check(target->restoreKit(k),"cold restore finite kit");++scenes;
    }
    std::printf("BeatBox recording: %u capture/restore scenes, %u invalid sample rejections, %u finite overflowing sums, %u ordinary monitor controls\n",scenes,invalid,large,ordinary);
}
