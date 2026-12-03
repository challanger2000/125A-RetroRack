#pragma once
#include <atomic>
#include <cstddef>
namespace retrorack {
// This product exposes exactly 146 host parameters and preallocates its
// observation cache for a declared positive block maximum of at most 65536.
struct Vst3InputContract final {
    static constexpr int parameterCount=146,maxBlock=65536;
    static constexpr bool validMaximum(int maximum)noexcept{return maximum>0&&maximum<=maxBlock;}
    static constexpr bool validFrames(int frames,int maximum)noexcept{return frames>=0&&frames<=maximum&&frames<=maxBlock;}
    template<class Read> static bool queues(int count,Read&& read)noexcept {
        if(count<0||count>parameterCount)return false;
        for(int i=0;i<count;++i)if(!read(i))return false;
        return true;
    }
};
// One component-level owner for exported processing and lifecycle calls.
// A host violating its lifecycle contract gets a failure BEFORE mutation;
// neither the audio owner nor the control owner waits for the other. Recall
// and UI edits use the independent immutable graph/state publication path.
class Vst3CallGate final {
    std::atomic_flag busy_{};
public:
    class Lease final {
        Vst3CallGate& owner_;
        bool held_;
    public:
        explicit Lease(Vst3CallGate& owner)noexcept:owner_(owner),held_(!owner_.busy_.test_and_set(std::memory_order_acquire)){}
        ~Lease(){if(held_)owner_.busy_.clear(std::memory_order_release);}
        explicit operator bool()const noexcept{return held_;}
        Lease(const Lease&)=delete;
        Lease& operator=(const Lease&)=delete;
    };
};
}
