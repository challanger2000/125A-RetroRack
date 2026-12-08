#include "Catalog.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <numbers>
#include <numeric>
#include <span>
#include <thread>
#include <vector>
#include <xmmintrin.h>

namespace {
thread_local bool measureAllocations = false;
thread_local unsigned allocations = 0;

void* countedMalloc(std::size_t n)
{
    if (measureAllocations) ++allocations;
    if (void* data=std::malloc(n ? n : 1)) return data;
    throw std::bad_alloc();
}
}
void* operator new(std::size_t n) { return countedMalloc(n); }
void* operator new[](std::size_t n) { return countedMalloc(n); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p,std::size_t) noexcept { std::free(p); }
void operator delete[](void* p,std::size_t) noexcept { std::free(p); }

namespace {
using mda_rack::Fx;
using mda_rack::RackKernel;
using Stereo = std::array<std::array<float,64>,2>;
using Clock = std::chrono::steady_clock;
using Microseconds = std::chrono::duration<double,std::micro>;

std::unique_ptr<RackKernel> make(Fx type,float rate)
{
    auto effect=std::make_unique<RackKernel>(type);
    if (!effect->prepare(rate)) std::abort();
    return effect;
}

Stereo input(unsigned index,unsigned rate,bool actor)
{
    Stereo signal;
    for (unsigned i=0;i<64;++i) {
        const double t=double(index*64+i)/rate;
        const double scale = actor ? .42 : .17;
        const double pi=std::numbers::pi_v<double>;
        signal[0][i]=float(scale*(std::sin(2*pi*439*t)+.18*std::sin(2*pi*3179*t)));
        signal[1][i]=float(scale*(std::sin(2*pi*599*t+.7)+.21*std::sin(2*pi*5183*t)));
    }
    return signal;
}

bool render(RackKernel& effect,const Stereo& signal,Stereo& pcm)
{
    pcm[0].fill(NAN);
    pcm[1].fill(NAN);
    if (!(effect.process(signal[0],signal[1],pcm[0],pcm[1])&&effect.finite())) return false;
    for (const auto& channel:pcm)
        for (auto sample:channel) if (!std::isfinite(sample)) return false;
    return true;
}

bool isolation(Fx type,unsigned rate)
{
    auto measured=make(type,rate), reference=make(type,rate), busy=make(type,rate);
    unsigned dryDifferences=0;
    for (unsigned n=0;n<160;++n) {
        const auto neutral=input(n,rate,false), actor=input(n,rate,true);
        Stereo got{},baseline{},ignored{};
        bool ok=true;
        measureAllocations=true;
        if (n%11==0 && busy->count() && type!=Fx::Looplex && type!=Fx::BeatBox)
            ok=busy->set(n%busy->count(),n%2?.37f:.64f);
        ok=ok&&render(*measured,neutral,got)&&render(*busy,actor,ignored)&&render(*reference,neutral,baseline);
        measureAllocations=false;
        if (!ok || got!=baseline) return false;
        dryDifferences += got!=neutral;
    }
    std::printf("ISOLATION rate=%u effect=%d interleaved_blocks=160 wet_blocks=%u\n",rate,int(type),dryDifferences);
    return true;
}

void timing(const char* name,std::vector<Fx> types,bool stagger=false)
{
    constexpr auto rate=96000u;
    std::vector<std::unique_ptr<RackKernel>> chain;
    for (auto type:types) chain.push_back(make(type,rate));
    if (stagger) {
        for (unsigned i=0;i<chain.size();++i) {
            for (unsigned blocks=0;blocks<i*2;++blocks) {
                Stereo pcm;
                if (!render(*chain[i],input(blocks,rate,false),pcm)) std::abort();
            }
        }
    }
    const auto period=std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(64./rate));
    std::array<double,750> work{},late{};
    unsigned lpcOvers=0,predictedLpcBlocks=0;
    const auto started=Clock::now();
    for (unsigned n=0;n<work.size();++n) {
        const auto due=started+n*period;
        std::this_thread::sleep_until(due);
        auto pcm=input(n,rate,false);
        const auto start=Clock::now();
        measureAllocations=true;
        for (const auto& stage:chain) {
            Stereo next;
            if (!render(*stage,pcm,next)) std::abort();
            pcm=next;
        }
        measureAllocations=false;
        const auto end=Clock::now();
        work[n]=Microseconds(end-start).count();
        late[n]=Microseconds(end-due).count();
        if (!stagger && *types.begin()==Fx::TalkBox) {
            constexpr unsigned window=1567;
            bool wrapHere=false;
            for (unsigned sample=n*64;sample<(n+1)*64;++sample) {
                const auto update=(sample+1)/2;
                if (sample%2 && (update%window==0 || (update+window/2)%window==0))
                    wrapHere=true;
            }
            predictedLpcBlocks+=wrapHere;
            lpcOvers+=wrapHere && work[n]>Microseconds(period).count();
        }
    }
    std::sort(work.begin(),work.end());
    std::sort(late.begin(),late.end());
    const double limit=Microseconds(period).count();
    std::printf("PACED %s stages=%zu callback_period_us=%.4f mean=%.4f p95=%.4f p99=%.4f max=%.4f kernel_overruns=%zu/%zu absolute_deadline_misses=%zu/%zu predicted_lpc_blocks=%u lpc_overruns=%u\n",
        name,chain.size(),limit,std::accumulate(work.begin(),work.end(),0.)/work.size(),work[712],work[742],work.back(),std::size_t(work.end()-std::upper_bound(work.begin(),work.end(),limit)),work.size(),
        std::size_t(late.end()-std::upper_bound(late.begin(),late.end(),limit)),late.size(),predictedLpcBlocks,lpcOvers);
}
}

