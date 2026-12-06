#include "../src/AutomationCurve.hpp"
#include <vector>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <algorithm>
using namespace mda_rack::automation;
struct Reader{const std::vector<Point>& points; bool operator()(int i,Point& p) const noexcept {if(i<0||std::size_t(i)>=points.size())return false;p=points[i];return true;}};
static void check(bool ok){if(!ok)std::abort();}
static double expected(const std::vector<Point>& q,int i,double prev,bool stepped){
    Point prior{-1,prev};for(auto p:q){if(i>=p.offset){prior=p;continue;}if(stepped)return prior.value;return (prior.value*(p.offset-i)+p.value*(i-prior.offset))/(p.offset-prior.offset);}return prior.value;
}
int main(int argc,char**){unsigned long long scenarios=0,frames=0,batches=0,jumps=0;for(int n=0;n<=8;++n){int count=n?n:1;unsigned patterns=1u<<(2*count);for(unsigned pat=0;pat<patterns;++pat){std::vector<Point> q;for(int i=0;i<count;++i){auto symbol=(pat>>(2*i))&3u;if(symbol)q.push_back({i,(symbol-1)*.5});}for(double previous:{0.,.5,1.})for(bool stepped:{false,true}){Curve c(Reader{q});check(c.prepare(n,q.size(),previous,stepped));check(c.finalValue()==(q.empty()?previous:q.back().value));for(int at=0;at<count;){int end=0;double v=-1;check(c.valueAt(at,v)&&c.nextBoundary(end));check(at<end&&end<=count);for(int i=at;i<end;++i){auto e=expected(q,i,previous,stepped);if(argc>1)e+=.125;check(std::abs(e-v)<1e-12);++frames;}at=end;++batches;}++scenarios;
for(int stride:{2,3,5}){Curve d(Reader{q});check(d.prepare(n,q.size(),previous,stepped));for(int i=0;i<count;i+=stride){double v=-1;check(d.valueAt(i,v));check(std::abs(v-expected(q,i,previous,stepped))<1e-12);++jumps;}}
}}}std::printf("scenarios=%llu dense_frames=%llu batches=%llu sparse_reads=%llu PASS\n",scenarios,frames,batches,jumps);}
