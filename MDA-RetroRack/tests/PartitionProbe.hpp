#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <limits>
#include <stdexcept>
#include <vector>
namespace mda_rack::partition_probe {
struct Result {
    double peak{}, rms{}, referenceRms{};
    std::size_t changed{};
};
// Identical 1-second stereo stimulus and initial state; change ONLY
// callback segmentation. No automation reaches the measured effect.
// This diagnostic intentionally imposes no universal fidelity tolerance.
template<class Factory,class Render>
Result compare(unsigned rate,unsigned hostFrames,unsigned segment,Factory make,Render render){
    if(!rate||!hostFrames||!segment)throw std::runtime_error("invalid probe size");
    auto reference=make(),candidate=make();
    std::vector<float> l(hostFrames),r(hostFrames),a(hostFrames),b(hostFrames),x(hostFrames),y(hostFrames);
    Result result;double squared=0,referenceSquared=0;
    for(unsigned first=0;first<rate;first+=hostFrames){
        const auto n=std::min(hostFrames,rate-first);
        for(unsigned i=0;i<n;++i){
            const double t=double(first+i)/rate;
            l[i]=float(.2*std::sin(2*std::numbers::pi_v<double>*437*t)+.06*std::sin(2*std::numbers::pi_v<double>*1931*t));
            r[i]=float(.15*std::sin(2*std::numbers::pi_v<double>*683*t));
        }
        std::fill_n(a.data(),n,std::numeric_limits<float>::quiet_NaN());
        std::fill_n(b.data(),n,std::numeric_limits<float>::quiet_NaN());
        std::fill_n(x.data(),n,std::numeric_limits<float>::quiet_NaN());
        std::fill_n(y.data(),n,std::numeric_limits<float>::quiet_NaN());
        if(!render(*reference,l.data(),r.data(),a.data(),b.data(),n))throw std::runtime_error("reference render failure");
        for(unsigned offset=0;offset<n;){
            auto count=std::min(segment,n-offset);
            if(!render(*candidate,l.data()+offset,r.data()+offset,x.data()+offset,y.data()+offset,count))throw std::runtime_error("partitioned render failure");
            offset+=count;
        }
        for(unsigned i=0;i<n;++i){
            if(!std::isfinite(a[i])||!std::isfinite(b[i])||!std::isfinite(x[i])||!std::isfinite(y[i]))throw std::runtime_error("nonfinite PCM");
            if(a[i]!=x[i]||b[i]!=y[i])++result.changed;
            for(auto pair:{std::array{a[i],x[i]},std::array{b[i],y[i]}}){
                double d=double(pair[0])-pair[1];result.peak=std::max(result.peak,std::abs(d));squared+=d*d;referenceSquared+=double(pair[0])*pair[0];
            }
        }
    }
    result.rms=std::sqrt(squared/(2.*rate));result.referenceRms=std::sqrt(referenceSquared/(2.*rate));return result;
}
}
