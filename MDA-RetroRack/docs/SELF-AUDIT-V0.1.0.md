# MDA RetroRack V0.1.0 development self-audit

**PARTIAL / NOT VERIFIED. NO-GO for the final Studio Pro musical test.**

Development started at `55213dd94fca0315a0ea3053bd96e32e63b1d738`.
Audited product source is `1195a8cee06bc85de845aadde19894217f168128` on
`develop/mda-v0.1.0`. Engineering reference
`85ca96de7ff5adb0a61928a62d27e51513107e5e`. JUCE and branding pins are
in CMake and the reading record. This is the implementer's self-challenge.
Only the MDA project and its separate Windows check are changed.

## Implementation and evidence inventory

| Contract | Production path and independent observation | Result and limits |
| --- | --- | --- |
| MDA inventory | `src/Catalog.hpp` → `RackKernel.hpp` → the 35 actual effect adapters. Explicit exclusion of instruments. `test_all_kernels`: 735 cases at 44.1/48/96 kHz with irregular sizes, silence, asymmetric stereo, defaults, extremes and repeated parameter switches. | **PASS** for finite PCM and adapter execution in this matrix. The compiled original comparison below covers the 30 SDK FX in one default-state fixture at each rate. Remaining original versions, full source-audit coverage of the inherited kernels, real programme material and listening **NOT RUN**. |
| Recently connected effects | `BeatBoxDSP.hpp`, `DynamicsDSP.hpp`, `SpecMeterDSP.hpp`, `LooplexAdapter.hpp`, `RezFilterDSP.hpp`. Independent DC levels, limit/record controls, inherited alternating RezFilter pole trajectory, exact transparent analyzer stereo, isolation and state recall. | Scoped **PASS**. New Dynamics negative-ratio law and RezFilter modulated realization differ from upstream. Full driven-stability and sonic approval **NOT VERIFIED**. |
| Finite but potentially excessive gain | The initial stress test measured Degrade up to 1426.52588 FS at 48 kHz. The equivalent-filter-state correction reduced the same fixture to 2.46474743 FS. Stationary Degrade and Combo paths use the original arithmetic. Prior sources fail the deliberately discriminating live-change tests. | **PASS** for the specific corrected faults. The final random/boundary fixture still measures up to 68.96222 FS in Combo and roughly 50 FS in Dynamics with maximum gain settings. These are measured values. Whether every extreme follows the intended original behavior remains **NOT VERIFIED**. No test listening was performed at those levels. |
| Configuration, insert order and fixed automation IDs | `Processor.cpp` graph publication and fixed slot parameter bank. Public VST3 host test uses separate Overdrive slots, changes lane controls, reorders and saves. Full stereo captures match each independent gain target. Saved state survives a fresh instance. | **PASS** for this public Linux sequence. An occupied automation bank remains reserved after deletion, so old automation cannot retarget a new module. Once all 32 are reserved a fresh project/preset is needed for a new bank. Full regrouped snapshots under concurrency **NOT VERIFIED**. |
| Public VST3 state | `PatchVst3.cmake` → `Processor::restore` with staged graph, CRC, verified count/IDs and checked stream write. Actual exported VST3 rejects a corrupted CRC and an unsupported effect identity while preserving current PCM and state. A 7-byte read accepts the valid stream. | **PASS** for these cases. The stock JUCE negative returns success for the same corrupt payload. Looplex/BeatBox recordings and VocInput's historical pitch seed are not serialized by the current host state, so full session recall is **FAIL**. |
| Sample-local automation | Stock JUCE collection still applies the last point before audio processing. A step at frame 59 in an exported Host Process changes frame zero. Actual left channel was 0.790569 from frame 0, expected 0.25 before frame 59. | **FAIL** on Linux VST3. Coherent slot IDs and block-level delivery **PASS** in the cases above. Full DAW automation requires offset/ramp handling and measured scheduling cost. |
| Editor | `Editor.cpp`: Carbon layout, scroll, named rotary controls, bypass, master mix, order controls, remove/add, preset file operations, corner scaling. Exact product-format Linux module passed 20 X11 attach/resize/remove cycles alongside verified stereo callbacks. The master asset SVG is in the locally staged bundle. | **PASS** for tested X11 lifecycle, resize dimensions and simultaneous audio. Each mouse/keyboard control, editor dialogs, independent DPI/sizing and recall in Studio Pro, and original unit/choice presentation across every effect **NOT RUN**. |
| Preset and event handling | Portable configured rack save/load. Looplex Record via effect parameter. No MIDI bus exposed in current stereo VST3. | Basic state file path implemented. Original full factory bank, captured audio, and legacy Looplex sustain/wheel/resync MIDI **NOT IMPLEMENTED / NOT VERIFIED**. |
| Realtime | Actual Linux VST3 lock interposer observed one mutex call inside Process, attributable to stock JUCE callback synchronization. Expensive effects still undergo inherited finiteness scans. | **FAIL** for the callback lock gate. Actual worst-case deadline profiles, audio-allocation trace and native ASIO **NOT RUN**. |
| Host diagnostics | Local Linux SDK Validator 47/47 and separate 125A Test Lab P22 inspected the exact exported module. VST3 reports one stereo input/output and no events, distinct component/controller CIDs and 450 parameters. | Scoped **PASS**. Windows validator/tester/test lab, actual host/ASIO and end-to-end listening **NOT RUN**. |

