# Rack adapters — VocInput, TalkBox, TestTone

Baseline 72f02eb9918278e8c334c62bfd5b4aceb61e06df. Engineering main verified unchanged at 85ca96de7ff5adb0a61928a62d27e51513107e5e during continuation; prior research-scope reading retained. Exact local source hashes match pinned Batch8DSP.hpp d98502ccbf53e9dfb4f2ba41ddffae9f694d6d70 and TestToneDSP.hpp 2910bec040d08bff101888cad03c12fd7bf2171b. Original DSP unchanged. TalkBox large state allocated per instance on exclusive add/restore and reconstructed in place on reset. Generator mode/defaults and parameter 5/6 mapping retained. Native TestTone display strings not implemented in the source research kernel. These remain audio effects, not MIDI instruments.

VocInput original constructor sets fixed pitch and then suspend clears pstep; changing a control in fixed mode calculates pstep; entering either tracking mode leaves the previous pstep unchanged. Canonical full setter replay alone cannot restore the last fixed-mode pitch seed when a later tracking-mode pitch edit changes the value. Introduce a configuration-only seed field (last normalized fixed-pitch setter, or -1 if none), not the live tracked pitch. Reconstruct the seed at the current rate during reset/recall; reject malformed seed or seed supplied for another effect. The in-memory state is not a serialized compatibility ABI. Does not preserve live DSP history.

Actual local strict GNU C++ Release and -O1 -g0 ASan/UBSan/float-cast-overflow executables ran successfully with identical logs and sanitizer halt_on_error=1. 6,912 bit-pattern exact direct-chain comparisons and 6,912 fresh configuration recall comparisons, 72 rollback pairs and 72 reset comparisons (3 rates, 2 block sizes, 6 cold-configuration scenes including opposite fixed/tracking setter order, both chain orders, 96 blocks with midstream parameter edits and post-roll). TestTone all nine modes at three rates, 13,248 exact long-duration block comparisons including impulse/sweep start. Negative replacing nonnegative configuration seed with zero aborts exit 134 at line 27. Prior suites not rerun this continuation. No claim of independent original-binary equivalence or complete state/host/realtime safety.

Reproduce from MDA-RetroRack:
```sh
ulimit -s 32768
FLAGS="-std=c++20 -Wall -Wextra -Werror -Wno-unused-but-set-variable -Wno-sequence-point -Wno-dangling-else -fno-fast-math -ffp-contract=off"
g++ $FLAGS -O2 tests/test_rack_batch8.cpp -o test && ./test
g++ $FLAGS -O1 -g0 -fsanitize=address,undefined,float-cast-overflow -fno-omit-frame-pointer -no-pie tests/test_rack_batch8.cpp -o san
UBSAN_OPTIONS=halt_on_error=1 ASAN_OPTIONS=halt_on_error=1 ./san
```
Negative in temporary copy: replace applySeed(s.seed) in RackPilot.hpp restore with applySeed(s.seed<0?s.seed:0.f); require failure.

29 of 35 research adapters connected; six remain. Dynamics and RezFilter blocked. All product gates still open; EMU unchanged, no Actions requested.
