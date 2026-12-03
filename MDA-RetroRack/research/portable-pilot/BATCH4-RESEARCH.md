# Fourth portable research batch: Delay, DubDelay, ThruZero, Degrade

Pinned upstream original VST2-era source: pluginguru/mda-effects @ 66d0536c142af567bb2fe4f547aa61379faaca00. Exact setter, replacing and helper bodies extracted from the four source blobs, with comments/whitespace removed. The reference reproduces original constructor defaults using actual provided rate. Explicit all-zero delay histories include the extra ring samples the original Delay/DubDelay suspend omitted; uninitialized memory is not a valid sonic reference. Owned fixed buffers avoid allocation during processing, retain original ring dimensions and index conventions. DubDelay's constructor overrides nominal time .30 to .50. ThruZero constructor clears feedback after resume; keep that initial behavior until a setter. Three alternative factory programs retained in data, not qualified yet. Degrade retains per-channel processing and its exact block-end state clearing. Mechanical pointer changes and input constness only in generated DSP; ExtraKernel is the same research adapter. No VST2 SDK.

Local GNU 14.2.0 Debian C++20 Release -O2 -Wall -Wextra -Werror -Wno-unused-but-set-variable -fno-fast-math -ffp-contract=off. The one warning suppression is for original ThruZero's unused dpt. 9504/9504 exact stereo comparisons (8192 frames, 3 rates, 6 block sizes, 4 signals, untouched defaults, four one-parameter settings per control and eight seeded joint vectors). Same invalid-control/block, empty-block and in-place checks as batch three. Additionally 54/54 long-tail comparisons, 720000 frames each, 3 rates x 3 blocks x 2 time/rate settings for each delay/flanger. A 360000-frame cold silent warmup, 4096-frame stereo burst, then silence exercises full delay wraps and actual nonzero tail; minimum observed tail samples above 1e-7: Delay 40959, DubDelay 4104, ThruZero 734. Mutation removes Delay's wet taps, long-tail test fails with PCM mismatch, exit 1. ASan/UBSan including float-cast-overflow run of both tests produces byte-identical CSVs, exit 0. Earlier three executables rerun, CSVs byte-identical. Total distinct source-routine comparisons across 18 FX: 39654 (39600 regular plus 54 long-tail).

NOT VERIFIED: independent full original binary/host initialization, arbitrary-partition equivalence (notably DubDelay resets its modulation interpolation counter on every host block; Degrade clears state at certain block ends), all presets, dynamic automation, latency/tail declaration, safe gain/fault recovery, actual real-time deadlines, rack/DAW. Equal sample counts in reference and port do not prove host partition invariance. Delay max observed original peak 1.1377 FS, DubDelay 1.13561, ThruZero 1.32198, Degrade 2.29439. Earlier Loudness/Dynamics safety concerns remain open. No limiter added; do not audition extreme fixtures. 17 FX remain unported; no JUCE VST3 or public release yet. No CI triggered.

Reproduce on Linux from this directory (large test-local fixed buffers require adequate stack):
```sh
ulimit -s 32768
python3 generate_batch4.py
FLAGS="-std=c++20 -Wall -Wextra -Werror -Wno-unused-but-set-variable -fno-fast-math -ffp-contract=off"
g++ $FLAGS -O2 compare_batch4.cpp -o compare_batch4
./compare_batch4
g++ $FLAGS -O2 long_tail_batch4.cpp -o long_tail_batch4
./long_tail_batch4
```
For sanitizer tests use -O1 -g -fsanitize=address,undefined,float-cast-overflow -fno-omit-frame-pointer -no-pie instead of -O2. The negative control was local: replace only the first exact wet expressions "*out1++ = y * a + ol; *out2++ = y * b + or_;" in generated Batch4DSP.hpp with "*out1++ = y * a; *out2++ = y * b;"; run long_tail_batch4 and require nonzero exit. Never retain mutant in shipping sources.
