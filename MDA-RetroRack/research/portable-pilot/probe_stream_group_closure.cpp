#include "src/HostParameterGroup.hpp"
#include "src/ProjectStream.hpp"
#include <cstdio>
#include <cstdlib>
#include <source_location>
#include <thread>
using namespace mda_rack::project_stream;
using mda_rack::automation::HostParameterGroup;
static void check(bool b, std::source_location l=std::source_location::current()){if(!b){std::fprintf(stderr,"FAIL %u\n",l.line());std::abort();}}
int main(){
 unsigned reads=0,writes=0,groups=0;
 for(size_t n:{32769u,65536u,65537u,131073u}) {
  std::vector<uint8_t> data(n);for(size_t i=0;i<n;++i)data[i]=uint8_t(i*17u+(i>>8));
  const size_t chunks=(n+chunkBytes-1)/chunkBytes;
  for(size_t failure=0;failure<chunks;++failure)for(int mode=0;mode<5;++mode){
   size_t calls=0,offset=0;std::vector<uint8_t> accepted;
   bool ok=writeAll([&](const uint8_t* src,int req){
     check(req>0&&size_t(req)<=chunkBytes&&offset+size_t(req)<=n);
     for(int i=0;i<req;++i)check(src[i]==data[offset+size_t(i)]);
     if(calls++==failure){switch(mode){case 0:return Transfer{StreamStatus::error,0};case 1:return Transfer{StreamStatus::eof,req};case 2:return Transfer{StreamStatus::ok,req-1};case 3:return Transfer{StreamStatus::ok,req+1};default:return Transfer{StreamStatus::ok,-1};}}
     accepted.insert(accepted.end(),src,src+req);offset+=size_t(req);return Transfer{StreamStatus::ok,req};
   },data,n);
   check(!ok&&calls==failure+1&&offset==failure*chunkBytes&&accepted.size()==offset&&std::equal(accepted.begin(),accepted.end(),data.begin()));++writes;
  }
  for(size_t failure=0;failure<=chunks;++failure)for(int mode=0;mode<4;++mode){
   size_t calls=0,offset=0;std::vector<uint8_t> retained{33,88,11};
   bool ok=readAll([&](uint8_t* dest,int req){
     if(calls++==failure){switch(mode){case 0:return Transfer{StreamStatus::error,0};case 1:return Transfer{StreamStatus::error,1};case 2:return Transfer{StreamStatus::ok,-1};default:return Transfer{StreamStatus::ok,req+1};}}
     const auto k=std::min(n-offset,size_t(req));std::copy_n(data.data()+offset,k,dest);offset+=k;return Transfer{StreamStatus::ok,int(k)};
   },n,retained);
   check(!ok&&calls==failure+1&&retained==std::vector<uint8_t>({33,88,11}));++reads;
  }
 }
 // Interleaving a distinct nested group must not invalidate ownership or its coherent snapshot.
 HostParameterGroup a,b,c;
 std::array<unsigned,451> words{},snap{};snap.fill(999);
 for(unsigned k=1;k<=256;++k){
  {auto ga=a.begin();check(ga&&a.ownedByCurrentThread());
   {auto gb=b.begin();check(gb&&a.ownedByCurrentThread()&&b.ownedByCurrentThread());
    {auto gc=c.begin();check(gc&&a.ownedByCurrentThread()&&b.ownedByCurrentThread()&&c.ownedByCurrentThread());
     words.fill(k);auto before=snap;
     check(!a.snapshot(snap,[&](size_t i){return words[i];})&&snap==before);
     std::thread rival([&]{check(!a.ownedByCurrentThread()&&!b.ownedByCurrentThread()&&!c.ownedByCurrentThread());auto denied=a.begin();check(!denied);});rival.join();
     gc.finish();gc.finish();check(c.idle()&&!c.ownedByCurrentThread()&&a.ownedByCurrentThread()&&b.ownedByCurrentThread());
    }check(a.ownedByCurrentThread()&&b.ownedByCurrentThread());
   }check(a.ownedByCurrentThread()&&b.idle()&&c.idle());
  }check(a.idle()&&!a.ownedByCurrentThread());
  check(a.snapshot(snap,[&](size_t i){return words[i];})&&snap==words);
  const auto before=snap;check(!a.snapshot(snap,[&](size_t i){if(i==450){auto g=a.begin();check(bool(g));words[i]=k+1000;}return words[i];})&&snap==before);
  ++groups;
 }
 std::printf("%u late read failures, %u strict write failures, %u three-group ownership and final-lane interleavings PASS\n",reads,writes,groups);
}
