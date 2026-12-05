# TalkBox correlation-only experiment — 2026-12-05

Research continuation at 1d5efae59edd802b81d6e934e9d38ddc833badc3. Current RackCheckedBuffers.hpp TalkBox source blob 087bea41c0c8a8bb5c0adecd829a78a407f05e0f inspected. Engineering head unchanged 3ddf6bda8e480c885a75ff7604405646dcbac69f. No production modification; not a full audit.

## Candidate

Distribute only correlation over arriving analysis samples, not LPC synthesis. Preserve original full-frame synthesis, its checkFrame at wrap, and checked writes. Two arrays of 50 float sums; reset on suspend and respective frame wrap. At each successfully written window sample p, accumulate all lags needed for maximum quality at the fixed rate:

```cpp
const float v=b[p];
const int top=std::min(p,int((.0001f+.0004f)*rate));
for(int j=0;j<=top;++j) a[j]+=b[p-j]*v;
```

At wrap use the accumulated sums in place of the old autocorrelation loops and clear the corresponding accumulator. Retain the current order O for Durbin and synthesis. No change to energy gate, lattice, synthesis scheduling or output. The first partially filled second window starts with zero history. This standalone variant assumes fixed 44.1/48/96 kHz and valid normalized parameters, not a production lifecycle implementation.

## Actual local execution

Standalone reconstruction of current checked TalkBox and candidate (not the compiled RackKernel/VST3): GCC C++20 -O3 -ffp-contract=off -fno-fast-math and -O1 -g ASan/UBSan -fno-omit-frame-pointer -no-pie both returned zero. Local whole.cpp Git blob hash 01361034aa8b56690efd16aff80c806072f449c3, not uploaded with this note. 252 cases = three rates × seven block sizes (1/16/63/64/128/512/8192) × 12 seeded scenes, 32768 frames each. Both stereo outputs and both internal 1600-word buffers compared bitwise at every block. 16,515,072 compared stereo words, 6,150,088 nonzero left samples. Includes channel swap, wet/dry, quality changes between selected blocks, and suspend/reset in selected scenes. Four nonfinite input positions (1/63/511/1567) both latched the checked-write fault in the same 2048-frame call. Initial negative fixture at position 0 did not latch both and was corrected to position 1 because the decimator does not analyze input position 0; outer rack finite-output handling was not exercised. Do not interpret that fixture as a product safety result.

12-instance serial active cascade, 96 kHz/64 samples, 2000 alternating old/new timed blocks at each of two quality settings. Every output block bitwise identical. Local Release timings in microseconds (old/new):

| Quality | p50 | p99 | max | deadline misses (666.667 us) |
|---|---:|---:|---:|---:|
| 0 | 3.265/7.392 | 183.627/145.950 | 371.070/342.065 | 0/0 |
| 1 | 2.865/6.520 | 530.660/458.782 | 915.420/912.446 | 13/12 |

The correlation-only variant increases median work by over 2x and leaves essentially the same number of deadline misses at maximum quality. Remaining full synthesis bursts dominate. Sanitizer timings are not performance evidence.

A second standalone variant kept original correlation and split synthesis into three loops: calculate each k[j]*z[j-1] product before the recurrence; subtract products in descending order and store intermediate x; then update z in descending order. Same 252 complete process cases and 16,515,072 output words exact, but quality 1 p99 568.036/856.342 us and 12/74 deadline misses; quality 0 p99 177.087/491.402 us. Reject this variant as well.

## Decision

Neither candidate enters the product. No new Windows workflow triggered. Native callback fix evidence remains 70/70 regressions, 21/21 host modes, 43 PASS/3 WARNING/0 FAIL independent Tester, 47/47 Validator at b45760f, with 42/43000 deadline misses solely in twelve-live-TalkBox 96k/64 scenarios. Real ASIO and native UI text interaction not verified. Further work must address synthesis burst while preserving exact output and same-frame fault behavior, or explicitly characterize a supported workload rather than promise unbounded real-time capacity. No changes to original DSP, no extra limiter, no release claim.
