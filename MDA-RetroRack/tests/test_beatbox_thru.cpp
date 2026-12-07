#include "../src/BeatBoxDSP.hpp"
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <vector>
using T=mda_rack::BeatBoxDSP;
using PCM=std::array<std::vector<float>,2>;
static void check(bool b){if(!b)std::abort();}
constexpr int frames=8192;
static PCM signal(int kind){PCM a{std::vector<float>(frames),std::vector<float>(frames)};for(int i=0;i<frames;++i){float l=.3f*std::sin(float(i)*.07f),r=.2f*std::cos(float(i)*.13f);if(kind==1)r=l;else if(kind==2)r=-l;else if(kind==3)l=0;else if(kind==4)r=0;a[0][i]=l;a[1][i]=r;}return a;}
static PCM render(float rate,const PCM& input,float mix,float dynamics,int block,bool inplace,bool silentKit=false){auto d=std::make_unique<T>(rate);d->setParameter(9,dynamics);d->setParameter(11,mix);const float zero=0;const std::span<const float> empty(&zero,1);if(silentKit)check(d->restoreKit({rate,7,empty,empty,empty,empty}));PCM out=input;for(int i=0;i<frames;i+=block){const float* a[]{(inplace?out[0]:input[0]).data()+i,(inplace?out[1]:input[1]).data()+i};float* b[]{out[0].data()+i,out[1].data()+i};d->processReplacing(a,b,std::min(block,frames-i));check(d->finite());}return out;}
int main(){unsigned cases=0,isolated=0;unsigned long long compared=0;for(float rate:{44100.f,48000.f,88200.f,96000.f})for(float dynamics:{0.f,.5f,1.f})for(int kind=0;kind<5;++kind){const auto in=signal(kind);const auto wet=render(rate,in,0,dynamics,8192,false);for(float mix:{0.f,.25f,.5f,1.f}){auto expected=wet;for(int ch=0;ch<2;++ch)for(int i=0;i<frames;++i)expected[ch][i]=mix*in[ch][i]+wet[ch][i];for(int block:{1,31,127,512,8192}){const auto actual=render(rate,in,mix,dynamics,block,false),ip=render(rate,in,mix,dynamics,block,true);if(actual!=expected){std::fprintf(stderr,"BeatBox stereo thru mismatch rate=%g kind=%d mix=%g block=%d\n",rate,kind,mix,block);return 1;}check(ip==actual);++cases;compared+=frames;}}
const auto dry=render(rate,in,1,dynamics,127,false,true);check(dry==in);++isolated;}
// Mono recording monitor and captured stereo snare remain unchanged.
for(float rate:{44100.f,48000.f,88200.f,96000.f}){auto d=std::make_unique<T>(rate);d->setParameter(11,1.f);d->setParameter(10,1.f);float l[]{.25f,.5f},r[]{-.125f,.125f},a[2]{},b[2]{};const float* in[]{l,r};float* out[]{a,b};d->processReplacing(in,out,2);check(a[0]==.0625f&&a[1]==.3125f&&b[0]==a[0]&&b[1]==a[1]);const auto kit=d->kit();check(kit.recorded==4&&kit.snareLeft.size()==2&&kit.snareLeft[0]==l[0]&&kit.snareRight[1]==r[1]);}
std::printf("BeatBox: %u exact stereo mix and in-place comparisons, %u isolated unity-thru controls, %llu stereo frames, 4 recording controls\n",cases,isolated,compared);}
