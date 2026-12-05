#include "LeslieScalarOracle.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <limits>
#include <bit>
#include <cstdint>
// Two independent criteria: exact matched scalar reference; quantitative
// comparison against unmodified original compiled with ordinary math calls.
// Scoped single-effect thresholds (not arbitrary-chain or realtime claims).
struct Error {
    double energy=0, sum=0, peak=0, refPeak=0;
    void add(float ref,float got){double d=double(ref)-got;energy+=double(ref)*ref;sum+=d*d;peak=std::max(peak,std::abs(d));refPeak=std::max(refPeak,std::abs(double(ref)));}
    double relative() const {return energy>0?std::sqrt(sum/energy):sum==0?0:std::numeric_limits<double>::infinity();}
    bool within() const {constexpr double eps=std::numeric_limits<float>::epsilon();return peak<=16*eps*std::max(1.,refPeak)&&relative()<=4*eps;}
};
template<class D> void run(D& d,const float* l,const float* r,float* a,float* b,int n){const float* in[]{l,r};float* out[]{a,b};d.processReplacing(in,out,n);}
int main(){
Error negative;negative.add(.1f,.1001f);if(negative.within())return 5;
Error zero;zero.add(0,0);if(!zero.within())return 6;zero.add(0,1e-8f);if(zero.within())return 7;
size_t blocks=0,words=0,different=0;Error all;double worstScene=0;
for(float rate:{44100.f,48000.f,96000.f})for(int n:{1,63,128,512})for(int scene=0;scene<3;++scene){
batch7_dsp::Leslie original(rate);rack_checked_buffer_dsp::Leslie candidate(rate);leslie_scalar_oracle::FixedOriginal matched(rate);
for(auto* d:{static_cast<batch7_dsp::Leslie*>(&original),static_cast<batch7_dsp::Leslie*>(&candidate),static_cast<batch7_dsp::Leslie*>(&matched)})d->setParameter(0,scene==0?0.f:scene==1?.33f:.66f);
std::array<float,512> l{},r{},a{},b{},x{},y{},u{},v{};Error one;
for(int block=0;block<400;++block){
float value=.7f+.02f*std::sin(float(block)*.07f);
original.setParameter(5,value);candidate.setParameter(5,value);matched.setParameter(5,value);
for(int i=0;i<n;++i){float j=float(block*n+i);l[i]=block%53<40?.1f*std::sin(j*.0123f):0.f;r[i]=block%53<40?.08f*std::cos(j*.0432f):0.f;}
run(original,l.data(),r.data(),a.data(),b.data(),n);run(candidate,l.data(),r.data(),x.data(),y.data(),n);run(matched,l.data(),r.data(),u.data(),v.data(),n);
if(!candidate.finite())return 2;
for(int i=0;i<n;++i)for(int ch=0;ch<2;++ch){
float ref=ch?b[i]:a[i],got=ch?y[i]:x[i],match=ch?v[i]:u[i];
if(!std::isfinite(ref)||!std::isfinite(got)||!std::isfinite(match))return 3;
if(std::bit_cast<std::uint32_t>(got)!=std::bit_cast<std::uint32_t>(match)){std::fprintf(stderr,"matched scalar mismatch rate=%g n=%d scene=%d block=%d sample=%d\n",rate,n,scene,block,i);return 1;}
different+=std::bit_cast<std::uint32_t>(ref)!=std::bit_cast<std::uint32_t>(got);++words;one.add(ref,got);all.add(ref,got);
}
++blocks;
}
if(!one.within()){std::fprintf(stderr,"original numerical gate failed rate=%g n=%d scene=%d peak=%g rms=%g\n",rate,n,scene,one.peak,one.relative());return 4;}
worstScene=std::max(worstScene,one.relative());
for(int i=0;i<256;++i)if(std::bit_cast<std::uint32_t>(matched.hbuf[i])!=std::bit_cast<std::uint32_t>(candidate.hbuf[i]))return 8;
}
std::printf("LESLIE_REFERENCE blocks=%zu words=%zu matched_exact=1 original_bit_differences=%zu original_peak_error=%g original_relative_rms=%g worst_scene_rms=%g numerical_gate=%d\n",blocks,words,different,all.peak,all.relative(),worstScene,int(all.within()));return all.within()?0:9;
}
