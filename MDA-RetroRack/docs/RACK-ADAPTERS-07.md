# Rack adapter — DubDelay

Baseline 3e2eef79378de630ec037ecd88ae01482c095170; Engineering main verified unchanged at 85ca96de7ff5adb0a61928a62d27e51513107e5e. Prior research-scope reading retained. Reused actual local /tmp/mda-rack directory, checked local RackKernel, RackPilot and all four existing DSP headers against the parent Git tree. Full audit not asserted.

The existing pinned DubDelay struct is extracted verbatim from Batch4DSP.hpp (blob 404477a25552b686710577d9d9a7c83641b8f40b) into RackBatch4DSP.hpp alongside Delay and ThruZero. No changes to original routines. Preserve actual .50 time constructor default, all seven normalized controls, per-block interpolation behavior and original feedback envelope. Allocate the 323768-float delay storage per instance on exclusive add/restore; reuse the allocation on reset/prepare. Apply the existing transactional restore path. Add history finiteness and delay position checks; full buffer scan is a research containment measure, not a deadline-qualified production implementation.

Actual local GNU C++ Release and ASan/UBSan/float-cast-overflow run exit 0 with identical logs. 14,688 bit-pattern exact direct comparisons and 14,688 fresh configuration recall comparisons (3 rates, 512/8192 block lengths, 3 parameter scenes, 786432 frames per case; original defaults, maximum delay/modulation, scheduled delay changes, periodic bypass, warmup, input burst and post-roll). 925 nonzero post-burst blocks, 18 fresh reset/prepare/recall comparisons. Direct calls use same pinned routine, not original VST binaries. The sample-rate/partition matrix is compared at each fixed partition; cross-partition equality not claimed. A temporary pointer-dispatch mutation fixing parameter 5 at .33 causes the new test to abort exit 134. All seven previous rack test programs rebuilt and passed in Release, including earlier Delay allocation counters and allocation-failure rollback. Previous programs were NOT rerun under sanitizers in this continuation; DubDelay-specific allocation failure and maximum-capacity stress NOT RUN.

Reproduce from MDA-RetroRack:
```sh
ulimit -s 32768
FLAGS="-std=c++20 -Wall -Wextra -Werror -Wno-unused-but-set-variable -fno-fast-math -ffp-contract=off"
g++ $FLAGS -O2 tests/test_rack_dub.cpp -o test && ./test
g++ $FLAGS -O1 -g -fsanitize=address,undefined,float-cast-overflow -fno-omit-frame-pointer -no-pie tests/test_rack_dub.cpp -o san && ./san
```
Negative in temporary copy: replace the pointer setter call d->setParameter(int(index),val) with d->setParameter(int(index),index==5?.33f:val); require failure.

16 of 35 effects connected; 19 remain. Degrade float-to-int conversion qualification outstanding. Dynamics and RezFilter BLOCKED; Looplex provisional. Full gain policy, native original reference, real-audio, state/automation, GUI and real-time/host gates still open. No Actions requested, no EMU changes.
