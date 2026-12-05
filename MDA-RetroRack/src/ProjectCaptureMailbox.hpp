#pragma once
#include "ProjectLoopState.hpp"
#include <atomic>

namespace mda_rack::project_loops {
// Single serialized control caller and single audio owner. The caller retains
// all Entry instances until idle(), including after an abandoned request.
// A request may be serviced by a demonstrably quiescent lifecycle owner.
// No heap, blocking operation or unbounded retry on the audio owner.
class CaptureMailbox {
    enum Phase : unsigned { idlePhase, requested, executing, readyPhase, failed, abandoned };
    static_assert(std::atomic<unsigned>::is_always_lock_free);
    std::atomic<unsigned> phase{idlePhase};
    std::array<Entry,project_pcm::banks> rows{};
    std::size_t count{};
    Capture capture;
public:
    bool idle() const noexcept {return phase.load(std::memory_order_acquire)==idlePhase;}
    bool ready() const noexcept {return phase.load(std::memory_order_acquire)==readyPhase;}
    bool waiting() const noexcept {
        const auto p=phase.load(std::memory_order_acquire);
        return p==requested||p==executing;
    }
    bool begin(std::span<const Entry> entries,bool allowEmpty=false) noexcept {
        if(!idle()||(!allowEmpty&&entries.empty())||entries.size()>rows.size())return false;
        std::copy(entries.begin(),entries.end(),rows.begin());count=entries.size();
        phase.store(requested,std::memory_order_release);return true;
    }
    template<class CaptureParameters>
    void service(CaptureParameters&& parameters) noexcept {
        unsigned expected=requested;
        if(!phase.compare_exchange_strong(expected,executing,std::memory_order_acq_rel))return;
        const bool ok=capture.captureAtBoundary(std::span(rows).first(count));
        if(ok)parameters();
        expected=executing;
        if(!phase.compare_exchange_strong(expected,ok?readyPhase:failed,std::memory_order_acq_rel)){
            // Control abandoned an in-flight operation. Only this owner may
            // release the capture before acknowledging idle.
            capture.release();phase.store(idlePhase,std::memory_order_release);
        }
    }
    bool encode(project_pcm::Bytes config,std::size_t budget,std::vector<std::uint8_t>& out) const {
        return ready()&&capture.encode(config,budget,out);
    }
    // Serialized control only, never concurrently with encode. On abandonment
    // return immediately; the audio owner acknowledges cleanup asynchronously.
    void cancel() noexcept {
        auto p=phase.load(std::memory_order_acquire);
        for(;;){
            if(p==idlePhase||p==abandoned)return;
            if(p==readyPhase||p==failed){capture.release();phase.store(idlePhase,std::memory_order_release);return;}
            const unsigned next=p==requested?idlePhase:abandoned;
            if(phase.compare_exchange_strong(p,next,std::memory_order_acq_rel))return;
        }
    }
};
}
