#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <span>

namespace mda_rack::callback_timing {
struct Summary { double p50{},p95{},p99{},maximum{};std::size_t overruns{}; };
// Durations and budget use the same units. Called outside the timed interval.
// Nearest-rank percentiles, strictly greater than budget counts as a miss.
inline bool summarize(std::span<double> samples,double budget,Summary& out) noexcept {
    if(samples.empty()||!std::isfinite(budget)||budget<=0)return false;
    std::size_t overruns=0;
    for(double sample:samples){
        if(!std::isfinite(sample)||sample<0)return false;
        if(sample>budget)++overruns;
    }
    std::sort(samples.begin(),samples.end());
    const auto rank=[&](unsigned percent){
        const auto n=samples.size();
        const auto index=(n/100)*percent+((n%100)*percent+99)/100;
        return samples[index-1];
    };
    out={rank(50),rank(95),rank(99),samples.back(),overruns};return true;
}
}
