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
struct LaneRange { unsigned first{},count{}; };
using StageLanes=std::array<LaneRange,2>;
struct Batch { std::span<const Update> updates; int end{}; };
template<std::size_t Lanes> class Block {
    struct Lane {
        std::optional<Curve<QueueReader>> curve, origin;
        unsigned id{};
        float previous{}, initial{};
    };
    std::array<Lane,Lanes> lanes{};
    std::array<std::size_t,Lanes> index{};
    std::bitset<Lanes> seen, selected;
    std::array<Update,Lanes> updates{};
    std::size_t used{};
    int frames{}, next{};
    bool building{},ready{};
    bool fail() noexcept {building=ready=false;return false;}
    bool advanceLane(Lane& lane,int at,int& boundary,std::size_t& count) noexcept {
        double value=0;int following=0;
        if(!lane.curve->valueAt(at,value)||!normalized(value)||!lane.curve->nextBoundary(following))return fail();
        const float v=static_cast<float>(value);
        if(v!=lane.previous){updates[count++]={lane.id,v};lane.previous=v;}
        if(following<boundary)boundary=following;
        return true;
    }
public:
    bool begin(int n) noexcept {
        used=0;seen.reset();selected.set();index.fill(Lanes);frames=n;next=0;ready=false;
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
        lane.origin=lane.curve;lane.id=id;lane.initial=lane.previous=static_cast<float>(previous);index[id]=used;++used;return true;
    }
    // Every nonempty queue carries a final host value, even if its curve
    // is constant. Empty queues must not overwrite independently edited lanes.
    std::bitset<Lanes> queuedLanes() const noexcept {
        std::bitset<Lanes> result;
        for(std::size_t i=0;i<used;++i)result.set(lanes[i].id);
        return result;
    }
    // Endpoints are retained from successful full queue validation; no
    // additional host callback is needed for pre-render publication.
    bool endpoints(std::array<float,Lanes>& values,const std::bitset<Lanes>& discrete) const noexcept {
        if(!ready)return false;
        for(std::size_t i=0;i<used;++i){
            const auto& lane=lanes[i];const auto v=static_cast<float>(lane.origin->finalValue());
            values[lane.id]=discrete.test(lane.id)?(v>=.5f?1.f:0.f):v;
        }
        return true;
    }
    bool seal() noexcept {
        if(!building)return fail();
        building=false;ready=true;return true;
    }
    // A stage gets only its relevant lanes. Replay the validated origin
    // without copying a point matrix or consulting unrelated queues.
    // Selection may be changed between complete stage renders; the caller
    // owns the common host-block epoch and commits final values separately.
    bool select(const std::bitset<Lanes>& mask) noexcept {
        if(!ready)return fail();
        selected=mask;next=0;
        for(std::size_t i=0;i<used;++i){
            auto& lane=lanes[i];
            if(selected.test(lane.id)){lane.curve=lane.origin;lane.previous=lane.initial;}
        }
        return true;
    }
    // Independent lane cursors: each selected range advances monotonically
    // on its own timeline. Limit is the common chunk/bypass boundary.
    // Disjoint ranges are validated by the stage executor before rendering.
    bool advanceRanges(std::span<const LaneRange> ranges,int at,int limit,Batch& out) noexcept {
        const int end=frames?frames:1;
        if(!ready||at<0||limit<=at||limit>end)return fail();
        int boundary=limit;std::size_t count=0;
        for(auto range:ranges){
            if(range.first>Lanes||range.count>Lanes-range.first)return fail();
            for(unsigned id=range.first;id<range.first+range.count;++id){
                const auto i=index[id];
                if(i!=Lanes&&!advanceLane(lanes[i],at,boundary,count))return false;
            }
        }
        if(boundary<=at)return fail();
        out={std::span(updates).first(count),boundary};return true;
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
            auto& lane=lanes[i];if(!selected.test(lane.id))continue;
            if(!advanceLane(lane,at,boundary,count))return false;
        }
        if(boundary<=at||boundary>end)return fail();
        next=boundary;out={std::span(updates).first(count),boundary};return true;
    }
};
}
