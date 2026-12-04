// Based on mda Looplex, Copyright (c) 2008 Paul Kellett, MIT.
// Derived research candidate: same DSP with snapshot-capable stereo storage.
#pragma once
#include "LooplexDSP.hpp"
#include "PcmSnapshot.hpp"
#include <bit>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <span>
#include <vector>
namespace mda_loop_snapshot {
using mda_loop::Event;
using mda_loop::RecordedPcm;
class Loop {
 std::unique_ptr<mda_snapshot::Storage> data;
 std::size_t allocatedFrames=0;
 static uint32_t pack(int16_t l,int16_t r) noexcept {
    return uint32_t(std::bit_cast<uint16_t>(l))|(uint32_t(std::bit_cast<uint16_t>(r))<<16);
 }
 static int16_t unpack(uint32_t word,unsigned shift) noexcept {
    return std::bit_cast<int16_t>(static_cast<uint16_t>(word>>shift));
 }
 size_t pos=0, len=0, limit=0;
 unsigned sampleRate=0;
 // Published shape, not the mutable DSP cursor. The retained allocation
 // and sampleRate never change during an optimistic control copy.
 static_assert(std::atomic<uint64_t>::is_always_lock_free);
 std::atomic<uint64_t> liveShape{};
 void publishShape() noexcept {
    liveShape.store((uint64_t(limit/(2u*sampleRate))<<32)|uint64_t(len/2));
 }
 unsigned status=0;
 bool recording=false;
 float imix=2.f, pan=.5f, feedback=1.f, omix=.000030517578f, wheel=1.f, dither=0.f;
 uint32_t rng=1;
 int next(){rng=rng*214013u+2531011u;return int((rng>>16)&32767u);}
 static int16_t quantize(float v){return int16_t(std::clamp(int(std::clamp(v,-100000.f,100000.f)+100000.5f)-100000,-32768,32767));}
 void event(const Event& e){if(e.kind==Event::Toggle){record(!recording);}else if(e.kind==Event::Resync){pos=0;}else wheel=1.f-.007874f*float(e.value);}
public:
 // Exclusive non-audio-thread operation, never concurrently with render.
 bool prepare(unsigned rate,unsigned seconds){if(rate<8000||rate>192000||seconds<10||seconds>200||(data&&!data->isIdle()))return false;try{auto fresh=std::make_unique<mda_snapshot::Storage>(size_t(rate)*seconds);data.swap(fresh);}catch(...){return false;}allocatedFrames=size_t(rate)*seconds;sampleRate=rate;return clear(seconds);}
 // Adjust the logical recording capacity without touching the old buffer.
 bool clear(unsigned seconds) noexcept {
    const auto requested=std::size_t(sampleRate)*seconds*2;
    if(seconds<10||seconds>200||requested==0||requested>allocatedFrames*2)return false;
    limit=requested;pos=len=0;status=0;recording=false;rng=1;wheel=1;dither=0;
    publishShape();return true;
 }
 void record(bool on) noexcept {
    recording=on;
    if(!on&&status==1){status=len?2:0;pos=0;}
 }
 bool controls(float input,float p,float fb,float output){for(float v:{input,p,fb,output})if(!std::isfinite(v)||v<0||v>1)return false;imix=2.f*input*input;pan=p;feedback=fb;omix=.000030517578f*output*output;return true;}
 // One serialized control reader. Prepare and restore require quiescence.
 bool readyForExclusiveOperation() const noexcept { return !data||data->isIdle(); }
 bool requestSnapshot() noexcept { return data&&data->request(); }
 bool cancelSnapshot() noexcept { return data&&data->cancel(); }
 bool releaseSnapshot() noexcept { return data&&data->release(); }
 // Audio owner at a block boundary, or exclusive quiescent owner.
 bool serviceSnapshot() noexcept {
    return data&&data->serviceWithDuration(data->pendingRequest(),len/2,unsigned(limit/(2u*sampleRate)));
 }
 struct Snapshot { unsigned rate{}, seconds{}; std::vector<int16_t> samples;
    RecordedPcm view() const noexcept { return {rate,seconds,samples}; }
 };
 bool describeSnapshot(unsigned& rate,unsigned& seconds,std::size_t& frames) const noexcept {
    if(!data||!data->describe(frames,seconds))return false;
    rate=sampleRate;return true;
 }
 bool writeSnapshotLE(unsigned rate,unsigned seconds,std::span<uint8_t> dest) const noexcept {
    unsigned capturedRate=0,capturedSeconds=0;std::size_t frames=0;
    return describeSnapshot(capturedRate,capturedSeconds,frames)&&rate==capturedRate&&seconds==capturedSeconds
        &&dest.size()%4==0&&dest.size()/4==frames&&data->writeFrozenLE(dest);
 }
 bool copySnapshot(Snapshot& out) const {
    if(!data)return false;
    Snapshot next{sampleRate,0,{}};
    if(!data->copyStereo(next.samples,&next.seconds))return false;
    out.samples.swap(next.samples);out.rate=next.rate;out.seconds=next.seconds;return true;
 }
 // Read only immutable allocation fields and atomically published shape.
 // A coherent result requires the outer whole-rack epoch validation.
 bool describeLive(unsigned& rate,unsigned& seconds,std::size_t& frames) const noexcept {
    if(!data)return false;
    const auto shape=liveShape.load();
    rate=sampleRate;seconds=unsigned(shape>>32);frames=uint32_t(shape);return true;
 }
 bool writeLiveLE(unsigned rate,unsigned seconds,std::span<uint8_t> dest) const noexcept {
    return data&&rate==sampleRate&&seconds>=10&&seconds<=200&&dest.size()%4==0
        &&dest.size()/4<=std::size_t(rate)*seconds&&data->writeLiveLE(dest);
 }
 bool copyLive(unsigned rate,unsigned seconds,std::size_t frames,Snapshot& out) const {
    if(!data||rate!=sampleRate||seconds<10||seconds>200||frames>std::size_t(rate)*seconds)return false;
    Snapshot next{rate,seconds,{}};
    if(!data->copyLiveStereo(frames,next.samples))return false;
    out.samples.swap(next.samples);out.rate=rate;out.seconds=seconds;return true;
 }
 bool restoreRecordedPcm(RecordedPcm saved) noexcept {
    if(!data||!data->isIdle()||saved.rate!=sampleRate||saved.seconds<10||saved.seconds>200)return false;
    const auto capacity=size_t(sampleRate)*saved.seconds*2;
    if(capacity>allocatedFrames*2||saved.samples.size()>capacity||saved.samples.size()%2)return false;
    for(size_t i=0;i<saved.samples.size()/2;++i)data->write(i,pack(saved.samples[2*i],saved.samples[2*i+1]));
    limit=capacity;len=saved.samples.size();restartPlayback();publishShape();return true;
 }
 // Quiescent audio owner only. Keep recorded PCM and capacity, reset
 // transport to the beginning and do not replay a Record parameter edge.
 void restartPlayback() noexcept {
    pos=0;status=len?2:0;recording=false;rng=1;wheel=1.f;dither=0.f;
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
    const auto word=pos<len?data->read(pos/2):0u;
    float dl=pos<len?fb*float(unpack(word,0)):0.f;
    float dr=pos<len?fb*float(unpack(word,16)):0.f;
    if(recording)data->write(pos/2,pack(quantize(32768.f*x+dl+dither-previous),quantize(32768.f*y+dr-dither+previous)));
    pos+=2;
    if(pos>=limit){len=limit;pos=0;status=2;}else if(status==1)len=std::max(len,pos);else if(pos>=len)pos=0;
    x+=omix*dl;y+=omix*dr;
   }a[i]=x;b[i]=y;
  }publishShape();return true;
 }
};
}
