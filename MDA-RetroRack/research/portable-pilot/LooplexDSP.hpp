// Based on mda Looplex, Copyright (c) 2008 Paul Kellett, MIT.
// Single-owner research kernel, not a host adapter.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <span>
#include <vector>
namespace mda_loop {
struct Event { unsigned offset; enum Kind { Toggle, Resync, Wheel } kind; unsigned value=0; };
class Loop {
 std::vector<int16_t> data;
 size_t pos=0, len=0;
 unsigned status=0;
 bool recording=false;
 float imix=2.f, pan=.5f, feedback=1.f, omix=.000030517578f, wheel=1.f;
 uint32_t rng=1;
 int next(){rng=rng*214013u+2531011u;return int((rng>>16)&32767u);}
 static int16_t quantize(float v){return int16_t(std::clamp(int(std::clamp(v,-100000.f,100000.f)+100000.5f)-100000,-32768,32767));}
 void event(const Event& e){if(e.kind==Event::Toggle){recording=!recording;if(!recording&&status==1){status=len?2:0;pos=0;}}else if(e.kind==Event::Resync){pos=0;}else wheel=1.f-.007874f*float(e.value);}
public:
 // Exclusive non-audio-thread operation, never concurrently with render.
 bool prepare(unsigned rate,unsigned seconds){if(rate<8000||rate>192000||seconds<10||seconds>200)return false;try{std::vector<int16_t> fresh(size_t(rate)*seconds*2,0);data.swap(fresh);}catch(...){return false;}pos=len=0;status=0;recording=false;rng=1;wheel=1;return true;}
 bool controls(float input,float p,float fb,float output){for(float v:{input,p,fb,output})if(!std::isfinite(v)||v<0||v>1)return false;imix=2.f*input*input;pan=p;feedback=fb;omix=.000030517578f*output*output;return true;}
 size_t length()const{return len/2;} size_t position()const{return pos/2;} bool isRecording()const{return recording;}
 bool render(std::span<const float> l,std::span<const float> r,std::span<float> a,std::span<float> b,std::span<const Event> events={}){
  const size_t n=l.size();if(data.empty()||r.size()!=n||a.size()!=n||b.size()!=n)return false;
  size_t prev=0;for(auto e:events){if(e.offset<prev||e.offset>n||e.kind<Event::Toggle||e.kind>Event::Wheel||(e.kind==Event::Wheel&&e.value>127))return false;prev=e.offset;}
  for(size_t i=0;i<n;++i)if(!std::isfinite(l[i])||!std::isfinite(r[i])||std::abs(l[i])>16.f||std::abs(r[i])>16.f)return false;
  size_t ev=0;float d0=0.f;
  for(size_t i=0;i<=n;++i){while(ev<events.size()&&events[ev].offset==i)event(events[ev++]);if(i==n)break;
   float x=l[i],y=r[i];y*=imix*pan;x*=imix-pan*imix;
   if(recording&&status==0)status=1;
   if(status){float d1=d0;d0=.000061f*float(next()-16384);const float fb=feedback*wheel;
    float dl=fb*float(data[pos]);if(recording)data[pos]=quantize(32768.f*x+dl+d0-d1);++pos;
    float dr=fb*float(data[pos]);if(recording)data[pos]=quantize(32768.f*y+dr-d0+d1);++pos;
    if(pos>=data.size()){len=data.size();pos=0;status=2;}else if(status==1)len=std::max(len,pos);else if(pos>=len)pos=0;
    x+=omix*dl;y+=omix*dr;
   }a[i]=x;b[i]=y;
  }return true;
 }
};
}
