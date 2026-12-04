#pragma once
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>

namespace mda_rack::automation {
// Multiple writers may proceed concurrently. Unlike an exclusive gate,
// the marker does not reject GUI edits or require a writer to wait.
// A reader accepts only an interval without a parameter mutation.
class ParameterWriteActivity {
    static_assert(std::atomic<std::uint64_t>::is_always_lock_free);
    std::atomic<std::uint64_t> active{}, completed{};
public:
    class Guard {
        ParameterWriteActivity& owner;
    public:
        explicit Guard(ParameterWriteActivity& activity) noexcept :owner(activity){owner.active.fetch_add(1);}
        Guard(const Guard&)=delete;
        Guard& operator=(const Guard&)=delete;
        ~Guard(){owner.completed.fetch_add(1);owner.active.fetch_sub(1);}
    };
    Guard begin() noexcept {return Guard(*this);}
    template<class Read>
    bool stable(Read read) const noexcept {
        const auto before=completed.load();
        if(active.load()!=0)return false;
        if(!read())return false;
        return active.load()==0&&completed.load()==before;
    }
    template<class T,std::size_t N,class Read>
    bool snapshot(std::array<T,N>& out,Read read) const noexcept {
        std::array<T,N> staged{};
        if(!stable([&]{for(std::size_t i=0;i<N;++i)staged[i]=read(i);return true;}))return false;
        out=staged;return true;
    }
};
}
