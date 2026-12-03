# Rack adapters — MultiBand, Ambience, RePsycho and Detune

Baseline e223080d7aed27914a97e386df6ea469dabc7e48; Engineering main unchanged at 85ca96de7ff5adb0a61928a62d27e51513107e5e. Previous research-scope reading retained. Local /tmp/mda-rack sources recovered and verified against baseline RackKernel, RackPilot and RackBatch4DSP Git blob hashes. Batch5DSP.hpp retrieved from GitHub and locally reconstructed with matching blob 2c9478d263fe7224ba7be08ed1b2b2703d272efb. Original DSP headers unchanged.

Add four adapters and expand configuration values from 10 to 13 (MultiBand). Detune and RePsycho large buffers are allocated per instance; generalize exclusive reset/prepare reconstruction for owned alternatives. No changes to the previously established transactional restore. RePsycho preserves the existing source-derived endpoint guard; no new algorithm change.

Detune is PROVISIONAL: the exact source position recurrence can round to 4096 for a legitimate normalized detune control .0071 and maximum buffer, at zero-based frame 4095 (48 kHz). Original code would read beyond the logical 4096-element sample array. Preflight reproduces the same float updates for both read heads and rejects before original DSP is invoked if a position lies outside [0,4096). This intentionally latches a numerical fault and mutes the block; it is containment, not an acceptable production correction. Targeted actual Release and ASan/UBSan/float-cast-overflow tests confirmed analytical recurrence, rack containment, latch and recovery after parameter correction/reset. Original unsafe direct read was not executed in this test. Need prove a boundary-only correction and repeat dynamic buffer-change and real-time tests.

Actual local release and sanitizer: 13,824 bit-exact direct four-effect chain blocks plus 13,824 recalled blocks (three rates, three scenes, all 24 permutations, 64 x 512 frames), invalid-state rollback and reset checks. Comparisons against the same pinned DSP routines, not independent original binary references. Negative suppressing parameter 12 in the inline setter fails exit 134. Previous pilot, state, extra, extra4, batch3, splitter and delay Release tests rerun successfully (seven executables). DubDelay regression compiled but run timed out at the combined 200-second limit; NOT PASS in this run. Previous sanitizer suites not rerun. No claim to full realtime, original binary equivalence, all legal control settings or host behavior.

Reproduce from MDA-RetroRack (Linux, adequate stack):
```sh
ulimit -s 32768
FLAGS="-std=c++20 -Wall -Wextra -Werror -Wno-unused-but-set-variable -fno-fast-math -ffp-contract=off"
for s in test_rack_batch5 test_detune_boundary; do
  g++ $FLAGS -O2 tests/$s.cpp -o test && ./test || exit 1
  g++ $FLAGS -O1 -g -fsanitize=address,undefined,float-cast-overflow -fno-omit-frame-pointer -no-pie tests/$s.cpp -o san && ./san || exit 1
done
```

20 of 35 adapters connected in research, including provisional Detune; 15 remaining, Dynamics and RezFilter blocked, Looplex provisional, Degrade conversion qualification outstanding. Original DSP routines unchanged. No CI requested, no EMU changes. Production gates remain open.
