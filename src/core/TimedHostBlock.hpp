#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <span>
#include <type_traits>

namespace retrorack {
// Single audio owner. Queues belong to one host process call and are borrowed
// only until finish/reset. Explicit point times use a zero-order hold; the
// original DSP consumes them at the next 64-frame input quantum boundary.
// A point inside an already started quantum cannot retroactively change it.
class TimedHostBlock final {
public:
    static constexpr std::size_t capacity=146; // master, bypass, 144 stable lanes
    static constexpr int maxPointsPerQueue=65536;
    struct Queue {
        void* context{};
        int count{};
        bool (*read)(void*,int,int&,double&) noexcept{};
    };
    struct Change {std::size_t parameter{};float normalized{};};
private:
    struct Cursor {Queue queue{};int index{},offset{};float value{};bool registered=false;};
    std::array<Cursor,capacity> cursors_{};
    std::array<std::size_t,capacity> indices_{};
    std::array<Change,capacity> changes_{};
    std::size_t count_{};
    int frames_=-1,nextOffset_=-1;
    bool validPoint(const Queue& q,int i,int& offset,double& value)const noexcept {
        return q.read(q.context,i,offset,value)&&offset>=0&&offset<=std::max(0,frames_-1)&&std::isfinite(value)&&value>=0&&value<=1;
    }
public:
    void reset()noexcept{for(std::size_t i=0;i<count_;++i)cursors_[indices_[i]]={};count_=0;frames_=nextOffset_=-1;}
    bool begin(int frames)noexcept{reset();if(frames<0)return false;frames_=frames;return true;}
    bool active()const noexcept{return frames_>=0;}
    int frames()const noexcept{return frames_;}
    bool hasPoints()const noexcept{return nextOffset_>=0;}
    // Validate the full bounded queue before accepting any of its points.
    // Duplicate parameter queues are rejected, as are invalid sample offsets.
    bool add(std::size_t parameter,Queue q)noexcept {
        if(!active()||parameter>=capacity||!q.context||!q.read||q.count<0||q.count>maxPointsPerQueue||q.count>static_cast<long long>(frames_)+1||cursors_[parameter].registered)return false;
        if(!q.count)return true;
        int previous=-1,first=0;float initial=0;
        for(int i=0;i<q.count;++i){int offset=0;double value=0;if(!validPoint(q,i,offset,value)||offset<previous)return false;
            if(i==0){first=offset;initial=static_cast<float>(value);}previous=offset;}
        cursors_[parameter]={q,0,first,initial,true};indices_[count_++]=parameter;
        if(nextOffset_<0||first<nextOffset_)nextOffset_=first;
        return true;
    }
    template<class Apply>
    bool advanceThrough(int offset,Apply&& apply)noexcept {
        static_assert(std::is_nothrow_invocable_r_v<bool,Apply&,std::span<const Change>>);
        if(!active()||offset<0||offset>std::max(0,frames_-1))return false;
        if(nextOffset_<0||offset<nextOffset_)return true;
        nextOffset_=-1;std::size_t n=0;bool ok=true;
        for(std::size_t i=0;i<count_;++i){const auto parameter=indices_[i];auto& c=cursors_[parameter];bool changed=false;float latest=0;
            while(c.index<c.queue.count&&c.offset<=offset){latest=c.value;changed=true;const int prior=c.offset;
                if(++c.index==c.queue.count)break;
                int next=0;double value=0;if(!validPoint(c.queue,c.index,next,value)||next<prior){c.index=c.queue.count;ok=false;changed=false;break;}
                c.offset=next;c.value=static_cast<float>(value);
            }
            if(changed)changes_[n++]={parameter,latest};
            if(c.index<c.queue.count&&(nextOffset_<0||c.offset<nextOffset_))nextOffset_=c.offset;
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
            // Commit the last point in the consumed range for a stopped-host
            // snapshot. RackStream's input latch prevents a retroactive change.
            if(!advanceThrough(pos+n-1,apply))ok=false;
            pos+=n;
        }
        return ok;
    }
    template<class Apply>
    bool finish(Apply&& apply)noexcept{const bool ok=!active()||advanceThrough(std::max(0,frames_-1),apply);reset();return ok;}
};
}
