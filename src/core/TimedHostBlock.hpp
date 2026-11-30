#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <span>
#include <type_traits>
#include <vector>
#include <new>
#include "Vst3InputContract.hpp"

namespace retrorack {
// Single audio owner. Decode each host point exactly once, validating the
// complete queue before registering it. Store only samples of the linear
// curve at input-quantum boundaries and the host block's last sample. All
// storage is allocated before process; no borrowed queue survives add().
class TimedHostBlock final {
public:
    static constexpr std::size_t capacity=Vst3InputContract::parameterCount;
    static constexpr int maxPointsPerQueue=Vst3InputContract::maxBlock;
    struct Queue {void* context{};int count{};bool (*read)(void*,int,int&,double&) noexcept{};};
    struct Change {std::size_t parameter{};float normalized{};double precise{};};
private:
    std::array<bool,capacity> registered_{};
    std::array<std::size_t,capacity> indices_{};
    std::array<Change,capacity> changes_{};
    std::vector<int> offsets_;
    std::vector<double> samples_;
    std::size_t count_{},observations_{},stride_{};
    int maxFrames_=0,frames_=-1,lastOffset_=-1;
public:
    TimedHostBlock(){if(!configure(1024))throw std::bad_alloc();}
    // Non-RT, only while the host has quiesced processing. The declared host
    // block maximum sizes the observation cache, not the number of points.
    bool configure(int maximum)noexcept {
        if(!Vst3InputContract::validMaximum(maximum))return false;
        if(maximum<=maxFrames_)return true;
        // Defensive bound at the previously supported maximum dense-queue
        // length; larger host configurations are explicitly unsupported.
        if(maximum>maxPointsPerQueue)return false;
        try{
            const auto stride=static_cast<std::size_t>(maximum)/64+3;
            std::vector<int> offsets(stride);
            std::vector<double> samples(stride*capacity);
            offsets_.swap(offsets);samples_.swap(samples);stride_=stride;maxFrames_=maximum;
            return true;
        }catch(...){return false;}
    }
    void reset()noexcept{for(std::size_t i=0;i<count_;++i)registered_[indices_[i]]=false;count_=observations_=0;frames_=lastOffset_=-1;}
    bool begin(int frames,std::size_t remaining=64)noexcept{
        reset();if(frames<0||frames>maxFrames_||!remaining||remaining>64)return false;
        frames_=frames;offsets_[observations_++]=0;
        for(int pos=static_cast<int>(remaining);pos<frames;pos+=64)offsets_[observations_++]=pos;
        if(frames>0&&offsets_[observations_-1]!=frames-1)offsets_[observations_++]=frames-1;
        return true;
    }
    bool active()const noexcept{return frames_>=0;}
    int frames()const noexcept{return frames_;}
    bool hasPoints()const noexcept{return count_!=0;}
    bool add(std::size_t parameter,Queue q,double initial)noexcept {
        if(!active()||parameter>=capacity||!q.context||!q.read||q.count<0||q.count>maxPointsPerQueue||q.count>static_cast<long long>(frames_)+1||registered_[parameter]||!std::isfinite(initial)||initial<0||initial>1)return false;
        if(!q.count)return true;
        auto* values=samples_.data()+parameter*stride_;
        int prior=-1;double priorValue=initial;std::size_t at=0;
        for(int i=0;i<q.count;++i){
            int offset=0;double value=0;
            if(!q.read(q.context,i,offset,value)||offset<=prior||offset>std::max(0,frames_-1)||!std::isfinite(value)||value<0||value>1)return false;
            while(at<observations_&&offsets_[at]<=offset){
                values[at]=std::lerp(priorValue,value,static_cast<double>(offsets_[at]-prior)/static_cast<double>(offset-prior));++at;
            }
            prior=offset;priorValue=value;
        }
        while(at<observations_)values[at++]=priorValue;
        registered_[parameter]=true;indices_[count_++]=parameter;
        return true;
    }
    template<class Apply>
    bool advanceThrough(int offset,Apply&& apply)noexcept {
        static_assert(std::is_nothrow_invocable_r_v<bool,Apply&,std::span<const Change>>);
        if(!active()||offset<0||offset>std::max(0,frames_-1)||offset<lastOffset_)return false;
        if(offset==lastOffset_)return true;
        const auto end=offsets_.begin()+static_cast<std::ptrdiff_t>(observations_);
        const auto it=std::lower_bound(offsets_.begin(),end,offset);
        if(it==end||*it!=offset)return false;
        const auto at=static_cast<std::size_t>(it-offsets_.begin());lastOffset_=offset;
        for(std::size_t i=0;i<count_;++i){const auto parameter=indices_[i];const auto precise=samples_[parameter*stride_+at];changes_[i]={parameter,static_cast<float>(precise),precise};}
        return !count_||apply(std::span<const Change>(changes_).first(count_));
    }
    template<class Remaining,class Render,class Apply>
    bool run(int frames,Remaining&& remaining,Render&& render,Apply&& apply)noexcept {
        static_assert(std::is_nothrow_invocable_r_v<std::size_t,Remaining&>);
        static_assert(std::is_nothrow_invocable_v<Render&,int,int>);
        if(!active()||frames!=frames_)return false;
        if(frames==0)return advanceThrough(0,apply);
        for(int pos=0;pos<frames;){
            if(!advanceThrough(pos,apply))return false;
            const auto left=remaining();if(!left||left>64)return false;
            const auto n=static_cast<int>(std::min<std::size_t>(left,static_cast<std::size_t>(frames-pos)));
            render(pos,n);pos+=n;
        }
        return advanceThrough(frames-1,apply);
    }
    template<class Apply>
    bool finish(Apply&& apply)noexcept{const bool ok=!active()||advanceThrough(std::max(0,frames_-1),apply);reset();return ok;}
};
}
