# Sixth research batch — Tracker, Vocoder

Original source pin pluginguru/mda-effects 66d0536c142af567bb2fe4f547aa61379faaca00. Exact setter/render/helper routines independently extracted, whitespace/comments normalized. Reconstructed constructor histories explicitly zeroed. Original Vocoder mirror includes mutex locking and clipping/NaN handling; retain the latter because they are original behavior, not a new output limiter. Generated DSP removes two lock guards and mutex only under single-owner research contract (not safe for concurrent calls on same instance); rack must serialize DSP/control ownership, with no audio-thread locking. Tracker pitch-tracking denominators and original output peaks still need adversarial review. Vocoder receives modulator/carrier audio on two channels and produces original dual mono; no MIDI instrument is introduced.

Actual local GNU C++20 Release -O2 -Wall -Wextra -Werror -Wno-unused-but-set-variable -fno-fast-math -ffp-contract=off: 5904/5904 exact reference routine comparisons, 8192 frames, 3 rates × 6 blocks × 4 signals × 41 control scenes per effect. ASan/UBSan/float-cast-overflow run exit 0 with identical CSV. Negative invert Vocoder right output: 2952/2952 Vocoder cases detected, Tracker unchanged, exit 1. Additional 90/90 exact Vocoder cases (five original preset parameter arrays, 3 rates, 3 block sizes, frozen or scheduled band-count/channel changes), separate instances interleaved with a differently controlled instance. This is serialized interleaving, NOT concurrent ownership or actual host automation qualification. 1474557 reference samples nonzero in those 90 cases.

Prior cumulative comparison count 50310, not rerun here. New total 56304 (5904+90 additional). 24 research FX, 11 remaining. Tracker measured max original peak 2.98372 FS; Vocoder 1 FS. No product-level safety approval, full original binary/host equivalence, reset, real audio, cross-partition equivalence or RT qualification. Full fifth batch sanitizer matrix still incomplete. No EMU changes, no CI.

Run from this directory:
```sh
python3 generate_batch6.py
FLAGS="-std=c++20 -Wall -Wextra -Werror -Wno-unused-but-set-variable -fno-fast-math -ffp-contract=off"
g++ $FLAGS -O2 compare_batch6.cpp -o compare_batch6
./compare_batch6
g++ $FLAGS -O2 dynamic_vocoder.cpp -o dynamic_vocoder
./dynamic_vocoder
g++ $FLAGS -O1 -g -fsanitize=address,undefined,float-cast-overflow -fno-omit-frame-pointer -no-pie compare_batch6.cpp -o compare_batch6_san
./compare_batch6_san
```

Negative: in a temporary generated header replace `*out1++ = o; *out2++ = o;` with `*out1++ = o; *out2++ = -o;`, compile the comparison against that header and require failure. Do not retain mutant in DSP.
