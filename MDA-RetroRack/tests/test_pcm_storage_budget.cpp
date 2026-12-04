#include "../src/LooplexAdapter.hpp"
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <memory>
#include <thread>
using namespace mda_snapshot;
using mda_rack::LooplexAdapter;
// Fail each actual backing-array allocation independently, not merely
// the budget admission. Track only this thread during Storage construction.
static thread_local int failAfter=-1;
void* operator new[](std::size_t n){
    if(failAfter==0)throw std::bad_alloc{};
    if(failAfter>0)--failAfter;
    if(void* p=std::malloc(n?n:1))return p;
    throw std::bad_alloc{};
}
void operator delete[](void* p) noexcept {std::free(p);}
void operator delete[](void* p,std::size_t) noexcept {std::free(p);}
static void check(bool b){if(!b)std::abort();}
static std::size_t expected(std::size_t n){return n*(sizeof(std::atomic<uint32_t>)+sizeof(uint32_t))+(n/256+(n%256!=0))*sizeof(std::atomic<uint64_t>);}
static bool denied(StorageBudget& budget,std::size_t frames){try{Storage s(frames,budget);}catch(const std::bad_alloc&){return true;}return false;}
int main(){
    unsigned boundaries=0;
    for(std::size_t n:{0u,1u,255u,256u,257u,1025u,65537u}){
        const auto size=expected(n);StorageBudget budget(size*2);
        {Storage a(n,budget);check(budget.used()==size);
         {Storage b(n,budget);check(budget.used()==size*2);check(denied(budget,1));}
         check(budget.used()==size);}
        check(budget.used()==0);
        if(size){StorageBudget shortBudget(size-1);check(denied(shortBudget,n)&&shortBudget.used()==0);}
        check(denied(budget,std::numeric_limits<std::size_t>::max())&&budget.used()==0);++boundaries;
    }
    for(int i=0;i<3;++i){
        StorageBudget budget(expected(257));
        failAfter=i;const bool failed=denied(budget,257);failAfter=-1;
        check(failed&&budget.used()==0);
        {Storage retry(257,budget);check(budget.used()==expected(257));}
        check(budget.used()==0);
    }
    // Force simultaneous owners to retain their allocations while all try.
    constexpr std::size_t frames=257;StorageBudget shared(3*expected(frames));
    for(unsigned iteration=0;iteration<50;++iteration){
        std::atomic<unsigned> attempted{},accepted{};std::atomic<bool> release=false;
        std::array<std::thread,8> workers;
        for(auto& t:workers)t=std::thread([&]{
            std::unique_ptr<Storage> storage;
            try{storage=std::make_unique<Storage>(frames,shared);++accepted;}catch(const std::bad_alloc&){}
            ++attempted;while(!release.load())std::this_thread::yield();
        });
        while(attempted.load()!=workers.size())std::this_thread::yield();
        check(accepted==3&&shared.used()==shared.maximum());release=true;
        for(auto& t:workers)t.join();
        check(shared.used()==0);
    }
    // Actual adapter rate replacement must reserve both old and new storage.
    check(processStorageBudget.used()==0);
    {
        LooplexAdapter loop(44100);check(loop.prepare(44100));
        const auto oldBytes=expected(44100u*200),newBytes=expected(96000u*200);
        check(processStorageBudget.used()==oldBytes);
        std::array<int16_t,4> pcm{1234,-2345,3456,-4567};check(loop.restoreRecordedPcm({44100,10,pcm}));
        // Reserve headroom without allocating huge dummy arrays.
        {StorageReservation occupied(processStorageBudget,processStorageBudget.maximum()-oldBytes-newBytes+1);
         check(!loop.prepare(96000)&&loop.recordingRate()==44100&&loop.length()==2);
         LooplexAdapter::Snapshot s;check(loop.requestSnapshot()&&loop.serviceSnapshot()&&loop.copySnapshot(s)&&loop.releaseSnapshot());
         check(s.rate==44100&&s.seconds==10&&std::equal(s.samples.begin(),s.samples.end(),pcm.begin(),pcm.end()));
         check(processStorageBudget.used()==processStorageBudget.maximum()-newBytes+1);}
        check(processStorageBudget.used()==oldBytes);
        check(loop.prepare(96000)&&processStorageBudget.used()==newBytes);
        // A retained shared owner must continue to be charged after removal.
        auto instance=std::make_shared<LooplexAdapter>(48000);check(instance->prepare(48000));auto retired=instance;
        instance.reset();check(processStorageBudget.used()==newBytes+expected(48000u*200));
        retired.reset();check(processStorageBudget.used()==newBytes);
    }
    check(processStorageBudget.used()==0);
    std::printf("%u allocation boundaries, 3 injected allocation failures, 50 x 8 concurrent reservations, actual adapter rejection/rollback/reuse, retained ownership PASS\n",boundaries);
}
