# Seventh research batch — Combo, Leslie, Shepard, Dither

Pinned original VST2-era source: pluginguru/mda-effects 66d0536c142af567bb2fe4f547aa61379faaca00. Exact setter, processReplacing and relevant helpers extracted; constructors reproduce source with explicit initialized storage. Combo constructor selects model 0. Original stereo delay-pointer behavior is intentionally preserved for research, not certified. Leslie keeps the original fixed 256-float buffer and wrap conventions. Actual source presets retained in Leslie, not comprehensively qualified.

Shepard is an original audio effect/generator, not a VST instrument. With neutral rate and exact table position 511 the original interpolation reads index 512 from a 512-element array. Reference is explicitly padded; the generated version uses the original table lengths and bounds only the unused neighbor, retaining the original interpolation weight. The unguarded heap-array reproduction produced ASan heap-buffer-overflow, exit 1. Guarded endpoint test: 12/12 at three rates and four blocks. No claim to reproduce undefined original output. No change to defined interpolation arithmetic.

Dither replaces process-global rand with a per-instance 32-bit LCG matching the test model of the classic 15-bit Windows CRT sequence (seed 1). The reference uses 64-bit multiplication/modulo; generated port uses unsigned 32-bit wrap. Five hard-coded initial outputs and 12/12 interleaved separate-instance comparisons passed. This is a fixed-seed algorithm comparison and RNG isolation check, NOT evidence of the original compiled Windows DLL's particular CRT seed/sequence or cross-instance behavior. Native binary reference and reproducible seed lifecycle are still required. Other stochastic effects need independent qualification.

Executed locally: GNU C++20 Release -O2 -Wall -Wextra -Werror -Wno-dangling-else -Wno-sequence-point -fno-fast-math -ffp-contract=off. Two warning suppressions apply to legacy syntax. 9504/9504 exact stereo comparisons (8192 frames, 3 rates, 6 block sizes, four channel-distinct synthetic signals, original defaults, four individual parameter values and eight seeded joint vectors). ASan/UBSan/float-cast-overflow run exit 0, byte-identical CSV. Targeted endpoint and RNG tests with sanitizers exit 0. Negative ASan reproduced Shepard defect by restoring unguarded lookup and original separate heap arrays. Prior 56304 comparisons are historical, not rerun here. 65808 cumulative source-routine comparisons (including padded oracles and fixed-seed Dither); 28 of 35 research kernels. 7 remaining: BeatBox, Looplex, RezFilter, SpecMeter, TalkBox, TestTone, VocInput.

Open: original peaks Combo 11.7222 FS, Leslie 9.6079, Shepard 3.19318, Dither .601562. Earlier gain safety issues remain. No limiter added. No claim to safe generator audition, arbitrary control combinations, production state/automation, original binary equivalence or RT. Full batch-five sanitizer matrix remains open. Research only; no VST3 target or Actions build, no EMU changes.

Reproduce from this directory:
```sh
python3 generate_batch7.py
FLAGS="-std=c++20 -Wall -Wextra -Werror -Wno-dangling-else -Wno-sequence-point -fno-fast-math -ffp-contract=off"
g++ $FLAGS -O2 compare_batch7.cpp -o compare_batch7
./compare_batch7
SAN="-O1 -g -fsanitize=address,undefined,float-cast-overflow -fno-omit-frame-pointer -no-pie"
g++ $FLAGS $SAN compare_batch7.cpp -o compare_batch7_san
./compare_batch7_san
g++ $FLAGS $SAN boundary7.cpp -o boundary7
./boundary7
```
Negative: in temporary copy of Batch7DSP.hpp replace Shepard's `float buf1[512]{},buf2[512]{};` with `float* buf1=new float[512]{};float* buf2=new float[512]{};~Shepard(){delete[] buf1;delete[] buf2;}` and remove `if (i2 > x) i2 = x;`. Change boundary7.cpp's include to the temporary header, compile with sanitizers, require ASan heap-buffer-overflow and nonzero exit. Never retain mutant in product.
