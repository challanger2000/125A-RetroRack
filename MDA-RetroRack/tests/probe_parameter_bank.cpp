#include "../src/ParameterBank.hpp"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <vector>
using Bank=mda_rack::automation::ParameterBank<450>;
using Clock=std::chrono::steady_clock;
int main(){
    for(unsigned attempts:{8u,32u})for(bool dense:{false,true}){
        Bank bank;std::bitset<450> mask;for(unsigned i=0;i<(dense?449u:2u);++i)mask.set(i);
        std::atomic<bool> stop=false;std::atomic<unsigned> guiAccepted{},guiRejected{};
        std::thread gui([&]{auto next=Clock::now();unsigned n=0;while(!stop){
            auto r=bank.set(1,449,float(n++%1024)/1024,attempts);
            if(r==Bank::Result::committed)++guiAccepted;else if(r==Bank::Result::conflict)++guiRejected;else std::abort();
            next+=std::chrono::microseconds(8333);std::this_thread::sleep_until(next);
        }});
        unsigned failed=0;std::vector<double> elapsed;elapsed.reserve(1000);
        std::array<float,450> v{};auto next=Clock::now();
        for(unsigned n=0;n<1000;++n){v.fill(float(n%1024)/1024);
            auto start=Clock::now();auto r=bank.group(1,v,mask,attempts);auto end=Clock::now();
            elapsed.push_back(std::chrono::duration<double,std::micro>(end-start).count());
            if(r==Bank::Result::conflict)++failed;else if(r!=Bank::Result::committed)std::abort();
            next+=std::chrono::milliseconds(1);std::this_thread::sleep_until(next);
        }
        stop=true;gui.join();std::sort(elapsed.begin(),elapsed.end());
        std::printf("%u retries, %s: 1000 group operations, %u conflicts, GUI %u/%u accepted/rejected, p99 %.3f us, max %.3f us\n",attempts,dense?"449 lanes":"2 lanes",failed,guiAccepted.load(),guiRejected.load(),elapsed[989],elapsed.back());
    }
}
