#pragma once
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace mda_rack::automation {
// Single VST3 parameter-group writer. All public queue callbacks belong to
// the guard, including flushes with no audio buffers. Readers never wait.
class HostParameterGroup {
    static_assert(std::atomic<std::uint64_t>::is_always_lock_free);
    std::atomic<std::uint64_t> sequence{};
public:
    class Guard {
        HostParameterGroup* owner{};
        Guard* previous{};
        static inline thread_local Guard* active{};
    public:
        explicit Guard(HostParameterGroup& group) noexcept {
            auto s=group.sequence.load();
            if(!(s&1)&&s<std::numeric_limits<std::uint64_t>::max()-1&&
               group.sequence.compare_exchange_strong(s,s+1)){owner=&group;previous=active;active=this;}
        }
        Guard(const Guard&)=delete;
        Guard& operator=(const Guard&)=delete;
        ~Guard(){finish();}
        void finish() noexcept {if(owner){active=previous;owner->sequence.fetch_add(1);owner=nullptr;}}
        static bool contains(const HostParameterGroup& group) noexcept {for(auto* g=active;g;g=g->previous)if(g->owner==&group)return true;return false;}
        explicit operator bool() const noexcept {return owner!=nullptr;}
    };
    Guard begin() noexcept {return Guard(*this);}
    bool ownedByCurrentThread() const noexcept {return Guard::contains(*this);}
    bool idle() const noexcept {return !(sequence.load()&1);}
    template<class Read> bool stable(Read read) const noexcept {
        const auto before=sequence.load();
        if(before&1||!read())return false;
        return sequence.load()==before;
    }
    template<class T,std::size_t N,class Read>
    bool snapshot(std::array<T,N>& out,Read read) const noexcept {
        std::array<T,N> staged{};
        if(!stable([&]{for(std::size_t i=0;i<N;++i)staged[i]=read(i);return true;}))return false;
        out=staged;return true;
    }
};
}
