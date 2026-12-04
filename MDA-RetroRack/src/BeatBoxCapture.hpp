#pragma once
#include "../research/portable-pilot/PcmSnapshot.hpp"
#include <array>

namespace mda_rack {
// Allocated once by the owning Instance on the control thread. Metadata and
// sample words share one snapshot generation, with the established page COW.
// A single audio owner services and writes; one serialized control reader
// requests, copies and cancels. Lifetime must outlast the attached DSP.
class BeatBoxCapture {
public:
    static constexpr std::array<std::size_t,4> offsets{5,40005,80005,200005};
    static constexpr std::size_t words=320005;
private:
    mda_snapshot::Storage storage{words};
public:
    void write(unsigned channel,std::size_t i,float value) noexcept {
        storage.write(offsets[channel]+i,std::bit_cast<uint32_t>(value));
    }
    void publish(float rate,unsigned mask,unsigned hats,unsigned kicks,unsigned snare) noexcept {
        storage.write(0,std::bit_cast<uint32_t>(rate));storage.write(1,mask);
        storage.write(2,hats);storage.write(3,kicks);storage.write(4,snare);
    }
    bool request() noexcept {return storage.request();}
    bool service() noexcept {return storage.service(words);}
    bool cancel() noexcept {return storage.cancel();}
    bool copy(std::vector<uint32_t>& out) const {return storage.copy(out);}
    bool idle() const noexcept {return storage.isIdle();}
    bool readWord(bool frozen,std::size_t i,uint32_t& word) const noexcept {
        if(i>=words)return false;
        if(frozen)return storage.readFrozen(i,word);
        word=storage.read(i);return true;
    }
};
}
