// Synthetic public fixture for the generic engine interface. Never ship this.
#include <bit>
#include <cstdint>
#include <vector>
#include <cstring>
#include <cmath>
#include <new>
using U=std::uint32_t;using B=std::uint8_t;
static std::vector<B> makeCatalog(){
    std::vector<B> b;auto u=[&](U v){for(int i=0;i<4;++i)b.push_back(static_cast<B>(v>>(8*i)));};auto f=[&](float v){u(std::bit_cast<U>(v));};auto s=[&](const char* v){u(static_cast<U>(std::strlen(v)));while(*v)b.push_back(static_cast<B>(*v++));};
    u(0x31435252);u(1);b.insert(b.end(),16,1);b.insert(b.end(),32,2);s("Fixture gain");s("Test");
    u(1);u(0);u(0);f(0);f(8);f(2);f(0);u(0);s("Gain");s("");u(0);
    u(1);s("Triple");u(1);u(0);f(3);return b;
}
struct Module{float gain;float tail=0;};
extern "C" {
__declspec(dllexport) U rr_version(){return 1;}
__declspec(dllexport) const B* rr_catalog(U* n){static const auto bytes=makeCatalog();if(!n)return nullptr;*n=static_cast<U>(bytes.size());return bytes.data();}
__declspec(dllexport) void* rr_create(const wchar_t*,U index,int rate,const float* vals,U n){if(index||rate!=48000||n!=1||!vals||!std::isfinite(vals[0])||vals[0]<0||vals[0]>8)return nullptr;return new(std::nothrow) Module{vals[0]};}
__declspec(dllexport) void rr_destroy(void* p){delete static_cast<Module*>(p);}
__declspec(dllexport) int rr_set(void* p,U key,float v){if(!p||key||!std::isfinite(v)||v<0||v>8)return 0;static_cast<Module*>(p)->gain=v;return 1;}
__declspec(dllexport) int rr_trigger(void*,U){return 0;}
__declspec(dllexport) void rr_tempo(void*,float){}
__declspec(dllexport) int rr_reset(const void*,void* p,U index){if(!p||index)return 0;static_cast<Module*>(p)->tail=0;return 1;}
__declspec(dllexport) int rr_render(void* p,float* b){if(!p||!b)return 0;if(b[0]==1234.f){b[0]=999.f;return 0;}auto* m=static_cast<Module*>(p);if(b[0]==2345.f)m->tail=1;for(int i=0;i<128;++i)b[i]=b[i]*m->gain+m->tail;return 1;}
}
