#include "../src/AudioCallbackOwner.hpp"
#include <atomic>
#include <cstdlib>
#include <cstdio>
#include <thread>
using Owner=mda_rack::AudioCallbackOwner;
static void check(bool b){if(!b)std::abort();}
int main(){
    Owner a,b;
    unsigned scenarios=0;
    for(unsigned i=0;i<1000;++i){
        {
            Owner::Guard first(a);check(bool(first));
            {Owner::Guard nested(a);check(!nested);}
            {Owner::Guard again(a);check(!again);}
            {Owner::Guard separate(b);check(bool(separate));}
            std::atomic<bool> denied{};
            std::thread other([&]{Owner::Guard competing(a);denied.store(!competing);});
            other.join();check(denied.load());
            {Owner::Guard stillHeld(a);check(!stillHeld);}
        }
        {Owner::Guard next(a);check(bool(next));}
        ++scenarios;
    }
    // Early return and unwinding must not leave the next callback locked.
    auto early=[&]{Owner::Guard first(a);check(bool(first));return;};
    early();
    try{Owner::Guard first(a);check(bool(first));throw 1;}catch(int){}
    {Owner::Guard next(a);check(bool(next));}
    std::printf("%u exclusive ownership sequences, independent instances, early return and unwind PASS\n",scenarios);
}
