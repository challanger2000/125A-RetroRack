#pragma once
#include "AutomationBlock.hpp"

namespace mda_rack::automation {
// Values are private to the pinned audio graph for this host call. Commit
// only after the entire timeline; the caller brackets commit with its group
// guard and uses generation-tagged stores. Epoch changes revoke old queues.
// A failed late host read may have rendered a prefix, but never commits it.
template<std::size_t N,class Current,class Render,class Commit>
bool execute(Block<N>& plan,int frames,std::array<float,N> values,
             const std::bitset<N>& discrete,Current current,Render render,Commit commit) {
    if(frames<0||!current()||!plan.seal())return false;
    std::bitset<N> changed;
    const int end=frames?frames:1;
    for(int at=0;at<end;){
        Batch batch;
        if(!current()||!plan.advance(at,batch)||!current())return false;
        for(auto update:batch.updates){
            const auto v=discrete.test(update.lane)?(update.value>=.5f?1.f:0.f):update.value;
            if(values[update.lane]!=v){values[update.lane]=v;changed.set(update.lane);}
        }
        if(frames&&!render(at,batch.end-at,values))return false;
        at=batch.end;
    }
    return current()&&commit(values,changed)&&current();
}
}