### Compiled original PCM comparison

Separately built Steinberg `v3.8.1_build_84` mda-vst3 source. The 30 FX
processor blobs were checked against the original inventory. Valid processor
state was saved and reloaded in the original after rate setup so its computed
coefficients use the requested rate. This matters for RingMod and Loudness.
A zero-frame control flush alone does not recalculate their coefficients.
A cold original control with no state refresh exhibits the old 44.1 kHz
coefficients at 48 and 96 kHz.

90 complete default-state stereo comparisons with 8,192 frames per case and
three sample rates. 31 are bit-identical and 51 are within absolute 1e-6.
Three exact results are silent TestTone stimuli, so those results cannot
establish fidelity. All 90 product state comparisons are exact. BeatBox,
Detune, Tracker, Ambience, Combo, Degrade, Leslie, MultiBand, RePsycho!,
RezFilter and Thru-Zero show material differences in this fixture. Among
these are deliberately adapted DSP, per-instance random streams and retained
VST2 variants where the compiled SDK effect has different processing.
The remaining per-effect cause inventory and full original fidelity gate
are open. Five FX originating from the VST2 set were exercised in the
portable matrix. Their separate original binaries were **NOT RUN**.

### Verified corrections and negative controls

- Public VST3 state error-code propagation. Exact stock JUCE returns 0 for a
  corrupted CRC, modified wrapper returns 1. Compare state and full PCM.
- Degrade DC after alternating post-filter coefficients across the target rates.
  Prior source loses DC gain. New source passes the required independent levels.
- Combo unit-gain state continuity at a cabinet change. At 44.1 kHz the prior
  normalized first stage changes from -0.326649 to -0.0242847 before a new input
  sample. New normalized stages remain continuous and stereo output is finite.
- SpecMeter signal-input failure control and stereo null checks. A silence
  oracle with audible data fails. Positive tests check both channels, expected
  initial RMS smoothing, spectral distribution and correlation.
- GUI/recall generation. A GUI edit must apply using its original generation
  token, including after a reentrant host callback. This is enforced at atomic
  write time. A full deterministic public GUI reentrancy matrix was not run.

### Windows evidence

The exact Windows x64 build ran on `windows-2022` in
[run 47242808550](https://github.com/challanger2000/125A-RetroRack/actions/runs/47242808550).
Its source is `f433fe616219e97d22019cc580ff24b37ee7b190` on the dedicated
verification branch. The source, tests and CMake are byte-identical to the
audited product commit. The Windows workflow completed successfully and
produced encrypted artifact `15792506102`. Previous run `47241818482` on
the earlier code was cancelled by workflow concurrency.

The configured Cloud rejects the artifact server
`productionresultssa1.blob.core.windows.net` with HTTP 403. Binary extraction
and actual Windows-module runtime probes remain **NOT RUN** until the
encrypted artifact is accessible. The previous local MinGW route failed
because pinned JUCE excludes MinGW, and the official Microsoft SDK redirect
for the Clang route is blocked by the Cloud network policy. No plaintext
Windows package, private branding resource or SDK asset was uploaded to
GitHub.

## Reproduction

```sh
cmake -S MDA-RetroRack -B build/mda-core -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/mda-core --parallel 3
ctest --test-dir build/mda-core --output-on-failure --timeout 120
```

For Linux only set `MDA_BUILD_PLUGIN=ON`, `MDA_LOCAL_HOST_FIXTURE=ON` and
supply both pinned dependencies to CMake. Compile `tests/vst3_host.cpp`
against the pinned JUCE's
`modules/juce_audio_processors_headless/format_types/VST3_SDK` include
directory with C++20, `-lX11 -ldl -pthread`. Pass the actual Linux
VST3 module path. Run standalone, then with `editor` on an X11 test display,
`reject`, and `offsets`. The last reproduces the open timing defect.
The `lock` mode needs the interposer in the evidence archive preloaded.
The Test Lab check is its P22 inspector linked against the local Linux SDK
host library for this scoped probe.

## Scoped timing comparison

Linux VST3 at 96 kHz, 500 recorded callbacks per case, CPU affinity fixed.
With 64 frames a four-module rack showed 0/500 elapsed overruns and 3.22 µs
p99. Twelve Delay modules showed 5/500 elapsed overruns (p99 644.40 µs).
The separate thread CPU timer showed 4/500 in the same profile, so scheduler
latency alone cannot explain all observed misses. With 512 frames there were
0/500 elapsed misses for twelve Delay modules (p99 1,715.50 µs versus
5,333.33 µs). These are unpaced API-call measurements. They do not exercise
ASIO scheduling or certify live deadlines.

Regression evidence, log files and root-cause notes are in the audit archive.
No FULL AUDIT or release approval is asserted.
