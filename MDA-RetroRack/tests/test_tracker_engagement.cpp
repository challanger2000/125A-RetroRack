#include "../src/RackTrackerDSP.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>
using PCM=std::array<std::vector<float>,2>;
constexpr int frames=32768;
static void check(bool b){if(!b)std::abort();}
template<class D> PCM render(float rate,int scene,const PCM& input,int block){D d(rate);if(scene)d.setParameter(0,.37f);PCM out{std::vector<float>(frames),std::vector<float>(frames)};for(int at=0;at<frames;at+=block){const float* in[]{input[0].data()+at,input[1].data()+at};float* p[]{out[0].data()+at,out[1].data()+at};d.processReplacing(in,p,std::min(block,frames-at));}for(auto& channel:out)for(float v:channel)check(std::isfinite(v));return out;}
int main(){unsigned cases=0;for(float rate:{44100.f,48000.f,88200.f,96000.f})for(int scene=0;scene<2;++scene){PCM input{std::vector<float>(frames),std::vector<float>(frames)};for(int i=0;i<frames*3/4;++i){const double t=double(i)/rate;input[0][i]=float(.12*std::sin(6.283185307179586*437*t)+.06*std::cos(6.283185307179586*137*t));input[1][i]=float(.09*std::sin(6.283185307179586*683*t)-.04*std::cos(6.283185307179586*179*t));if(scene&&i%4096==0){input[0][i]=.6f;input[1][i]=.4f;}}
 const auto ref=render<batch6_dsp::Tracker>(rate,scene,input,frames);for(int block:{1,31,63,128,512,8192}){const auto actual=render<rack_tracker_dsp::Tracker>(rate,scene,input,block);check(actual==ref);++cases;}}
 std::printf("Tracker original W20 engagement: %u exact stereo comparisons\n",cases);}
