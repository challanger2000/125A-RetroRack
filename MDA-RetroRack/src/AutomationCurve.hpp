#pragma once
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace mda_rack::automation {
struct Point { int offset; double value; };
inline bool normalized(double value) noexcept {
    return std::isfinite(value) && value>=0.0 && value<=1.0;
}
// Queue is immutable for one host call; read(index, Point&) must return bool.
// A distinct cursor is required for each parameter. No allocation or host locks.
template<class Read> class Curve {
    Read read;
    Point left{-1,0.0}, right{};
    int count=0, next=0, frames=0, last=-1;
    bool ready=false, discrete=false;
    double endpoint{};
public:
    explicit Curve(Read reader):read(reader) {}
    bool prepare(int n,int points,double previous,bool stepped=false) noexcept {
        ready=false;
        if(n<0||points<0||points>(n==0?1:n)||!normalized(previous))return false;
        Point p{};int prior=-1;
        for(int i=0;i<points;++i){
            if(!read(i,p)||p.offset<=prior||p.offset>=(n==0?1:n)||!normalized(p.value))return false;
            prior=p.offset;
        }
        left={-1,previous};count=points;next=0;frames=n;last=-1;
        if(count&&!read(0,right))return false;
        endpoint=points?p.value:previous;
        discrete=stepped;ready=true;return true;
    }
    double finalValue() const noexcept {return endpoint;}
    bool valueAt(int sample,double& value) noexcept {
        if(!ready||sample<0||sample<last||sample>=(frames==0?1:frames))return false;
        while(next<count&&right.offset<=sample){
            left=right;++next;
            if(next<count&&!read(next,right)){ready=false;return false;}
        }
        if(discrete||next==count||left.offset>=sample||left.value==right.value)value=left.value;
        else value=left.value+(right.value-left.value)*(double(sample-left.offset)/double(right.offset-left.offset));
        last=sample;return true;
    }
    // Called after valueAt. Skip equal-valued points without splitting DSP
    // blocks at redundant host points. left may then be ahead of last;
    // valueAt holds its plateau until that offset before interpolating.
    bool nextBoundary(int& boundary) noexcept {
        if(!ready||last<0)return false;
        const int end=frames==0?1:frames;
        while(next<count&&right.value==left.value){
            left=right;++next;
            if(next<count&&!read(next,right)){ready=false;return false;}
        }
        boundary=next==count?end:discrete?right.offset:
            (last>left.offset?last+1:left.offset+1);
        if(boundary<=last||boundary>end){ready=false;return false;}
        return true;
    }
};
}
