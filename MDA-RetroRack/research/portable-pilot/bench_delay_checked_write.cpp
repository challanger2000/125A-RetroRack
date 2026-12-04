#include "RackDelayDSP.hpp"
#include <array>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <memory>
#include <cstdlib>
#include <vector>
using Clock=std::chrono::steady_clock;
template<class D> bool good(const D& d){if constexpr (requires{d.finite();})return d.finite();else{if(!std::isfinite(d.fil0)||d.ipos<0||d.ipos>d.size)return false;for(float v:d.buffer)if(!std::isfinite(v))return false;return true;}}
template<class D> void measure(int n,const char* label){std::vector<std::unique_ptr<D>> nodes;for(int i=0;i<12;++i)nodes.push_back(std::make_unique<D>(96000.f));std::array<float,512> l{},r{};std::vector<double> times;times.reserve(500);float check=0;for(int block=-200;block<500;++block){for(int k=0;k<n;++k){l[k]=.1f*std::sin(float(block*n+k)*.0123f);r[k]=.08f*std::cos(float(block*n+k)*.021f);}const float* in[]{l.data(),r.data()};float* out[]{l.data(),r.data()};auto begin=Clock::now();for(auto& d:nodes){d->processReplacing(in,out,n);if(!good(*d))std::abort();}auto end=Clock::now();check+=l[n-1]+r[n-1];if(block>=0)times.push_back(std::chrono::duration<double,std::micro>(end-begin).count());}std::sort(times.begin(),times.end());std::printf("%s %d frames: p50 %.2f us, p99 %.2f us, max %.2f us, checksum %.9g\n",label,n,times[249],times[494],times.back(),check);}
int main(){for(int n:{64,512}){measure<batch4_dsp::Delay>(n,"full scan");measure<rack_delay_dsp::Delay>(n,"checked write");}}
