#include "../src/AutomationCurve.hpp"
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <span>
#include <vector>
using mda_rack::automation::Point;
static void check(bool b){if(!b)std::abort();}
static void equal(double actual,double expected){check(std::abs(actual-expected)<1.e-12);}
struct Read {
    std::span<const Point> points;
    bool operator()(int i,Point& p) const noexcept {
        if(i<0||static_cast<std::size_t>(i)>=points.size())return false;
        p=points[static_cast<std::size_t>(i)];return true;
    }
};
static std::vector<double> render(int n,std::span<const Point> points,double previous){
    mda_rack::automation::Curve c(Read{points});check(c.prepare(n,static_cast<int>(points.size()),previous));
    std::vector<double> result;for(int i=0;i<(n?n:1);++i){double value=-1;check(c.valueAt(i,value));result.push_back(value);}
    return result;
}
int main(){
    const std::array<Point,2> step{{{58,.5},{59,.75}}};
    auto samples=render(128,step,.5);
    for(int i=0;i<128;++i)equal(samples[i],i<59?.5:.75);
    unsigned frames=0;
    // Independent affine oracle across every host partition, using implicit point -1.
    for(int size=1;size<=257;++size)for(int start:{0,17,93}){
        constexpr int total=1024;double previous=double(start)/total;
        for(int offset=0;offset<total-start;){
            const int n=std::min(size,total-start-offset);
            const std::array<Point,1> end{{{n-1,double(start+offset+n)/total}}};
            const auto part=render(n,end,previous);
            for(int i=0;i<n;++i){equal(part[i],double(start+offset+i+1)/total);++frames;}
            previous=part.back();offset+=n;
        }
    }
    const std::array<Point,3> piece{{{0,.25},{4,.75},{7,.125}}};
    const std::array<double,10> expected{.25,.375,.5,.625,.75,13./24.,1./3.,.125,.125,.125};
    const auto result=render(10,piece,.9);for(int i=0;i<10;++i)equal(result[i],expected[i]);
    const std::array<Point,1> flush{{{0,.875}}};equal(render(0,flush,.25).front(),.875);
    equal(render(0,{},.25).front(),.25);for(auto x:render(8192,{},.25))equal(x,.25);
    const auto nan=std::numeric_limits<double>::quiet_NaN(),inf=std::numeric_limits<double>::infinity();
    for(auto invalid:std::array<Point,6>{{{-1,.5},{128,.5},{0,-.01},{0,1.01},{0,nan},{0,inf}}}){
        mda_rack::automation::Curve c(Read{std::span<const Point>(&invalid,1)});double x=-1;
        check(!c.prepare(128,1,.5)&&!c.valueAt(0,x)&&x==-1);
    }
    for(auto invalid:std::array{std::array{Point{2,.5},Point{2,.6}},std::array{Point{2,.5},Point{1,.6}}}){
        mda_rack::automation::Curve c(Read{invalid});check(!c.prepare(128,2,.5));
    }
    mda_rack::automation::Curve c(Read{step});double x=-1;
    check(!c.prepare(128,3,.5));check(!c.prepare(128,129,.5));check(!c.prepare(-1,0,.5));check(!c.prepare(128,0,nan));
    check(c.prepare(128,2,.5));check(c.valueAt(59,x));equal(x,.75);check(!c.valueAt(58,x));check(!c.valueAt(128,x));
    std::printf("%u affine sample checks across 771 partitions; step, piecewise, zero-frame and invalid queue checks\n",frames);
}
