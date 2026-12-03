# Eighth research batch — VocInput, TalkBox, RezFilter

Pinned upstream pluginguru/mda-effects 66d0536c142af567bb2fe4f547aa61379faaca00. Separately extracted routines with initialized reference storage; TalkBox's LPC coefficient scratch arrays are explicitly zero-initialized in both reference and adaptation. Original k[0] is not assigned by Durbin and later coefficients can remain uninitialized on early exit. This defines a deterministic reference, not a proof of undefined original binary behavior. Strict compiler initially warned about r[0] potentially uninitialized; all three arrays now initialized. VocInput preserves constructor resume then suspend, including initial zero pitch step until subsequent resume/setter. VocInput and RezFilter use instance-local Windows CRT-model RNG, compared to fixed-seed serial oracle. Native CRT and concurrent instance lifecycle not yet verified.

Executed GNU 14.2.0 Debian C++20 Release -O2 -Wall -Wextra -Werror -fno-fast-math -ffp-contract=off, 8192 frames, 3 rates, 6 block lengths, four signals, defaults, 4 values per parameter and 8 joint vectors. VocInput 2088/2088, TalkBox 1800/1800, RezFilter 3525/3528 finite bit-identical. Full matrix exit 1: three RezFilter cases generated nonfinite output in both original reference and adaptation, first at frame 262 (48 kHz, block 63, signal 0, scene 47); remaining case identities logged in compare_batch8.err. No attempt to mask or pass nonfinite data. RezFilter remains BLOCKED pending numerical stability, safe control-domain investigation and recovery policy. Do not audition. TalkBox reference peak 6.46436 FS, VocInput .968113 FS; prior safety issues remain. No limiter added.

Shorter sanitizer matrix (4096 frames, blocks 63/512, all rates/signals/parameter scenes) exit 0, 2472/2472 finite exact comparisons; this is a different seeded matrix, does not invalidate full-matrix failures. Full sanitizer matrix NOT RUN. No new negative control executed in this batch. Earlier evidence 65808 comparisons is historical, not rerun here. 30 research kernels with completed finite source-routine matrices, one additional provisional RezFilter kernel, 73221 cumulative finite comparison cases (including 3525 RezFilter, 3 additional failing cases excluded). Four other FX remain (BeatBox, Looplex, SpecMeter, TestTone). Host, GUI, realtime, full binary reference and all safety gates outstanding. No CI triggered; no change to EMU.

Run from directory:
```sh
python3 generate_batch8.py
g++ -std=c++20 -O2 -Wall -Wextra -Werror -fno-fast-math -ffp-contract=off compare_batch8.cpp -o compare_batch8
./compare_batch8 # expected nonzero until RezFilter numerical fault addressed
sed -e 's/constexpr size_t n=8192;/constexpr size_t n=4096;/' -e 's/{1,16,63,128,512,8192}/{63,512}/' compare_batch8.cpp > compare_batch8_short.cpp
g++ -std=c++20 -O1 -g -fsanitize=address,undefined,float-cast-overflow -fno-omit-frame-pointer -ffp-contract=off -fno-fast-math -no-pie compare_batch8_short.cpp -o compare_batch8_san
./compare_batch8_san
```
