# Ninth research batch — BeatBox, SpecMeter

Pinned original VST2-era source: pluginguru/mda-effects at 66d0536c142af567bb2fe4f547aa61379faaca00. Exact setter, replacing and relevant helper bodies extracted from verified source blobs with whitespace/comments normalized. BeatBox fixed owned buffers sized to original high-rate branch and zeroed histories; original constructor leaves several states unspecified and only partially fills the second snare buffer. Reference explicitly defines all initial storage as zero. Original constructor's coefficient arithmetic reproduced via setter with the original initial key-audition timers cleared. BeatBox is a drum replacement audio effect with recorded/generated samples, not a MIDI instrument. Instance-local classic CRT-model RNG, compared to fixed-seed serial oracle; original loaded binary and actual seed not verified. Preserve original replacing-path right thru uses left input; recording transition and whole-block audition behavior remain open, do not claim production correctness. No original GUI or VST2 SDK imported.

SpecMeter preserves original analyzer filter bank, output pass-through, peak/mean-square, correlation and band computation; original fourth parameter and uninitialized minima explicitly zeroed. Actual rate sets kmax/topband as original setSampleRate. Meter parameters 1–3 do not modify DSP in original routine; do not pretend they work. Snapshot delivery to GUI, meaningful display scaling, long-running counter bounds and full VST3 analyzer behavior still need qualification.

Local Debian GNU 14.2.0 C++20 Release -O2 -Wall -Wextra -Werror -fno-fast-math -ffp-contract=off: 5904/5904 finite bit-identical cases (BeatBox 4104, SpecMeter 1800), 8192 frames, 3 rates, 6 block sizes, 4 signals, untouched defaults, four values per control and eight seeded joint vectors. SpecMeter compared pass-through PCM to actual inputs and checked final peak, mean-square, correlation, 32 bands and update counter against extracted routine. Targeted negative disabled left band accumulation without altering audio: 1350/1800 SpecMeter cases detected; exit 1, all BeatBox comparisons unchanged. Shorter ASan/UBSan/float-cast-overflow run (same 8192 frames, two blocks 63/512, three rates, all signals/settings) 1968/1968, exit 0. Full sanitizer matrix NOT RUN. No new dynamic recording transition/preset, cross-partition or full binary reference checks. Original observed peak BeatBox 2.7093 FS, SpecMeter 0.6 FS (unchanged input).

Prior 73221 finite comparisons historical, not rerun here. New cumulative 79125 finite source-routine comparisons (including provisional RezFilter's 3525 finite cases); 32 FX with finite positive matrices, RezFilter provisional with 3 prior numerical failures, Looplex and TestTone still outstanding. Existing incomplete sanitizer/safety gates remain. No build, CI, or EMU changes. No release.

Reproduce from directory:
```sh
python3 generate_batch9.py
g++ -std=c++20 -O2 -Wall -Wextra -Werror -fno-fast-math -ffp-contract=off compare_batch9.cpp -o compare_batch9
./compare_batch9
sed 's/{1,16,63,128,512,8192}/{63,512}/' compare_batch9.cpp > compare_batch9_short.cpp
g++ -std=c++20 -O1 -g -fsanitize=address,undefined,float-cast-overflow -fno-omit-frame-pointer -ffp-contract=off -fno-fast-math -no-pie compare_batch9_short.cpp -o compare_batch9_san
./compare_batch9_san
```

Negative (temporary test header only): set the coefficient of left band accumulation to zero, leaving PCM pass-through intact. Compile comparison with that temporary header and require failure. The mutant is not retained in shipping sources.
