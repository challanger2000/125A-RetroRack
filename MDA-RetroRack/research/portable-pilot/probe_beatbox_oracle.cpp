#include "BeatBoxHostOracle.hpp"
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <vector>
using namespace beatbox_host_oracle;
void check(bool b){if(!b)std::abort();}
int main(){
 unsigned positive=0,nanAccepted=0,nanRejected=0,infRejected=0,finiteRejected=0;
 for(unsigned n:{1024u,2048u}){
  std::vector<std::uint8_t> payload(24+16*n);
  for(unsigned ch=0;ch<4;++ch)for(unsigned j=0;j<n;++j){
   auto bits=std::bit_cast<std::uint32_t>(float(ch+1)/16.f);
   for(unsigned k=0;k<4;++k)payload[24+4*(ch*n+j)+k]=std::uint8_t(bits>>(8*k));
  }
  Kit kit{payload,n};
  for(unsigned first:{0u,n-128,n,n+128}){
   std::array<float,256> pcm{};
   for(unsigned i=0;i<128;++i){const auto j=first+i+1;float drums=1.0001f*kit.at(0,j);drums+=1.0001f*kit.at(1,j);pcm[2*i]=drums+1.0001f*kit.at(2,j);pcm[2*i+1]=drums+1.0001f*kit.at(3,j);}
   check(playback(kit,pcm,first));++positive;
   for(unsigned lane=0;lane<pcm.size();++lane){auto bad=pcm;bad[lane]=std::numeric_limits<float>::quiet_NaN();if(playback(kit,bad,first))++nanAccepted;else ++nanRejected;
    for(float inf:{std::numeric_limits<float>::infinity(),-std::numeric_limits<float>::infinity()}){bad=pcm;bad[lane]=inf;check(!playback(kit,bad,first));++infRejected;}
    bad=pcm;bad[lane]+=.01f;check(!playback(kit,bad,first));++finiteRejected;
   }
   auto bad=pcm;bad.fill(std::numeric_limits<float>::quiet_NaN());if(playback(kit,bad,first))++nanAccepted;else ++nanRejected;
  }
 }
 std::printf("positive=%u nanAccepted=%u nanRejected=%u infRejected=%u finiteRejected=%u\n",positive,nanAccepted,nanRejected,infRejected,finiteRejected);
#ifdef EXPECT_FIXED
 check(nanAccepted==0&&nanRejected==2056);
#else
 check(nanAccepted==2056&&nanRejected==0);
#endif
}
