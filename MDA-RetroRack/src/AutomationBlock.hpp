#pragma once
#include "AutomationCurve.hpp"
#include <array>
#include <bitset>
#include <optional>
#include <span>

namespace mda_rack::automation {
// Host queues remain valid and immutable throughout one Process call.
// Borrow the queues, rather than allocating a worst-case points matrix.
struct QueueReader {
    void* object{};
    bool (*point)(void*,int,Point&) noexcept{};
    bool operator()(int index,Point& p) const noexcept {
        return object&&point&&point(object,index,p);
    }
};
struct Update { unsigned lane{}; float value{}; };
struct Batch { std::span<const Update> updates; int end{}; };
template<std::size_t Lanes> class Block {
    struct Lane {
        std::optional<Curve<QueueReader>> curve;
        unsigned id{};
        float previous{};
    };
    std::array<Lane,Lanes> lanes{};
    std::bitset<Lanes> seen;
    std::array<Update,Lanes> updates{};
    std::size_t used{};
    int frames{}, next{};
    bool building{},ready{};
    bool fail() noexcept {building=ready=false;return false;}
public:
    bool begin(int n) noexcept {
        used=0;seen.reset();frames=n;next=0;ready=false;
        building=n>=0;return building;
    }
    // Validate all queues before allowing any parameter write or audio render.
    // The caller resolves the stable parameter ID and original project value.
    bool add(unsigned id,QueueReader reader,int points,double previous,bool discrete=false) noexcept {
        if(!building||id>=Lanes||seen.test(id)||!normalized(previous)||points<0)return fail();
        seen.set(id);
        if(points==0)return true;
        auto& lane=lanes[used];lane.curve.emplace(reader);
        if(!lane.curve->prepare(frames,points,previous,discrete))return fail();
        lane.id=id;lane.previous=static_cast<float>(previous);++used;return true;
    }
    bool seal() noexcept {
        if(!building)return fail();
        building=false;ready=true;return true;
    }
    // All values at this offset are staged before exposing the batch. The
    // caller must apply them as a group, then render [at,end). A flush has
    // one virtual sample: apply offset zero, do not render audio.
    bool advance(int at,Batch& out) noexcept {
        const int end=frames==0?1:frames;
        if(!ready||at!=next||at>=end)return fail();
        int boundary=end;
        std::size_t count=0;
        for(std::size_t i=0;i<used;++i){
            auto& lane=lanes[i];double value=0;int following=0;
            if(!lane.curve->valueAt(at,value)||!normalized(value)||!lane.curve->nextBoundary(following))return fail();
            const float v=static_cast<float>(value);
            if(v!=lane.previous){updates[count++]={lane.id,v};lane.previous=v;}
            if(following<boundary)boundary=following;
        }
        if(boundary<=at||boundary>end)return fail();
        next=boundary;out={std::span(updates).first(count),boundary};return true;
    }
};
}
