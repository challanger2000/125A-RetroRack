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
    bool ready=false;
public:
    explicit Curve(Read reader):read(reader) {}
    bool prepare(int n,int points,double previous) noexcept {
        ready=false;
        if(n<0||points<0||points>(n==0?1:n)||!normalized(previous))return false;
        Point p{};int prior=-1;
        for(int i=0;i<points;++i){
            if(!read(i,p)||p.offset<=prior||p.offset>=(n==0?1:n)||!normalized(p.value))return false;
            prior=p.offset;
        }
        left={-1,previous};count=points;next=0;frames=n;last=-1;
        if(count&&!read(0,right))return false;
        ready=true;return true;
    }
    bool valueAt(int sample,double& value) noexcept {
        if(!ready||sample<0||sample<last||sample>=(frames==0?1:frames))return false;
        while(next<count&&right.offset<=sample){
            left=right;++next;
            if(next<count&&!read(next,right)){ready=false;return false;}
        }
        if(next==count||left.offset==sample||left.value==right.value)value=left.value;
        else value=left.value+(right.value-left.value)*(double(sample-left.offset)/double(right.offset-left.offset));
        last=sample;return true;
    }
};
}
