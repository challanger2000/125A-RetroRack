#include "LeslieScalarOracle.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <limits>
#include <bit>
#include <cstdint>
// The legacy rotor clock was restarted by every processReplacing call.
// Compare intact original math within a continuous interval, not the defect.
struct Error {
    double energy=0,sum=0,peak=0,refPeak=0;
    void add(float ref,float got){double d=double(ref)-got;energy+=double(ref)*ref;sum+=d*d;peak=std::max(peak,std::abs(d));refPeak=std::max(refPeak,std::abs(double(ref)));}
    double relative() const {return energy>0?std::sqrt(sum/energy):sum==0?0:std::numeric_limits<double>::infinity();}
    bool within() const {constexpr double eps=std::numeric_limits<float>::epsilon();return peak<=16*eps*std::max(1.,refPeak)&&relative()<=4*eps;}
};
template<class D> void run(D& d,const float* l,const float* r,float* a,float* b,int n){const float* in[]{l,r};float* out[]{a,b};d.processReplacing(in,out,n);}
int main(){
    Error negative;negative.add(.1f,.1001f);if(negative.within())return 5;
    Error zero;zero.add(0,0);if(!zero.within())return 6;zero.add(0,1e-8f);if(zero.within())return 7;
    unsigned scenes=0;std::size_t words=0;Error all;
    for(float rate:{44100.f,48000.f,88200.f,96000.f})for(int n:{1,63,128,512,4096})for(float speed:{0.f,.33f,.66f}){
        batch7_dsp::Leslie original(rate);
        rack_checked_buffer_dsp::Leslie candidate(rate);
        leslie_scalar_oracle::FixedOriginal matched(rate);
        for(auto* d:{&original,static_cast<batch7_dsp::Leslie*>(&candidate),static_cast<batch7_dsp::Leslie*>(&matched)})d->setParameter(0,speed);
        std::array<float,4096> l{},r{},a{},b{},x{},y{},u{},v{};
        for(int i=0;i<n;++i){l[i]=.1f*std::sin(float(i)*.0123f);r[i]=.08f*std::cos(float(i)*.0432f);}
        run(original,l.data(),r.data(),a.data(),b.data(),n);run(matched,l.data(),r.data(),u.data(),v.data(),n);
        for(int at=0;at<n;){int count=std::min(17,n-at);run(candidate,l.data()+at,r.data()+at,x.data()+at,y.data()+at,count);at+=count;}
        if(!candidate.finite())return 2;
        Error one;
        for(int i=0;i<n;++i)for(int ch=0;ch<2;++ch){
            float ref=ch?b[i]:a[i],got=ch?y[i]:x[i],match=ch?v[i]:u[i];
            if(!std::isfinite(ref)||!std::isfinite(got)||!std::isfinite(match))return 3;
            if(std::bit_cast<std::uint32_t>(got)!=std::bit_cast<std::uint32_t>(match)){
                std::fprintf(stderr,"continuous matched scalar mismatch rate=%g n=%d speed=%g sample=%d\n",rate,n,speed,i);return 1;
            }
            one.add(ref,got);all.add(ref,got);++words;
        }
        if(!one.within())return 4;
        ++scenes;
    }
    std::printf("LESLIE_CONTINUOUS_ORIGINAL scenes=%u words=%zu peak_error=%g relative_rms=%g\n",scenes,words,all.peak,all.relative());return scenes==60&&all.within()?0:9;
}
