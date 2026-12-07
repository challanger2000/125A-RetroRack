#include "AutomationStages.hpp"
#include <algorithm>
#include <array>
#include <bitset>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <source_location>
#include <vector>
using namespace mda_rack::automation;
constexpr unsigned N=451,B=32,C=14,S=B+2;
static unsigned scenario;
static void check(bool b,std::source_location l=std::source_location::current()){if(!b){std::fprintf(stderr,"scenario %u line %u failed\n",scenario,l.line());std::abort();}}
struct Queue{
 std::vector<Point> p;
 static bool read(void* v,int i,Point& point) noexcept {auto& q=*static_cast<Queue*>(v);if(i<0||size_t(i)>=q.p.size())return false;point=q.p[size_t(i)];return true;}
 QueueReader reader(){return {this,read};}
 float expect(int at,float start,bool discrete) const {
  int x=-1;double y=start;
  for(auto a:p){if(a.offset>at){if(!discrete)y=(y*(a.offset-at)+a.value*(at-x))/(a.offset-x);break;}x=a.offset;y=a.value;}
  return discrete?(y>=.5?1.f:0.f):float(y);
 }
};
int main(int argc,char**){
 bool negative=argc>1;
 uint64_t samples=0,comparisons=0,skips=0,committed=0,published=0;
 for(int frames:{0,1,63,512,8192,8193})for(int cap:{31,512,8192})for(unsigned shape=0;shape<4;++shape){
  ++scenario;if(negative&&!(frames==63&&cap==31&&shape==0))continue;
  int len=std::max(1,frames);std::array<Queue,N> q;std::array<float,N> initial{},ends{};std::bitset<N> discrete,mask;
  discrete.set(1);for(unsigned b=0;b<B;++b)discrete.set(2+b*C+13);
  std::array<StageLanes,S> stages{};
  for(unsigned b=0;b<B;++b){auto bank=(b* (shape%2?7:1)+shape)%B;unsigned cnt=shape==0?13:(bank*3+shape)%14;stages[b]={{{2+bank*C,cnt},{2+bank*C+13,1}}};}
  stages[B]={{{0,1},{0,0}}};stages[B+1]={{{450,1},{0,0}}};
  for(unsigned i=0;i<N;++i){
   initial[i]=discrete[i]?float((i+shape)%2):float((i+shape)%9)/8.f;
   if(i==1){initial[i]=0; if(len>1){q[i].p.push_back({len/3,1.});q[i].p.push_back({len-1,0.});if(q[i].p[0].offset==q[i].p[1].offset)q[i].p.erase(q[i].p.begin());}}
   else if(shape==0||(i+shape)%5!=0){
    std::array<int,4> times{0,len/3,len*2/3,len-1};
    for(unsigned k=0;k<times.size();++k)if(q[i].p.empty()||q[i].p.back().offset!=times[k])q[i].p.push_back({times[k],double((i*3+k*5+shape)%9)/8.});
   }
   mask[i]=!q[i].p.empty();ends[i]=q[i].expect(len-1,initial[i],discrete[i]);
  }
  Block<N> plan;check(plan.begin(frames));for(unsigned i=0;i<N;++i)check(plan.add(i,q[i].reader(),int(q[i].p.size()),initial[i],discrete[i]));
  std::vector<unsigned> visit(frames),prep(frames);unsigned pub=0,com=0;
  auto same=[&](auto& v,auto& m){check(m==mask);for(unsigned i=0;i<N;++i)check(v[i]==ends[i]);};
  check(executeStages(plan,frames,cap,initial,discrete,1,stages,[]{return true;},
   [&](int at,int n,bool bypass){check(pub==1&&com==0&&n>0&&n<=cap&&at>=0&&at+n<=frames);for(int k=at;k<at+n;++k){check(prep[k]++==0&&bypass==(q[1].expect(k,initial[1],true)==1));skips+=bypass;}return true;},
   [&](size_t stage,int chunk,int at,int n,const auto& values){check(stage<S&&n>0&&at>=chunk&&at+n<=frames&&pub==1&&com==0);for(int k=at;k<at+n;++k){check(prep[k]==1&&q[1].expect(k,initial[1],true)==0&&visit[k]++==stage);for(auto range:stages[stage])for(unsigned i=range.first;i<range.first+range.count;++i){float expected=q[i].expect(k,initial[i],discrete[i]);if(negative&&stage==0&&i==range.first)expected+=.25f;check(std::abs(values[i]-expected)<=1e-7f);++comparisons;}++samples;}return true;},
   [&](const auto& v,const auto& m){same(v,m);check(pub==1&&com++==0);++committed;return true;},
   [&](const auto& v,const auto& m){same(v,m);check(pub++==0&&com==0);++published;return true;}));
  check(pub==1&&com==1);
  for(int k=0;k<frames;++k)check(prep[k]==1&&visit[k]==(q[1].expect(k,initial[1],true)==1?0:S));
 }
 if(negative){std::puts("NEGATIVE NOT DETECTED");return 0;}
 check(committed==72&&published==72);
 std::printf("%llu maximum-layout automation timelines, %llu stage frames, %llu lane-sample comparisons, %llu bypass frames PASS\n",(unsigned long long)committed,(unsigned long long)samples,(unsigned long long)comparisons,(unsigned long long)skips);
}
