# Rack pilot configuration recall

Baseline 24bd94bc8b2c29d291d52077e2aea659bcde5807, Engineering revision 85ca96de7ff5adb0a61928a62d27e51513107e5e unchanged, full START-HERE inspected. Existing local Pilot.hpp, RackPilot.hpp and test_rack_pilot.cpp verified by git hash-object against remote blobs. This remains an exclusive-owner six-effect research rack, not a JUCE or VST3 implementation.

Add typed versioned in-memory configuration snapshot: order, effect kind, parameter values, bypass and edited flag. The latter is necessary because the original Limiter's constructor attack coefficient differs from recalculation even for an equal-value setter. Validate every active slot and parameter before modifying live graph; reject invalid version, count, type, nonfinite/out-of-range values and noncanonical unused/default fields. Successful restore constructs fresh DSP histories at current prepared sample rate and issues fresh instance IDs to reject old live commands. Failure preserves graph and existing DSP state. No serialized file format, persistent automation IDs or parallel host recall contract yet. Runtime IDs are deliberately distinct from future host IDs. Edited flag suffices for current six pilot kernels (deterministic full coefficient updates); do not generalize to kernels with setter-order dependence.

Actual local GNU 14.2.0 Release and ASan/UBSan/float-cast-overflow tests: 48 exact stereo blocks after configuration recall (3 sample rates x 2 edited variants x 2 bypass variants x 4 blocks); 84 invalid snapshot rollback checks comparing continuing audio history with untouched reference rack, empty recall, stale instance IDs, and equal-value Limiter setter distinction. Both builds exit 0. Negative forcing setter replay even for untouched slots aborts exit 134. Existing 2160 permutations, 40 live reorder/bypass/in-place blocks and buffer/numerical fault probes rerun in release and sanitizer builds, exit 0. These are configuration-level comparisons of the same pilot kernels, not original plugin binary or DAW recall tests.

Reproduce from MDA-RetroRack:
```sh
FLAGS="-std=c++20 -Wall -Wextra -Werror -fno-fast-math -ffp-contract=off"
g++ $FLAGS -O2 tests/test_rack_state.cpp -o state-test && ./state-test
g++ $FLAGS -O1 -g -fsanitize=address,undefined,float-cast-overflow -fno-omit-frame-pointer -no-pie tests/test_rack_state.cpp -o state-san && ./state-san
```
Negative: remove the if(s.edited) guard before setter replay in a temporary copy. Existing rack test commands in RACK-PILOT.md.

29 remaining adapters not connected; state byte encoding, stable VST3 parameter namespace, automation, concurrency, transitions, GUI/branding, native host and realtime qualification open. No original DSP edits, no CI, no EMU changes. No release.
