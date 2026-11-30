#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <span>
#include <type_traits>

namespace retrorack {
// Single audio owner. VST3 queues describe piecewise linear segments. The
// implicit point at -1 is the last transmitted value, NOT a sample-and-hold
// of the previous explicit point. The original DSP samples that curve at
// its next 64-frame input quantum boundary. No future point affects an
// already started quantum.
class TimedHostBlock final {
public:
    static constexpr std::size_t capacity=146;
    static constexpr int maxPointsPerQueue=65536;
    struct Queue {
        void* context{};
        int count{};
        bool (*read)(void*,int,int&,double&) noexcept{};
    };
    struct Change {std::size_t parameter{};float normalized{};double precise{};};
private:
    struct Cursor {
        Queue queue{};int index{},offset{},priorOffset=-1;
        double value{},priorValue{};bool registered=false;
    };
    std::array<Cursor,capacity> cursors_{};
    std::array<std::size_t,capacity> indices_{};
    std::array<Change,capacity> changes_{};
    std::size_t count_{};
    int frames_=-1,lastOffset_=-1;
    bool validPoint(const Queue& q,int i,int& offset,double& value)const noexcept {
        return q.read(q.context,i,offset,value)&&offset>=0&&offset<=std::max(0,frames_-1)&&std::isfinite(value)&&value>=0&&value<=1;
    }
public:
    void reset()noexcept{for(std::size_t i=0;i<count_;++i)cursors_[indices_[i]]={};count_=0;frames_=lastOffset_=-1;}
    bool begin(int frames)noexcept{reset();if(frames<0)return false;frames_=frames;return true;}
    bool active()const noexcept{return frames_>=0;}
    int frames()const noexcept{return frames_;}
    bool hasPoints()const noexcept{return count_!=0;}
    bool add(std::size_t parameter,Queue q,double initial)noexcept {
        if(!active()||parameter>=capacity||!q.context||!q.read||q.count<0||q.count>maxPointsPerQueue||q.count>static_cast<long long>(frames_)+1||cursors_[parameter].registered||!std::isfinite(initial)||initial<0||initial>1)return false;
        if(!q.count)return true;
        int previous=-1,first=0;double firstValue=0;
        for(int i=0;i<q.count;++i){int offset=0;double value=0;if(!validPoint(q,i,offset,value)||offset<=previous)return false;
            if(i==0){first=offset;firstValue=value;}previous=offset;}
        cursors_[parameter]={q,0,first,-1,firstValue,initial,true};indices_[count_++]=parameter;
        return true;
    }
    template<class Apply>
    bool advanceThrough(int offset,Apply&& apply)noexcept {
        static_assert(std::is_nothrow_invocable_r_v<bool,Apply&,std::span<const Change>>);
        if(!active()||offset<0||offset>std::max(0,frames_-1)||offset<lastOffset_)return false;
        if(offset==lastOffset_)return true;
        lastOffset_=offset;std::size_t n=0;bool ok=true;
        for(std::size_t i=0;i<count_;++i){const auto parameter=indices_[i];auto& c=cursors_[parameter];
            bool valid=true;
            while(c.index<c.queue.count&&c.offset<=offset){c.priorValue=c.value;c.priorOffset=c.offset;
                if(++c.index==c.queue.count)break;
                int next=0;double value=0;if(!validPoint(c.queue,c.index,next,value)||next<=c.priorOffset){c.index=c.queue.count;ok=false;valid=false;break;}
                c.offset=next;c.value=value;
            }
            if(!valid)continue;
            const double precise=c.index<c.queue.count?std::lerp(c.priorValue,c.value,static_cast<double>(offset-c.priorOffset)/static_cast<double>(c.offset-c.priorOffset)):c.priorValue;
            // Publish one coherent group per observation, including equal-valued
            // endpoints so the precise implicit next-block point is retained.
            const auto v=static_cast<float>(precise);
            changes_[n++]={parameter,v,precise};
        }
        if(n&&!apply(std::span<const Change>(changes_).first(n)))ok=false;
        return ok;
    }
    template<class Remaining,class Render,class Apply>
    bool run(int frames,Remaining&& remaining,Render&& render,Apply&& apply)noexcept {
        static_assert(std::is_nothrow_invocable_r_v<std::size_t,Remaining&>);
        static_assert(std::is_nothrow_invocable_v<Render&,int,int>);
        if(!active()||frames!=frames_)return false;
        if(frames==0)return advanceThrough(0,apply);
        bool ok=true;
        for(int pos=0;pos<frames;){
            if(!advanceThrough(pos,apply))ok=false;
            const auto left=remaining();if(!left||left>64)return false;
            const auto n=static_cast<int>(std::min<std::size_t>(left,static_cast<std::size_t>(frames-pos)));
            render(pos,n);
            pos+=n;
        }
        // Preserve the actual last transmitted curve value for the next block
        // and for stopped-host snapshots, even if it is inside a DSP quantum.
        if(!advanceThrough(frames-1,apply))ok=false;
        return ok;
    }
    template<class Apply>
    bool finish(Apply&& apply)noexcept{const bool ok=!active()||advanceThrough(std::max(0,frames_-1),apply);reset();return ok;}
};
}
