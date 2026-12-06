#pragma once
#include <atomic>

namespace mda_rack {
// Non-recursive, non-waiting ownership of one complete public process call.
// Independent of JUCE's recursive lifecycle lock and host parameter groups.
class AudioCallbackOwner {
    std::atomic_flag occupied=ATOMIC_FLAG_INIT;
public:
    class Guard {
        AudioCallbackOwner* owner{};
    public:
        explicit Guard(AudioCallbackOwner& gate) noexcept {
            if(!gate.occupied.test_and_set(std::memory_order_acquire))owner=&gate;
        }
        Guard(const Guard&)=delete;
        Guard& operator=(const Guard&)=delete;
        ~Guard(){if(owner)owner->occupied.clear(std::memory_order_release);}
        explicit operator bool() const noexcept {return owner!=nullptr;}
    };
};
}
