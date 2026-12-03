# Rack adapters — Combo, Leslie, Shepard, Dither

Baseline 3c809cd3317b928c8e320c2a47f5a091120eb75b. Engineering main verified at 85ca96de7ff5adb0a61928a62d27e51513107e5e during continuation, prior research-scope reading retained. The local Batch7DSP.hpp exactly matches pinned Git blob b2c5c4cd8f3e126ac80a01688c897b183c8cdb67. Original research file unchanged. Three effects connect directly; Dither has a separately derived rack-only guard for undefined signed 32-bit conversion. The original defined quantization multiplication, conversion and scaling are preserved. When the scaled value is nonfinite or outside the representable float-to-int domain, return NaN to the rack's numerical-fault latch instead of performing undefined conversion. No limiter, saturation or change to normal quantization. Instance RNG unchanged. Combo's original stereo buffer-position behavior retained. Shepard's earlier guarded interpolation endpoint retained. Leslie exposes its existing program-zero parameter order; other original programs not qualified.

Actual local strict GNU C++ Release test completed successfully. 23,040 bit-pattern exact direct serial chain blocks and 23,040 configuration-recalled blocks, 1,152 rollback probes followed by continuing PCM comparison, and 1,152 reset comparisons: three rates, two block lengths, eight scenes, all 24 permutations, twenty blocks per case, control edits, bypass and post-roll. Direct references are the pinned routines, not separately loaded original binaries. Quantizer valid/invalid boundary probes and actual finite-input out-of-range Dither render fault/latch/reset passed. First sanitizer build with -g timed out; -O1 -g0 ASan/UBSan/float-cast-overflow build and full execution separately completed successfully with halt_on_error=1 and matching logs. Negative changing invalid conversion handling to return 0 aborts exit 134 at line 36. Prior suites not rerun this continuation. No claim of exhaustive legal-parameter or hostile-input safety, native hosts, realtime qualification or release.

Reproduce from MDA-RetroRack:
```sh
ulimit -s 32768
FLAGS="-std=c++20 -Wall -Wextra -Werror -Wno-unused-but-set-variable -Wno-sequence-point -Wno-dangling-else -fno-fast-math -ffp-contract=off"
g++ $FLAGS -O2 tests/test_rack_batch7.cpp -o test && ./test
g++ $FLAGS -O1 -g0 -fsanitize=address,undefined,float-cast-overflow -fno-omit-frame-pointer -no-pie tests/test_rack_batch7.cpp -o san
UBSAN_OPTIONS=halt_on_error=1 ASAN_OPTIONS=halt_on_error=1 ./san
```
Warning suppressions are for legacy source patterns. Negative in temporary copy: replace the invalid-domain NaN return in RackDitherDSP.hpp with 0.f and require failure.

26 of 35 research adapters connected. Nine remain; Dynamics and RezFilter blocked. All product gates still open; EMU unchanged, no Actions requested.
