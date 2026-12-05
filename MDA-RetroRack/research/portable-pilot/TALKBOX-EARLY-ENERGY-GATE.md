# TalkBox early energy gate — 2026-12-05

Research only, base b45760f06fbcb89ba48bcbf9083d74e6586af0c5. No production changes. Native run 47480555607 remains on that base. Previous native run 47479117766 recorded 117 deadline misses / 43000 callbacks, all at 96 kHz and 64/128 frames with 12 TalkBoxes. All 32 ordinary single-TalkBox test profiles are not implied by this statement; no single-TalkBox deadline miss was observed in that particular run. The same run's independent Tester 42 PASS/4 WARNING/0 FAIL and Validator 47/47 belong to 7810279, not the current candidate.

## Scoped experiment

Current RackCheckedBuffers.hpp TalkBox::lpc computes all autocorrelation lags before checking r[0] * 1.001f against 0.00001f. Compute the identical r[0] accumulation first; if below the existing threshold, skip the unused other lags. Otherwise compute lags 1..o in unchanged per-lag addition order. Preserve existing silence branch, Durbin recursion and synthesis. No threshold, frame schedule, gain or sonic law change proposed. This is a standalone correlation experiment, NOT a full LPC/output comparison, and not a production patch.

Actual local GCC C++20 -O3 -fno-fast-math -ffp-contract=off, plus -O1 -g ASan/UBSan -fno-omit-frame-pointer -no-pie: both returned zero; 1900 quiet and 4100 active cases, identical energy bits and gate decisions, and identical bits for all 50 correlation slots in active cases. Sizes 130/720/783/1567/1600, orders 0..49, 24 seeded scenes per size/order: silence, low noise, sine, DC, noise, near-threshold constant, impulse, two-tone. Seed 1743. Near-threshold constant sqrt(1e-5f/(1.001f*n))*float(scene/8+9)*.1f. This does not cover every finite float input or actual processed PCM.

Paired local correlation-only timing, 2000 alternating old/new measurements at each order/quiet combination, length 1567. Microseconds:

| Order | Input | p50 old/new | p99 old/new |
|---|---|---|---|
|9|quiet|5.128 / 1.302|7.491 / 1.312|
|28|quiet|6.018 / 1.302|8.793 / 1.402|
|47|quiet|6.981 / 1.302|18.948 / 1.312|
|9|active|5.638 / 4.907|7.521 / 16.364|
|28|active|5.678 / 4.887|5.819 / 5.098|
|47|active|6.991 / 7.231|18.498 / 18.768|

The active p99 at order 9 regressed in this run; do not claim a general speedup or adopt as production until full frame PCM and repeated native paired timing verify no active regression. Quiet savings alone cannot solve the active twelve-TalkBox workload. No ASIO qualification.

## Exact correlation routines used

```cpp
using R=std::array<float,50>;
R current(const float* b,int n,int o) {R r{};const int common=n-o;for(int i=0;i<common;++i){const float v=b[i];for(int j=0;j<=o;++j)r[j]+=v*b[i+j];}for(int i=common;i<n;++i){const float v=b[i];for(int j=0;j<n-i;++j)r[j]+=v*b[i+j];}r[0]*=1.001f;return r;}
R candidate(const float* b,int n,int o) {R r{};for(int i=0;i<n;++i)r[0]+=b[i]*b[i];r[0]*=1.001f;if(r[0]<0.00001f)return r;const int common=n-o;for(int i=0;i<common;++i){const float v=b[i];for(int j=1;j<=o;++j)r[j]+=v*b[i+j];}for(int i=common;i<n;++i){const float v=b[i];for(int j=1;j<n-i;++j)r[j]+=v*b[i+j];}return r;}
```

## Cascade clarification

Existing ORIGINAL-CASCADE-GAIN.md already reproduced the high native peaks outside the product wrapper using extracted original source routines, including Leslie 836.715515 FS at 44.1 kHz/512 and Delay 139.804565 FS at 48 kHz/512. This supports original cumulative gain as cause of those specific unautomated cascade peaks, not a new rack multiplication bug. No automatic limiter approved; existing Output Trim and overload indication do not constitute protection. No listening/release approval.