int main()
{
    _mm_setcsr(_mm_getcsr() | 0x8040u);
    measureAllocations=true;
    void* sentinel=::operator new(8);
    ::operator delete(sentinel);
    measureAllocations=false;
    if (allocations!=1) return 1;
    allocations=0;
    unsigned completed=0;
    for (unsigned rate:{44100u,48000u,88200u,96000u}) {
        for (const auto& effect:mda_rack::effects) {
            if (!isolation(effect.type,rate)) {
                std::fprintf(stderr,"isolation or finite oracle failed %u %s\n",rate,effect.name.data());
                return 2;
            }
            ++completed;
        }
    }
    timing("mixed",{Fx::Overdrive,Fx::RePsycho,Fx::Leslie,Fx::DubDelay,Fx::Degrade,Fx::Vocoder,Fx::TalkBox,Fx::Dynamics,Fx::Combo,Fx::Ambience,Fx::BeatBox,Fx::RezFilter});
    timing("talkbox",{Fx::TalkBox,Fx::TalkBox,Fx::TalkBox,Fx::TalkBox,Fx::TalkBox,Fx::TalkBox,Fx::TalkBox,Fx::TalkBox,Fx::TalkBox,Fx::TalkBox,Fx::TalkBox,Fx::TalkBox});
    timing("talkbox-staggered",{Fx::TalkBox,Fx::TalkBox,Fx::TalkBox,Fx::TalkBox,Fx::TalkBox,Fx::TalkBox,Fx::TalkBox,Fx::TalkBox,Fx::TalkBox,Fx::TalkBox,Fx::TalkBox,Fx::TalkBox},true);
    timing("talkbox-32",std::vector<Fx>(32,Fx::TalkBox));
    double overhead=1.e6;
    for (int i=0;i<128;++i) {
        const auto a=Clock::now(), b=Clock::now();
        overhead=std::min(overhead,Microseconds(b-a).count());
    }
    std::printf("ISOLATION_RESULT scenes=%u blocks=%u observed_cpp_allocations=%u min_clock_overhead_us=%.4f\n",completed,completed*160,allocations,overhead);
    return completed!=140 || allocations!=0;
}
