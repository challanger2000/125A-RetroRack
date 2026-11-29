#include <array>
#include <cstdint>
#include <optional>
#include <algorithm>
#include <iostream>
#include <span>
#include <cstdlib>
struct Module {std::uint64_t id, incarnation, type; std::array<unsigned,12> keys; std::size_t count;};
struct Bank {enum State {unused,live,retired} state=unused; std::uint64_t id=0,type=0; std::array<unsigned,12> keys{}; std::size_t count=0;};
struct Event {unsigned bank,lane; std::uint64_t epoch,incarnation;};
struct Route {std::uint64_t id; unsigned key;};
struct Model {
 std::array<Bank,12> banks{}; std::uint64_t epoch=1;
 bool attach(const Module& m) {
  if(!m.id||!m.incarnation||!m.type||!m.count||m.count>12) return false;
  for(std::size_t i=0;i<m.count;++i) for(std::size_t j=0;j<i;++j) if(m.keys[i]==m.keys[j])return false;
  for(const auto& b:banks) if(b.state==Bank::live&&b.id==m.id)return false;
  for(auto& b:banks) if(b.state==Bank::unused){b={Bank::live,m.id,m.type,m.keys,m.count};return true;}
  return false;
 }
 void remove(std::uint64_t id){for(auto& b:banks)if(b.state==Bank::live&&b.id==id)b.state=Bank::retired;}
 void newChain(){++epoch;for(auto& b:banks)if(b.state==Bank::live)b.state=Bank::retired;}
 std::optional<Route> route(Event e,std::span<const Module> graph)const {
  if(e.epoch!=epoch||e.bank>=banks.size())return {};
  const auto& b=banks[e.bank];if(b.state!=Bank::live||e.lane>=b.count)return {};
  for(const auto& m:graph) if(m.id==b.id&&m.type==b.type
#ifndef NO_INCARNATION_CHECK
     &&m.incarnation==e.incarnation
#endif
    ){
     if(std::find(m.keys.begin(),m.keys.begin()+m.count,b.keys[e.lane])==m.keys.begin()+m.count)return {};
     return Route{m.id,b.keys[e.lane]};
    }
  return {};
 }
};
unsigned checks=0;
void check(bool x,const char* why){++checks;if(!x){std::cerr<<why<<'\n';std::exit(1);}}
int main(){
 Model m;Module a{1,1,1,{2,7},2},b{2,2,1,{2,7},2};
 check(m.attach(a)&&m.attach(b),"attach");check(!m.attach(a),"duplicate identity");
 std::array graph{a,b};auto e=Event{0,1,1,1};
 auto r=m.route(e,graph);check(r&&r->id==1&&r->key==7,"initial target");
 std::swap(graph[0],graph[1]);r=m.route(e,graph);check(r&&r->id==1&&r->key==7,"reorder identity");
 graph[1].incarnation=3;check(!m.route(e,graph),"stale event on replaced incarnation");
 e.incarnation=3;check(m.route(e,graph).has_value(),"new incarnation");
 graph[1].type=2;check(!m.route(e,graph),"wrong module type");graph[1].type=1;
 graph[1].keys[1]=8;check(!m.route(e,graph),"wrong key");graph[1].keys[1]=7;
 check(!m.route({0,2,1,3},graph),"invalid lane");check(!m.route({12,0,1,3},graph),"invalid bank");
 m.remove(1);check(!m.route(e,graph),"removed lane inert");
 Module c{3,4,1,{2,7},2};check(m.attach(c),"new module gets unused bank");
 std::array graph2{b,c};check(!m.route({0,0,1,4},graph2),"old bank not recycled");check(m.route({2,0,1,4},graph2)->id==3,"new bank target");
 m.newChain();check(!m.route({2,0,1,4},graph2),"chain replacement epoch");
 check(!m.route({2,0,2,4},graph2),"old chain bank retired");
 Model full;for(std::uint64_t i=1;i<=12;++i){Module v{i,i,1,{0,1,2,3,4,5,6,7,8,9,10,11},12};check(full.attach(v),"capacity");for(unsigned k=0;k<12;++k){auto t=full.route({unsigned(i-1),k,1,i},std::span(&v,1));check(t&&t->id==i&&t->key==k,"full capacity lane mapping");}}
 check(!full.attach({13,13,1,{0},1}),"full capacity rejects");full.remove(1);check(!full.attach({13,13,1,{0},1}),"no silent reuse at capacity");
 std::cout<<checks<<" checks passed\n";
}
