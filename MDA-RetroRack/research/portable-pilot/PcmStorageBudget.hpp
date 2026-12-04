#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <new>

namespace mda_snapshot {
// Accounts the actual three backing arrays of every live Storage, including
// unpublished replacements and retired graphs. Does not account host RAM,
// temporary state buffers, allocator overhead or other DSP allocations.
class StorageBudget {
    const std::size_t limit;
    std::atomic<std::size_t> usedBytes{0};
public:
    constexpr explicit StorageBudget(std::size_t bytes) noexcept:limit(bytes) {}
    std::size_t used() const noexcept {return usedBytes.load();}
    std::size_t maximum() const noexcept {return limit;}
    bool acquire(std::size_t bytes) noexcept {
        auto old=usedBytes.load();
        do {if(bytes>limit-old)return false;}
        while(!usedBytes.compare_exchange_weak(old,old+bytes));
        return true;
    }
    void release(std::size_t bytes) noexcept {usedBytes.fetch_sub(bytes);}
};
// Provisional development limit, not a released product requirement.
inline constinit StorageBudget processStorageBudget{std::size_t(2)*1024*1024*1024};
class StorageReservation {
    StorageBudget& budget;
    const std::size_t bytes;
public:
    StorageReservation(StorageBudget& b,std::size_t n):budget(b),bytes(n) {
        if(!budget.acquire(bytes))throw std::bad_alloc{};
    }
    StorageReservation(const StorageReservation&)=delete;
    StorageReservation& operator=(const StorageReservation&)=delete;
    ~StorageReservation(){budget.release(bytes);}
};
}
