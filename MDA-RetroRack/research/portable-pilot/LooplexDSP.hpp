// Based on mda Looplex, Copyright (c) 2008 Paul Kellett, MIT.
// Single-owner research kernel, not a host adapter.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <span>
#include <vector>
namespace mda_loop {
struct Event { unsigned offset; enum Kind { Toggle, Resync, Wheel } kind; unsigned value=0; };
// Non-owning view: obtain/copy only with exclusive ownership, never during render.
struct RecordedPcm { unsigned rate, seconds; std::span<const int16_t> samples; };
class Loop {
 std::vector<int16_t> data;
 size_t pos=0, len=0, limit=0;
 unsigned sampleRate=0;
 unsigned status=0;
 bool recording=false;
 float imix=2.f, pan=.5f, feedback=1.f, omix=.000030517578f, wheel=1.f, dither=0.f;
 uint32_t rng=1;
 int next(){rng=rng*214013u+2531011u;return int((rng>>16)&32767u);}
 static int16_t quantize(float v){return int16_t(std::clamp(int(std::clamp(v,-100000.f,100000.f)+100000.5f)-100000,-32768,32767));}
 void event(const Event& e){if(e.kind==Event::Toggle){record(!recording);}else if(e.kind==Event::Resync){pos=0;}else wheel=1.f-.007874f*float(e.value);}
public:
 // Exclusive non-audio-thread operation, never concurrently with render.
 bool prepare(unsigned rate,unsigned seconds){if(rate<8000||rate>192000||seconds<10||seconds>200)return false;try{std::vector<int16_t> fresh(size_t(rate)*seconds*2,0);data.swap(fresh);}catch(...){return false;}sampleRate=rate;return clear(seconds);}
 // Adjust the logical recording capacity without touching the old buffer.
 bool clear(unsigned seconds) noexcept {
    const auto requested=std::size_t(sampleRate)*seconds*2;
    if(seconds<10||seconds>200||requested==0||requested>data.size())return false;
    limit=requested;pos=len=0;status=0;recording=false;rng=1;wheel=1;dither=0;
    return true;
 }
 void record(bool on) noexcept {
    recording=on;
    if(!on&&status==1){status=len?2:0;pos=0;}
 }
 bool controls(float input,float p,float fb,float output){for(float v:{input,p,fb,output})if(!std::isfinite(v)||v<0||v>1)return false;imix=2.f*input*input;pan=p;feedback=fb;omix=.000030517578f*output*output;return true;}
 // Project content is recorded PCM, not a running transport. Both methods
 // require exclusive non-audio ownership. A view expires on any modification.
 RecordedPcm recordedPcm() const noexcept {
    return {sampleRate, sampleRate ? unsigned(limit/(2u*sampleRate)) : 0u,
            {data.data(),len}};
 }
 bool restoreRecordedPcm(RecordedPcm saved) noexcept {
    if(!sampleRate || saved.rate!=sampleRate || saved.seconds<10 || saved.seconds>200)
        return false;
    const auto capacity=std::size_t(sampleRate)*saved.seconds*2;
    if(capacity>data.size() || saved.samples.size()>capacity || saved.samples.size()%2)
        return false;
    // Validate before touching existing state. No allocation, no resampling.
    if(!saved.samples.empty())
        std::memmove(data.data(),saved.samples.data(),saved.samples.size_bytes());
    limit=capacity; len=saved.samples.size(); pos=0; status=len?2:0;
    recording=false; rng=1; wheel=1.f; dither=0.f;
    return true;
 }
 size_t length()const{return len/2;} size_t position()const{return pos/2;} bool isRecording()const{return recording;}
 bool render(std::span<const float> l,std::span<const float> r,std::span<float> a,std::span<float> b,std::span<const Event> events={}){
  const size_t n=l.size();if(limit==0||r.size()!=n||a.size()!=n||b.size()!=n)return false;
  size_t prev=0;for(auto e:events){if(e.offset<prev||e.offset>n||e.kind<Event::Toggle||e.kind>Event::Wheel||(e.kind==Event::Wheel&&e.value>127))return false;prev=e.offset;}
  for(size_t i=0;i<n;++i)if(!std::isfinite(l[i])||!std::isfinite(r[i]))return false;
  size_t ev=0;
  for(size_t i=0;i<=n;++i){while(ev<events.size()&&events[ev].offset==i)event(events[ev++]);if(i==n)break;
   float x=l[i],y=r[i];y*=imix*pan;x*=imix-pan*imix;
   if(recording&&status==0)status=1;
   if(status){const float previous=dither;dither=.000061f*float(next()-16384);const float fb=feedback*wheel;
    float dl=pos<len?fb*float(data[pos]):0.f;if(recording)data[pos]=quantize(32768.f*x+dl+dither-previous);++pos;
    float dr=pos<len?fb*float(data[pos]):0.f;if(recording)data[pos]=quantize(32768.f*y+dr-dither+previous);++pos;
    if(pos>=limit){len=limit;pos=0;status=2;}else if(status==1)len=std::max(len,pos);else if(pos>=len)pos=0;
    x+=omix*dl;y+=omix*dr;
   }a[i]=x;b[i]=y;
  }return true;
 }
};
}
