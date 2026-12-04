#include "../research/portable-pilot/PcmSnapshot.hpp"
#include <cstdio>
#include <cstdlib>
#include <thread>
using mda_snapshot::Storage;
static void check(bool b){if(!b)std::abort();}
static uint32_t value(unsigned epoch,std::size_t i){return (epoch*0x9e3779b9u)^uint32_t(i*0x13579bdu);}
int main(){
    unsigned cases=0;
    for(std::size_t n:{1u,255u,256u,257u,1025u,65537u}){
        Storage s(n);std::vector<uint32_t> out{123};
        check(!s.copy(out)&&out==std::vector<uint32_t>{123});
        check(!s.service(n)&&!s.release());
        for(unsigned epoch=1;epoch<=20;++epoch){
            for(std::size_t i=0;i<n;++i)s.write(i,value(epoch,i));
            const auto len=epoch%5==0?0:epoch%3==0?n/2:n;
            check(s.request()&&!s.request()&&!s.service(n+1)&&s.service(len)&&!s.service(len));
            // Force overwrite before copy, including partial last pages.
            for(std::size_t i=0;i<n;i+=3)s.write(i,value(epoch+100,i));
            std::atomic<bool> go=false,done=false;
            std::thread writer([&]{while(!go.load())std::this_thread::yield();
                for(unsigned pass=0;pass<4;++pass)
                    for(std::size_t i=n;i-->0;)s.write(i,value(epoch+200+pass,i));
                done.store(true);
            });
            go.store(true);check(s.copy(out));check(out.size()==len);
            for(std::size_t i=0;i<len;++i)check(out[i]==value(epoch,i));
            check(s.release()&&!s.release());writer.join();check(done.load());
            for(std::size_t i=0;i<n;++i)check(s.read(i)==value(epoch+203,i));
            ++cases;
        }
    }
    std::printf("%u coherent snapshots, partial pages, zero length and live-write controls PASS\n",cases);
}
