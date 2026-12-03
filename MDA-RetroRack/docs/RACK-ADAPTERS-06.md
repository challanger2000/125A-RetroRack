# Rack adapters — Delay and ThruZero; per-instance delay storage

Baseline bd91e6e5d8c3cd901b2252d005876131553576ff; engineering main verified unchanged at 85ca96de7ff5adb0a61928a62d27e51513107e5e. Prior research-scope reading retained; no shipping gate asserted. Existing local RackKernel, RackPilot and Batch3DSP matched pinned blobs before editing. RackBatch4DSP.hpp is an exact extraction of the Delay and ThruZero structs from the existing pinned Batch4DSP.hpp (including original copyright, unchanged namespace and common prefix). No changes to original routines. Preserve ThruZero's special untouched zero feedback and normal setter replay; alternate programs not yet exposed or qualified.

Large delay state is owned by a unique_ptr for Delay only, constructed on exclusive-owner add or staged restore, not in render. The shared inline variant does not grow to the size of the large Delay buffer. Reset/prepare reconstruct the already allocated object in place. Add catches bad_alloc and leaves graph/ID unchanged. Restore stages a separate replacement rack, validates and constructs all requested effects, then swaps slots and metadata only on success. A failure during staged allocation must preserve old audio history, peak, IDs and configuration. This is a research-only exclusive-owner transaction, not concurrent publication, a host callback contract or serialized project state. The bounded full-buffer finite scan and large temporary stack rack remain to be optimized/qualified before shipping; no general realtime claim. No allocation or limiter added to DSP render.

Actual local GNU C++ 14.2.0 Release and ASan/UBSan/float-cast-overflow executables exit 0. 1,200 bit-pattern exact direct serial chain blocks and 1,200 fresh recall blocks (3 rates, original untouched versus edited, both orders, 100 consecutive 512-frame blocks with burst then silence, periodic hard bypass). 918 nonzero tail blocks beyond block 16, including delay wraps. Twelve reset/prepare versus fresh recall comparisons. Test-local new/delete counters show no allocations or frees during tested render/reset/prepare paths. Targeted injected bad_alloc on add and on first/second allocation of a two-Delay restore; failed transactions preserve graph, prior peak and IDs, continuing audio matches independent control; outstanding allocation count unchanged. Successful restore receives fresh consecutive IDs. Negative suppressing Delay parameter 4 aborts exit 134. All six preceding rack test executables rebuilt and run in Release and sanitizer modes; logs matched. The first combined run timed out during later sanitizer compilation, then the remaining three were rebuilt and completed with exit 0. No claim of independent original-binary equivalence or complete fault-injection/allocator coverage.

Reproduce from MDA-RetroRack (Linux, adequate stack):
```sh
ulimit -s 32768
FLAGS="-std=c++20 -Wall -Wextra -Werror -Wno-unused-but-set-variable -fno-fast-math -ffp-contract=off"
for s in pilot state extra extra4 batch3 splitter delay; do
  g++ $FLAGS -O2 tests/test_rack_$s.cpp -o test && ./test || exit 1
  g++ $FLAGS -O1 -g -fsanitize=address,undefined,float-cast-overflow -fno-omit-frame-pointer -no-pie tests/test_rack_$s.cpp -o san && ./san || exit 1
done
```
Warning suppression is for the unchanged original ThruZero unused-but-set dpt variable. Negative in temporary copy: replace d->setParameter(int(index),val) with d->setParameter(int(index),index==4?.33f:val) in RackKernel.hpp; require failure.

15 of 35 effects connected; 20 remain. DubDelay and Degrade not yet integrated; Degrade float-to-int conversion under extreme finite input needs targeted qualification. RezFilter and Dynamics remain BLOCKED. Looplex provisional. Full gain policy, original binary reference, host/state/automation/GUI, real-audio, realtime and release gates remain unqualified. EMU and CI unchanged.
