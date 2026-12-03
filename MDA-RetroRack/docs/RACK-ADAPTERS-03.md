# Rack adapters — Bandisto and Loudness

Baseline 2f1f90b1c9970ef1e891adf4d360961326678dfd; reconciled with the already committed eight-effect variant adapter. Engineering 85ca96de7ff5adb0a61928a62d27e51513107e5e. START-HERE and README inspected, nine appended guardrail lines at 3358–3367 inspected via exact commit diff, prior DSP/professional/realtime/audio-fixture standards reopened. Previous unchanged pilot reading coverage retained within research scope only. Current MDA branch and root/product AGENTS verified. Direct git DNS access unavailable; retrieved pinned sources through the GitHub connector, reconstructed exact files locally and checked Git blob identities of the current RackKernel.hpp, RackPilot.hpp, all three previous rack test sources, Pilot.hpp and ExtraDSP.hpp.

Bandisto and Loudness extend the existing shared variant adapter; DeEss and RoundPan remain integrated. Use the existing complete ExtraDSP.hpp directly, without changes to original routines. Configuration storage now holds ten normalized values, including all Bandisto controls; effect-specific count and canonical unused values. Preserve untouched constructor and edited cases separately. For these four kernels configuration recall uses defaults plus setter replay; not an assumption for remaining effects. Extra finite-state checks cover recursive histories. Existing hard bypass, scratch, identity and numerical-fault policies retained. The changed snapshot is still internal research-only memory, not a byte format or a public compatibility contract. No added limiter.

Actual local GNU 14.2.0 C++20 Release and ASan/UBSan/float-cast-overflow executables exit 0. 864 exact direct four-effect serial PCM comparisons (24 permutations, 3 rates, 3 control scenarios, 4 consecutive 512-frame blocks), 864 exact fresh configuration recall comparisons, 216 rollback comparisons after two invalid configurations per case, 216 reset/restore comparisons, 40 mixed old/new live reorder/bypass/in-place comparisons with two independently configured RoundPan instances. Invalid index tests cover Bandisto's 10th parameter and RoundPan's unused fields. Negative local mutation suppressing Bandisto parameter 9 (zero-based) fails with exit 134. Previous 2160 permutations and remaining rack/state tests (40 reorder blocks, 48 recall, 84 rollback and fault/buffer checks) plus the prior DeEss/RoundPan suite (192 direct, 192 recall) rerun in release and sanitizer builds, exit 0. Exact float equality against direct pinned DSP calls, not independent original binary references; signed zero not compared by bit pattern.

Reproduce from MDA-RetroRack:

```sh
FLAGS="-std=c++20 -Wall -Wextra -Werror -fno-fast-math -ffp-contract=off"
for s in pilot state extra extra4; do
  g++ $FLAGS -O2 tests/test_rack_$s.cpp -o test-$s && ./test-$s
  g++ $FLAGS -O1 -g -fsanitize=address,undefined,float-cast-overflow -fno-omit-frame-pointer -no-pie tests/test_rack_$s.cpp -o san-$s && ./san-$s
done
```

Negative in temporary copy: replace d.setParameter(int(index),val) in RackKernel.hpp with d.setParameter(int(index),index==9?.4f:val); require test failure. Do not retain mutant.

Ten effects connected, 25 other adapters remain. RezFilter BLOCKED; Looplex provisional. Prior large-gain and original source behavior issues remain open, particularly Loudness; no safe audition or production fault/recovery claim. This is not a host adapter, complete state serialization, automation, realtime qualification, GUI or release. No CI/EMU changes.
