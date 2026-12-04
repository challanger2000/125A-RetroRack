#pragma once
#include "AutomationBlock.hpp"
#include <algorithm>

namespace mda_rack::automation {
// Chunk-major across the rack, stage-major within a chunk. Independent lane
// cursors preserve original block sizes for unaffected effects. Only a global
// bypass transition or the original scratch limit can split every stage.
// The caller pins a graph and owns audio/parameter group boundaries.
struct NoPrepublication {
    template<class Values,class Mask> bool operator()(const Values&,const Mask&) const noexcept {return true;}
};
template<std::size_t N,class Current,class Prepare,class Render,class Commit,class Publish=NoPrepublication>
bool executeStages(Block<N>& plan,int frames,int capacity,std::array<float,N> values,
                   const std::bitset<N>& discrete,unsigned bypass,
                   std::span<const StageLanes> stages,Current current,Prepare prepare,
                   Render render,Commit commit,Publish publish={}) {
    if(frames<0||capacity<=0||bypass>=N||!discrete.test(bypass)||!current()||!plan.seal())return false;
    std::bitset<N> used;used.set(bypass);
    for(auto stage:stages)for(auto range:stage){
        if(range.first>N||range.count>N-range.first)return false;
        for(unsigned id=range.first;id<range.first+range.count;++id){
            if(used.test(id))return false;
            used.set(id);
        }
    }
    const auto queued=plan.queuedLanes();
    auto endpoints=values;
    if(!plan.endpoints(endpoints,discrete)||!current()||!publish(endpoints,queued)||!current())return false;
    const auto apply=[&](std::span<const LaneRange> ranges,int at,int limit,int& end){
        Batch batch;
        if(!current()||!plan.advanceRanges(ranges,at,limit,batch)||!current())return false;
        for(auto u:batch.updates){
            const float v=discrete.test(u.lane)?(u.value>=.5f?1.f:0.f):u.value;
            values[u.lane]=v;
        }
        end=batch.end;return true;
    };
    const std::array<LaneRange,1> bypassRange{{{bypass,1}}},all{{{0,N}}};
    for(int first=0;first<frames;){
        int end=0;
        if(!apply(bypassRange,first,first+std::min(capacity,frames-first),end))return false;
        const bool bypassed=values[bypass]>=.5f;
        if(!prepare(first,end-first,bypassed)||!current())return false;
        if(!bypassed)for(std::size_t stage=0;stage<stages.size();++stage){
            for(int at=first;at<end;){
                int next=0;
                if(!apply(stages[stage],at,end,next)||!render(stage,first,at,next-at,values)||!current())return false;
                at=next;
            }
        }
        first=end;
    }
    // Unused and bypassed lanes still reach their host-supplied final value.
    // A flush has one virtual sample and never calls prepare or render.
    const int end=frames?frames:1;int next=0;
    if(!apply(all,end-1,end,next)||next!=end)return false;
    for(unsigned i=0;i<N;++i)if(queued[i]&&values[i]!=endpoints[i])return false;
    return current()&&commit(values,queued)&&current();
}
}
