#include "../research/portable-pilot/LooplexSnapshotDSP.hpp"
#include <array>
#include <atomic>
#include <cstdlib>
#include <cstdio>
#include <new>
#include <source_location>
#include "VectorAllocationOracle.hpp"
#include <thread>

// Track the control copy's allocation only; leave render ownership unchanged.
static thread_local bool track=false;
static thread_local unsigned allocations=0;
static thread_local size_t bytesAllocated=0;
static thread_local bool rejectAllocation=false;
void* operator new(size_t n) {
    if(track){++allocations;bytesAllocated+=n;if(rejectAllocation)throw std::bad_alloc();}
    if(auto* p=std::malloc(n?n:1))return p;
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept {std::free(p);}
void operator delete(void* p,size_t) noexcept {std::free(p);}
static void check(bool b,std::source_location loc=std::source_location::current()){
    if(!b){std::fprintf(stderr,"%s:%u check failed\n",loc.file_name(),loc.line());std::abort();}
}
static int16_t pattern(size_t i){return std::bit_cast<int16_t>(static_cast<uint16_t>(i*7919u+0x8000u));}
int main(){
    unsigned cases=0;
    for(size_t n:{0u,1u,255u,256u,257u,65537u,19200000u}){
        mda_snapshot::Storage storage(n);
        std::vector<int16_t> pcm{11,-12};unsigned seconds=17;
        check(!storage.copyStereo(pcm,&seconds)&&pcm==std::vector<int16_t>({11,-12})&&seconds==17);
        for(size_t i=0;i<n;++i)storage.write(i,uint32_t(uint16_t(pattern(2*i)))|(uint32_t(uint16_t(pattern(2*i+1)))<<16));
        check(storage.request()&&storage.serviceWithDuration(storage.pendingRequest(),n,200));
        if(n){track=true;rejectAllocation=true;const bool ok=storage.copyStereo(pcm,&seconds);track=false;rejectAllocation=false;
            check(!ok&&pcm==std::vector<int16_t>({11,-12})&&seconds==17);}
        // Force some old pages into frozen storage before starting the copy.
        for(size_t i=0;i<n;i+=257)storage.write(i,0);
        std::atomic<bool> go=false;
        std::thread writer([&]{while(!go.load())std::this_thread::yield();for(size_t i=n;i-->0;)storage.write(i,0xdeadbeefu);});
        go.store(true);allocations=0;bytesAllocated=0;track=true;
        const bool ok=storage.copyStereo(pcm,&seconds);track=false;writer.join();
        check(ok&&seconds==200&&pcm.size()==2*n&&allocation_oracle::matches(allocations,bytesAllocated,4*n));
        for(size_t i=0;i<pcm.size();++i)check(pcm[i]==pattern(i));
        for(size_t i=0;i<n;++i)check(storage.read(i)==0xdeadbeefu);
        check(storage.release());++cases;
    }
    // Actual Loop API and allocation path, not just Storage. Check exact PCM
    // and no loss of existing destination after allocation failure.
    mda_loop_snapshot::Loop loop;check(loop.prepare(48000,10));
    std::array<int16_t,514> pcm{};for(size_t i=0;i<pcm.size();++i)pcm[i]=pattern(i);
    check(loop.restoreRecordedPcm({48000,10,pcm}));check(loop.requestSnapshot()&&loop.serviceSnapshot());
    mda_loop_snapshot::Loop::Snapshot saved{1,2,{3,4}};
    allocations=0;bytesAllocated=0;track=true;rejectAllocation=true;
    bool ok=loop.copySnapshot(saved);track=false;rejectAllocation=false;
    check(!ok&&saved.rate==1&&saved.seconds==2&&saved.samples==std::vector<int16_t>({3,4}));
    allocations=0;bytesAllocated=0;track=true;ok=loop.copySnapshot(saved);track=false;
    check(ok&&saved.rate==48000&&saved.seconds==10&&saved.samples.size()==pcm.size()&&std::equal(saved.samples.begin(),saved.samples.end(),pcm.begin()));
    check(allocation_oracle::matches(allocations,bytesAllocated,pcm.size()*sizeof(int16_t)));check(loop.releaseSnapshot());
    std::printf("%u direct PCM snapshot cases, exact full-capacity content, allocation rollback and one-copy Loop API PASS\n",cases);
}
