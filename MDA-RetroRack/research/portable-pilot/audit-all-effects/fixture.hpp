#include <array>
#include <vector>
#include <cstdint>
#include <bit>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <cstdio>
#include <algorithm>
#include <string_view>
namespace Steinberg { using int64=std::int64_t; }
using int32=int;
constexpr int kRealtime=0,kOffline=1,kSample32=0,kResultOk=0;
struct ProcessContext { static constexpr int kPlaying=1; double sampleRate{}; int state{}; Steinberg::int64 projectTimeSamples{};};
struct AudioBusBuffers { int numChannels{};float** channelBuffers32{};};
struct ProcessData {int processMode{},symbolicSampleSize{},numSamples{},numInputs{},numOutputs{};AudioBusBuffers *inputs{},*outputs{};ProcessContext* processContext{};};
struct Stream {std::vector<std::uint8_t> data;int maxRead{};};
constexpr std::uint32_t magic=0x3152444d;
void encode32(Stream& s,std::uint32_t x){for(unsigned i=0;i<4;++i)s.data.push_back(std::uint8_t(x>>(8*i)));}
void encodeFloat(Stream& s,float x){encode32(s,std::bit_cast<std::uint32_t>(x));}
std::uint32_t crc32(const std::vector<std::uint8_t>& s){std::uint32_t c=~0u;for(auto v:s){c^=v;for(int i=0;i<8;++i)c=(c>>1)^((0u-(c&1u))&0xedb88320u);}return ~c;}
void require(bool b,const char* s){if(!b)throw std::runtime_error(s);}
// Deliberate test-only stand-in: no effect processing except the independently
// checked TestTone generator. Never used as a product or native VST3 substitute.
struct Host {
    Stream saved; unsigned type{}; bool bypass{}; Host* audio=this; double rate=48000;
    explicit Host(const char*){}
    void start(double r,int32=kRealtime){rate=r;}
    void close(){}
    bool recall(const Stream& s){saved=s;type=s.data.at(24);bypass=s.data.at(14)==128&&s.data.at(15)==63;return true;}
    Stream state(){return saved;}
    int process(ProcessData& d){for(int i=0;i<d.numSamples;++i){auto l=d.inputs->channelBuffers32[0][i],r=d.inputs->channelBuffers32[1][i];if(type==28&&!bypass){l=r=float(std::pow(10.,-1.8)*std::sin(6.283185307179586*437.*double(d.processContext->projectTimeSamples+i)/rate));}
#if defined(NEGATIVE_NO_WRITE)
        if(type==0&&!bypass)continue;
#endif
        d.outputs->channelBuffers32[0][i]=l;d.outputs->channelBuffers32[1][i]=r;}return kResultOk;}
};
