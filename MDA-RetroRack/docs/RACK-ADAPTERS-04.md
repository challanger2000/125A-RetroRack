# Rack adapters — SubSynth and Stereo

Research baseline 500851efb64d48d9317dff7d75c889f9be717317. Engineering main verified unchanged at 85ca96de7ff5adb0a61928a62d27e51513107e5e; continue the previously completed research-scope reading from RACK-ADAPTERS-03. Reused the existing local test environment and verified Git blob identities of the previous rack sources, Pilot.hpp, ExtraDSP.hpp, and all four previous tests. Batch3DSP.hpp reconstructed from pinned connector content and independently matched Git blob 935a610ec93711b69eeadb6da671afe0b1a186df. No changes to original routines. No full engineering audit or shipping coverage asserted.

Connect SubSynth (an audio-input effect, not an instrument) and Stereo to the same fixed variant. Retain all original parameter meanings/defaults, untouched constructor behavior, and configuration-only setter replay. Check recursive SubSynth histories and Stereo phase, buffer index and all delay storage for finiteness. Explicit parameter array bounds added alongside effect-specific bounds after GCC's strict array-bounds diagnostic on the existing invalid-index regression. No warning suppression. The larger inline Stereo storage increases every variant slot's memory; bounded full-buffer scan is research containment only, not a proven realtime design. Before integrating larger delays assess per-effect separately preallocated storage and avoid multiplying maximum kernel size across all slots; do not allocate in callback.

Actual GNU C++ 14.2.0 Debian Release and ASan/UBSan/float-cast-overflow executables ran with exit 0. 720 bit-pattern-exact direct-chain blocks, 720 recalled blocks, 30 invalid state probes followed by continuing PCM comparison, 30 fresh reset/restore comparisons. Matrix: three sample rates, five control scenes (untouched and all four SubSynth modes, Stereo modulation enabled on edited cases), both orders, 24 consecutive 512-frame blocks with input then silence and periodic hard bypass. Exercises Stereo ring wrap. Extreme finite input sum overflow in Stereo detects numerical fault, latches, then clears on reset. These comparisons use direct calls to the same pinned kernels, not independently loaded original binaries. Negative suppressing only Stereo parameter 3 in a temporary variant adapter aborts exit 134. All four previous rack test programs rebuilt and run in both modes with successful output (2160 original permutations, 40 reorder blocks, 48 recall, 84 rollback, 192+192 two-effect, 864+864 four-effect comparisons and other prior checks). No new original source-reference count claimed.

Reproduce from MDA-RetroRack (larger test-local stack objects; Linux):
```sh
ulimit -s 32768
FLAGS="-std=c++20 -Wall -Wextra -Werror -fno-fast-math -ffp-contract=off"
for s in pilot state extra extra4 batch3; do
  g++ $FLAGS -O2 tests/test_rack_$s.cpp -o test-$s && ./test-$s
  g++ $FLAGS -O1 -g -fsanitize=address,undefined,float-cast-overflow -fno-omit-frame-pointer -no-pie tests/test_rack_$s.cpp -o san-$s && ./san-$s
done
```
Negative: in a temporary copy replace the extra setter branch in RackKernel.hpp with `else if constexpr(std::is_same_v<T,Stereo>){if(index!=3)d.setParameter(int(index),val);}else d.setParameter(int(index),val);`; require failure.

12 of 35 effects connected; 23 remain. Dynamics and Splitter are not admitted yet: negative-ratio singularity and setter/resume state discrepancies respectively remain to investigate (known from prior research, not newly measured here). RezFilter remains BLOCKED; Looplex provisional. Prior large-gain concerns, arbitrary-partition equivalence, automation, native hosts, real-audio, GUI, realtime and release gates open. No Actions or EMU modification.
