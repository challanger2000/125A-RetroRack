# Fifth research batch — MultiBand, Detune, Ambience, RePsycho!

Pinned upstream VST2-era routines: pluginguru/mda-effects at 66d0536c142af567bb2fe4f547aa61379faaca00. The exact upstream setter/render/helper bodies are separately extracted with comments and whitespace removed; constructors are reconstructed from the source with explicit zero state for omitted fields and fixed owned buffers. Original MultiBand low-band gain use of tmp3 is retained, not silently corrected; complete preset selection and original host initialization are not qualified. This is a raw single-owner DSP research pilot, not yet integrated with ExtraKernel or JUCE.

**RePsycho boundary defect:** high-quality mode at unity pitch can evaluate the interpolation neighbor at index 22050 in both original 22050-element buffers, although its weight is zero. Reference storage is padded with one zero sample explicitly, so the comparison does not claim that undefined behavior of the original allocation is reproducible. Generated port keeps original buffer length and clamps only the end neighbor. No original defined DSP arithmetic changed. Local targeted negative restored the unguarded neighbor with original-size separate heap arrays; ASan reported heap-buffer-overflow, READ of size 4, exit 1. Guarded targeted test 12/12 exact last-frame stereo outputs (44.1/48/96 kHz × 1/63/512/22050 block lengths). The negative is an extracted-routine reproduction, not a loaded original plugin crash. Avoid interpreting padding as permission to read out-of-range storage.

**Executed tests:** Debian GNU C++ 14.2.0, C++20 Release -O2 -Wall -Wextra -Werror -fno-fast-math -ffp-contract=off, 10,656/10,656 comparisons bit-identical against extracted reference (32,768 frames each; 3 rates × 6 block sizes × 4 signals, untouched defaults, four values per parameter, eight seeded joint settings). RePsycho includes the padded oracle above. Captured CSV retained. Full ASan/UBSan/float-cast-overflow run timed out at 120 seconds after MultiBand's 4392 rows completed; do not claim a full matrix sanitizer pass. Smaller sanitizer matrix (4096 frames, 63/512 blocks; all rates, signals and control cases) completed 3552/3552 with exit 0. Targeted endpoint sanitizer test completed exit 0. Previous 18 kernels and 39,654 comparisons are historical recorded results, not rerun in this continuation. Now 22 FX research kernels; 50,310 cumulative regular/long-tail comparisons documented, including padded RePsycho. 13 FX remain. No VST3 or GitHub Actions build.

**Open:** reference peaks MultiBand 7.56877 FS, Detune 8.86847 FS, Ambience 5.07953 FS, RePsycho .787928 FS. Gain safety, real input material, exact original binary, arbitrary partition invariance, live parameter and state/recall behavior (including Detune buffer-size changes), automation and native realtime qualification not established. No limiter added. No audition/release for unexplained gain or unsafe conditions. Ambience still performs bounded internal buffer clearing on size change; real callback deadlines unverified. Do not equate exact fixed-partition arithmetic with completed production DSP.

Reproduce from this directory:

```sh
python3 generate_batch5.py
g++ -std=c++20 -O2 -Wall -Wextra -Werror -fno-fast-math -ffp-contract=off compare_batch5.cpp -o compare_batch5
./compare_batch5
FLAGS="-std=c++20 -O1 -g -fsanitize=address,undefined,float-cast-overflow -fno-omit-frame-pointer -ffp-contract=off -fno-fast-math -no-pie"
sed -e 's/constexpr size_t n=32768;/constexpr size_t n=4096;/' -e 's/{1,16,63,128,512,8192}/{63,512}/' compare_batch5.cpp > compare_batch5_short.cpp
g++ $FLAGS compare_batch5_short.cpp -o compare_batch5_short
./compare_batch5_short
g++ $FLAGS boundary.cpp -o boundary
./boundary
```

Detecting negative (local temporary files only): in Batch5DSP.hpp replace `float buffer[22050]{},buffer2[22050]{};` with `float* buffer=new float[22050]{};float* buffer2=new float[22050]{};~RePsycho(){delete[] buffer;delete[] buffer2;}` and `of2 = (of1 < size - 1) ? of1 + 1 : of1;` with `of2 = of1 + 1;`. Write UnsafeBoundary.hpp; change the include in a temporary copy of boundary.cpp, compile with the sanitizer flags above and require nonzero exit with ASan heap-buffer-overflow. Never ship this mutant.

No changes to EMU, main, other branches or shipping binaries.
