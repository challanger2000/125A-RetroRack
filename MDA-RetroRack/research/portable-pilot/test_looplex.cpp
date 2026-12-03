#include "LooplexDSP.hpp"
#include <array>
#include <iostream>
#include <cstdlib>
using namespace mda_loop;
void check(bool b){if(!b)std::abort();}
int main(){unsigned cases=0;for(unsigned sr:{44100,48000,96000})for(unsigned n:{1,63,512,8192}){
 Loop k;check(k.prepare(sr,10));std::vector<float> l(n,.125f),r(n,-.25f),a(n),b(n);Event on{0,Event::Toggle},off{n,Event::Toggle};std::array<Event,2> ev{on,off};check(k.render(l,r,a,b,ev));check(k.length()==n&&!k.isRecording()&&k.position()==0);for(unsigned i=0;i<n;i++)check(a[i]==l[i]&&b[i]==r[i]);
 std::fill(l.begin(),l.end(),0);std::fill(r.begin(),r.end(),0);check(k.render(l,r,a,b));for(unsigned i=0;i<n;i++){check(std::abs(a[i]-.125f)<.0001f);check(std::abs(b[i]+.25f)<.0001f);}check(k.position()==0);
 Event wheel{0,Event::Wheel,127};check(k.render(l,r,a,b,{&wheel,1}));for(unsigned i=0;i<n;i++)check(std::abs(a[i])<.00001f&&std::abs(b[i])<.00001f);
 check(k.prepare(sr,10));check(k.render(l,r,a,b));for(unsigned i=0;i<n;i++)check(a[i]==0&&b[i]==0);check(k.length()==0);++cases;
 }
 Loop k;check(k.prepare(8000,10));std::vector<float> l(80001,.25f),r(80001,-.25f),a(80001),b(80001);Event on{0,Event::Toggle};check(k.render(l,r,a,b,{&on,1}));check(k.length()==80000&&k.position()==1);check(a.back()>.49f&&b.back()<-.49f);
 Event invalid{80002,Event::Toggle};check(!k.render(l,r,a,b,{&invalid,1}));check(k.position()==1&&k.isRecording());check(!k.prepare(0,10));check(k.length()==80000);check(!k.controls(NAN,.5f,1,1));
 Loop m;check(m.prepare(44100,10));std::array<float,8> ml{0,0,.1f,.2f,.3f,0,0,0},mr{0,0,-.1f,-.2f,-.3f,0,0,0},ma{},mb{};std::array<Event,2> mid{{{2,Event::Toggle},{5,Event::Toggle}}};check(m.render(ml,mr,ma,mb,mid));check(m.length()==3&&m.position()==0);for(int i=0;i<3;i++){check(std::abs(ma[5+i]-ml[2+i])<.0001f);check(std::abs(mb[5+i]-mr[2+i])<.0001f);}std::array<float,1> z{},za{},zb{};check(m.render(z,z,za,zb));check(m.position()==1);Event sync{0,Event::Resync};check(m.render(z,z,za,zb,{&sync,1}));check(std::abs(za[0]-.1f)<.0001f&&m.position()==1);
 std::cout<<cases<<" record/playback/feedback/reset cases; wrap, mid-block events, resync and invalid-control checks passed\n";
}
