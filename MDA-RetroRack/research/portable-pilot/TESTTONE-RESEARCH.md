# TestTone research kernel

Pinned upstream pluginguru/mda-effects 66d0536c142af567bb2fe4f547aa61379faaca00; mda-vst/src/mdaTestTone.cpp blob d8e7230f2a9b4f10e377b0398c764caf5101720a. Setter, update and render extracted with whitespace/comments normalized and non-Windows masked RNG branch retained. Explicitly initialized original constructor state; display-only formatting stubbed, update counters unsigned. The reference uses the prior research classic CRT model and fixed seed 1; generated kernel uses instance-local equivalent sequence and valid pointer traversal. This establishes only routine-level comparisons for defined initialized state, not actual original plugin binary equivalence.

Executed locally: C++20 GNU, Release flags -O2 -Wall -Wextra -Werror -Wno-misleading-indentation -ffp-contract=off -fno-fast-math. 243/243 exact stereo PCM cases, 4.25 seconds each, all nine mode selections × three rates (44100/48000/96000) × three blocks (63/512/8192) × three channel selections, fixed moderate generator level, silence input, minimum sweep duration. Verified audible/nonzero generated samples in all eight generating modes and silence in off mode; inactive channel always exactly zero. ASan/UBSan/float-cast-overflow run repeated the same matrix, exit 0. Peak 0.0446684 FS for these settings only. Negative test removed generator contribution to right output, exit 1. No test audio auditioned.

Not verified: full parameter matrix, input thru, automatic repeat/partition invariance, dynamic automation, calibration text, preset/recall, extreme output level, full binary reference and realtime qualification. TestTone is a generator effect, no instrument. Native rack must make activation of audible test signals intentional and prevent unexpected starts; no new limiter. Previous 79,125 finite cases historical, not rerun here. 33 effects have positive routine comparisons (TestTone limited matrix), plus provisional RezFilter (three recorded failures). Looplex remains; safety and VST3 implementation not complete.

Reproduce:
```sh
python3 generate_tone.py
g++ -std=c++20 -O2 -Wall -Wextra -Werror -Wno-misleading-indentation -ffp-contract=off -fno-fast-math compare_tone.cpp -o compare_tone
./compare_tone
g++ -std=c++20 -O1 -g -fsanitize=address,undefined,float-cast-overflow -fno-omit-frame-pointer -ffp-contract=off -fno-fast-math -no-pie compare_tone.cpp -o compare_tone_san
./compare_tone_san
```
Negative: in a test-only copy of generated header replace `*out2++ = t * b + r * x;` with `*out2++ = t * b;`, compile with copied test and reference header, require nonzero exit.
