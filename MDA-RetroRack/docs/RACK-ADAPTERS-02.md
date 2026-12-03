# Rack adapters — DeEss and RoundPan

Research baseline 53254a410f1b9744a73cdb202639a95b98997638. Engineering revision 85ca96de7ff5adb0a61928a62d27e51513107e5e unchanged, START-HERE blob unchanged from preceding full reading. Verified local Pilot.hpp, RackPilot.hpp and test_rack_state.cpp hashes before changes. No shipping coverage claim.

RackKernel introduces a single-owner variant dispatch for the six existing pilot kernels and two additional exact extracted structs. RackExtraDSP.hpp is a byte-for-byte prefix of pinned ExtraDSP.hpp (blob 1b3f2f273b54f30558c8d41c8fa9dc8ee7a6a4c6) before the Bandisto source comment, plus namespace closing brace. It is an intermediate research extraction, not a second independently edited DSP implementation. Preserve original constructor behavior and normalized values; DeEss constructor actually sets its first parameter to .5; RoundPan untouched dphi uses 5/rate. State restore replays setters only on edited slots. New runtime kinds appended to existing six; still in-memory research state, not stable VST3 IDs. State finiteness checks extend to DeEss histories and RoundPan phase. No change to six pinned pilot DSP algorithms.

Actual local GNU 14.2.0 Release and ASan/UBSan/float-cast-overflow executables ran exit 0: 192 direct chain blocks and 192 configuration-recalled blocks with exact stereo float value equality (3 rates x 2 edited variants x 2 orders x 16 blocks), per-block bypass, invalid parameter IDs. Direct calls use same pinned routines, not original VST binaries. Negative swapping stereo output pointers in extra adapter aborted with exit 134. Existing rack permutation, live state, bypass, invalid/fault and recall rollback tests rerun in both builds, exact same logs. No new reference PCM count for original binaries.

Reproduce from MDA-RetroRack:
```sh
FLAGS="-std=c++20 -Wall -Wextra -Werror -fno-fast-math -ffp-contract=off"
for s in pilot state extra; do
  g++ $FLAGS -O2 tests/test_rack_$s.cpp -o test-$s && ./test-$s
  g++ $FLAGS -O1 -g -fsanitize=address,undefined,float-cast-overflow -fno-omit-frame-pointer -no-pie tests/test_rack_$s.cpp -o san-$s && ./san-$s
done
```
Negative: swap a.data() and b.data() only in RackKernel extra output pointer array, temporary test copy.

8 of 35 effects connected; remaining 27, mixed-chain and wider parameter/rate/lifecycle regressions, independent real-audio and original binary references, serialized state, GUI, automation, concurrency, transitions and host/realtime qualification outstanding. No CI, no EMU changes, no release. No claim that same-block comparisons establish arbitrary partition invariance.
