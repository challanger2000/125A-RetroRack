# Integrated RezFilter research candidate

Baseline 43d94f723c5df37d6a00c95115f00c32e80df890. Local inherited headers verified with git hash-object: RezFilterLattice.hpp f2695fe2a9a5a9d75a56b0cfc533baf8b4cbcab4, peak_response.hpp 066cac76105416b2631841e45faf89d5e433f83f, resonance_projection.hpp cbfcb053d7e17f843ba507d03df8e2dfa962ae99. Original Batch8DSP.hpp unchanged. Engineering revision 85ca96de7ff5adb0a61928a62d27e51513107e5e: START-HERE unchanged; new guardrail on simultaneous parameter cohorts/tail metadata inspected; requires future host integration tests, not claimed here.

Integrated research-only double-precision Schur state, original normalized control equations, envelope, triggered and free-running modulation, sine and sample/hold LFO, instance RNG. Per-sample phase wrap deliberately differs from original block-end wrap. Original triggered envelope e2 remains computed but cutoff uses env as in original. Projection cached for exactly unchanged coefficients. Explicit experimental policy, state/input/output fault latch, explicit reset. No clipping, no limiter. Abrupt zeroing is not qualified for listening; no product policy chosen. Single owner only. No host adapter.

Executed GNU 14.2.0 C++20 Release and ASan/UBSan/float-cast-overflow, byte-identical logs, exit 0. Negative removing output check abort exit 134. 78 fixed full-control impulse cases compared to independently evaluated double original recurrence, max error 3.33067e-19 FS. 144 cross-partition comparisons (16384 frames, 3 rates, 12 scenes, 4 block sizes) and 72 timed parameter timeline comparisons, same PCM across candidate partitions. These compare candidate to itself under changed partition, NOT original modulation fidelity. Known static unstable domain gives finite nonzero output at low input. Test-only budget ratio 8, input per channel 1, state 16, output 1. In all 100 seeded high-drive rapid-automation scenes the latch triggered; this is a blocker for usable recovery, not a safety or musical PASS. No audition, no audio output device. Full modulation oracle, actual PCM comparison to original binary, near-boundary/long-duration behavior, in-place/alias contracts, performance, real audio and rack gain staging, product fault recovery and host integration NOT VERIFIED. No release or CI. Historical reference counts unchanged.

Reproduce from directory:
```sh
FLAGS="-std=c++20 -Wall -Wextra -Werror -fno-fast-math -ffp-contract=off"
g++ $FLAGS -O2 test_candidate.cpp -o candidate && ./candidate
g++ $FLAGS -O1 -g -fsanitize=address,undefined,float-cast-overflow -fno-omit-frame-pointer -no-pie test_candidate.cpp -o candidate-san && ./candidate-san
```
Negative: temporary copy removes only the explicit output-budget check; test must fail. No production modification.
