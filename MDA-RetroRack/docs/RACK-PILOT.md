# First serial MDA rack integration — research only

Baseline 6aaf30be8185d2225d3e3bc2b51a05d30de3aa77; Engineering 85ca96de7ff5adb0a61928a62d27e51513107e5e. START-HERE read in full, prior unchanged professional behavior, DSP and realtime rules reopened; root and product AGENTS and current research ledger inspected. This is a standalone exclusive-owner pilot, not a shipping source/GUI/host gate. Local Pilot.hpp independently matches remote blob a07ea1530f36b9c47729ec46e8692398e7a8e4e8, unchanged.

RackPilot.hpp connects six existing actual kernels (Overdrive, RingMod, Envelope, Transient, Image, Limiter). No external plugin loader, EMU transport, allocation or lock in this render method. Fixed preallocated scratch and 32 slot storage for this experiment, maximum 8192 frames, stereo, 44.1–96 kHz. Slot identity independent of physical order, monotonically increasing IDs within a single live rack, independent state for same-type instances. Hard bypass freezes module state in this pilot; click-free switching/tail policy and final capacity not decided. All edits/prepare/reset are exclusive-owner operations, not thread-safe host actions. Numerical fault clears output for the whole block and latches until explicit reset; not a qualified audible recovery policy. Finite overload stays finite and unchanged, final peak observed, no added limiter or safety guarantee. Invalid block dimensions/output overlap rejected before processing; valid inputs staged before writing output. No change to original pilot DSP, no invented fixed quantum.

Actual local GNU C++20 Release and ASan/UBSan/float-cast-overflow executables exit 0, same logs:
- 2160 comparisons: every one of 720 permutations of the six kernels at 44.1/48/96 kHz, stereo 128 frames, each first parameter .65; exact float value equality against independently assembled direct serial calls to the same pinned kernels, not a second original-binary sound reference.
- 40 successive blocks, two independently configured RingMod instances with reorder and hard bypass, compared to direct instances; in-place rendering and preserved state across move. Removed-ID rejection, replacement ID uniqueness, experimental 32-slot capacity, invalid setup and parameter checks.
- Empty-chain passthrough, crossed input/output buffers, overlapping output rejection and malformed block, finite above-unity passthrough, NaN and extreme finite internal overflow latch/reset. Negative control reverses traversal order in test-only copy: exit 134. No audible test or output device.

Reproduce from MDA-RetroRack:
```sh
FLAGS="-std=c++20 -Wall -Wextra -Werror -fno-fast-math -ffp-contract=off"
g++ $FLAGS -O2 tests/test_rack_pilot.cpp -o test && ./test
g++ $FLAGS -O1 -g -fsanitize=address,undefined,float-cast-overflow -fno-omit-frame-pointer -no-pie tests/test_rack_pilot.cpp -o test-san && ./test-san
```
Negative: reverse order[j] to order[used-1-j] at render traversal only.

Remaining 29 adapters, state and parameter schema, project recall, master gain and wet/dry, safe transitions, concurrency, sample-offset automation, GUI/branding, native host and real-time deadline evidence, input/headroom and full DSP qualifications NOT RUN/NOT VERIFIED. No release or VST3 created. RezFilter remains blocked; Looplex provisional. Prior reference count unchanged, rack comparisons counted separately. No CI or EMU modification.
