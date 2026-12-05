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
| Host diagnostics | Local Linux SDK Validator 47/47 and separate 125A Test Lab P22 inspected the exact exported module. VST3 reports one stereo input/output and no events, distinct component/controller CIDs and 450 parameters. | Scoped **PASS**. Windows validator, Tester Worker and Test Lab also ran under Wine. Real DAW, ASIO and listening **NOT RUN**. |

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

The official artifact endpoint returned HTTP 403 inside the Cloud. The owner
supplied the encrypted artifact directly. Its SHA-256 matched the GitHub
artifact digest `2c14c9da4df0651aede8f449cac78394ea113a29013a8b2ed7ee612e24b0caae`.
The authenticated payload contains the MSVC x64 PE/VST3 with SHA-256
`c0df5019a3b87349636c4a85982758aebe84e0c509bc57fc1fc35133f8531076`.
The official 125A SVG was staged from its pinned repository and separately
verified. The exact privately staged bundle was tested under Wine. No plaintext
Windows module or private artwork was uploaded to GitHub.

| Win64 verification on Wine | Actual observation | Scope |
| --- | --- | --- |
| Steinberg Validator 3.8.1 | 47 passed, 0 failed | Structural and generic functional checks |
| 125A Test Lab P22 | One stereo input and output, no event buses | Format and class discovery |
| 125A Plugin Tester Worker 0.3.3 | 39 PASS, 0 WARNING, 0 FAIL | The reported automation check verifies accepted process calls. It misses the offset fault below. The independent editor probe is separate. |
| Public host state and render | 450 unique IDs, zero latency, isolated lane gain, CRC rejected and state/PCM preserved | Exact scoped ABI and PCM oracle |
| All 35 adapters | 105 single-effect cases at 44.1, 48 and 96 kHz. Six variable block sizes per case, finite stereo PCM and exact saved state | Win64 processing inventory. Original reference comparisons are a separate Linux experiment. |
| Concurrent instances and offline | Four simultaneous independent instances, 400 exact oracle-checked stereo blocks; two realtime and two offline | Gain and state isolation. Multi-editor and broad offline equivalence **NOT RUN**. |
| Editor lifecycle | 50 second timeout after `attached`, during host `UpdateWindow` before the first audio thread starts in the instrumented probe. Disabling Wine's `d2d1` caused module-load failure and invalidated that comparison. | **INCONCLUSIVE** for the Windows editor. Native Windows was **NOT RUN**. Linux X11 evidence remains scoped. |

The Windows CI workflow requires its portable regression step to pass for a
successful job. Its independent raw per-case CTest output was unavailable
through the Cloud. The locally witnessed 19/19 count is from Linux. Actual
native Windows DAW, ASIO and musical acceptance were **NOT RUN**.

## Release-blocking findings

| ID / severity | Affected path | Independent reproduction and observed consequence |
| --- | --- | --- |
| MDA-01 / High | Pinned JUCE `processParameterChanges`, `Processor.cpp:204–217` | `win_host_probe.py offsets` compares the same stereo input across a real offset-59 update and a reference pass split at that position. Frame zero is `0.790569425` vs `0.25` on the left, with maximum stereo error `1.08113885`. Both calls accept and save the same final values. Also reproduced in the Linux VST3. |
| MDA-02 / High | Pinned JUCE `processParameterChanges`, `Processor.cpp:360–379`, `PatchVst3.cmake:40–47` | `atomic-save` pauses the host at the second valid offset-zero queue. One saved alternating gain pair contains the new value of only the first queue. Real output starts at `[0.25, -0.5]` while the reopened snapshot produces `[0.7905694, -1.5811388]`. State CRC and VST3 return codes are valid. The state mutex excludes another control operation while the host writes parameters without it. |
| MDA-03 / High | `Processor.cpp:162–173,192–202` and JUCE lifecycle | `rates` obtains success from setup, activation and audio processing at 32 and 192 kHz. The configured gain silently passes through dry. The same input and state yield the correct wet result at 44.1 and 96 kHz. Unsupported setup must be reported to the host. |
| MDA-04 / High | `LooplexAdapter.hpp:31–37`, `Processor.cpp:176–189,360–379,408–428` | `looplex-recall` records 128 stereo frames and verifies their playback. The full reopened and deactivate/reactivate buffers are silent although exact parameter state survives. First frame changes from `[0.1249695, -0.2499695]` to `[0, 0]`. BeatBox recordings and VocInput pitch seed are separately absent from the format by source inspection. |
| MDA-05 / High | Pinned JUCE `processAudio`, `Processor.cpp:219–233` | Actual callback lock observed on Linux. With twelve Delay modules, 64 samples and 96 kHz, 5/500 wall-clock and 4/500 thread-CPU intervals exceed the 666.7 microsecond budget. Low-load and 512-sample controls meet their observed budgets. No native ASIO conclusion. |
| MDA-06 / High | Inherited and adapted effect paths, `src/Catalog.hpp`, `src/RackKernel.hpp` | Full original fidelity remains unqualified. The separate compiled reference yields measurable deviations in 39/90 fixtures above absolute 1e-6. Five VST2-origin reference plug-ins remain unexecuted. Some differences have documented causes and some need characterization. |

Additional open qualification includes GUI visual and hit-target checks, original
units and discrete text choices, the complete original preset inventory, legacy
Looplex MIDI, and VST3 handling across application restart and live host settings.
This version supports at most 32 retained automation banks per project including
deleted banks. The count preserves lane identity, with a documented editing limit.

## Test quality and coverage limits

The portable Looplex test verifies live playback and clear, so it never exercises
host save/reopen or `setActive` recovery. The Windows generic Worker accepts the
same processor that fails the two-queue recall and offset PCM oracles. Finite
PCM checks do not detect high sustained gain, incorrect wet/dry output,
transitions at the wrong sample, or silence where the stimulus expected sound.
The original reference matrix and the Win64 inventory are separate. Three of
its exact TestTone comparisons do not produce sound. The executed sanitizer
cases and negative controls protect specific paths without proving complete
source, lifetime, or allocation coverage. A second independent reviewer and the
full release contract matrix have not been completed. Closure is
**PARTIAL / NOT VERIFIED** across source and functional coverage.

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
The Win64 evidence archive includes `win_host_probe.py` and
`factory-defaults.json`. Set `MDA_BUNDLE` to the exact `.vst3` directory and
`MDA_DEFAULTS` to that JSON in a Windows process. Run Win64 Python with modes
`abi`, `offsets`, `atomic-save`, `rates`, `looplex-recall`, `multi-instance`
and `44100`, `48000`, `96000`. The four stated functional failures exit 1.
The evidence directory contains raw output and complete callback/PCM oracles.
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


## Current self-challenge continuation — 2026-12-05

Audit target `ab70b763ee004d2a0bb74088fb0eeacfc848fb92`; supersedes only the scoped observations below, not the historical record. Engineering START-HERE and QA/AUDIT-COMPLETENESS-CONTRACT re-read. Inventory at pinned tree: 41 src C++/CMake files (includes research-only RackPilot, helper tests), 70 test_*.cpp plus public host fixture, ten Original*.hpp reference extracts. Transitive research/portable-pilot DSP headers, pinned JUCE/VST3 and branding remain in scope. No complete source-coverage assertion. Actual previous Windows run 47474821308 (2f3fa19): 70 portable groups, 18 native modes, 105 active effect/rate cases, 7491960 compared words, 10 HWND cycles/1237 callbacks. Current ab70b76 build not yet completed. No owner-approved release.

| Contract | Current observed evidence | Status / next gap |
|---|---|---|
| All 35 effect routes | Catalog and RackKernel, 105 active effect/rate public scenarios | Scoped PASS on previous commit; independent original fidelity remains NOT VERIFIED |
| Original DSP comparison | Old 90 compiled SDK cases plus targeted original-routine tests; new 34-effect current RackKernel diagnostic | NOT RUN for current probe; 5 VST2-origin binary references and Looplex original comparison remain open |
| Sample-local automation / state | Public offsets, ramps, publication, recall-order and invalid stream modes | Scoped PASS previous candidate; negative-control efficacy and every lane not complete |
| Master/trim | 39 master transitions, 30 trim cases, offset/flush and recorded/seeded state compatibility | Scoped PASS previous candidate; GUI actual text and interaction not verified |
| Module bypass and lifecycle | Source-derived activation leak, corrected at ab70b76; new 40-case public mode | Current native check pending, original defect negative not executed |
| Offline rendering | Current ab70b76 extends 105 scenes to independently instantiated offline host | NOT RUN at time of review |
| GUI | Full Editor.cpp read; native lifecycle/resizing while rendering passed earlier | Actual clicks, text editing, drag, scroll, file dialogs, visual appearance, multi-editor NOT VERIFIED |
| Realtime / resource failure | Wrapper explicitly takes getCallbackLock() in queued path; prior run 83/43000 deadline misses; Processor::prepareToPlay void swallows allocation failure | Realtime gate not met; failure propagation, allocator tracing and contention evidence remain open |
| Output safety | Original cascade measurements, neutral trim and warning | High finite peaks intentional original-law diagnostic, no enforced ceiling or hardware listening safety claim |
| Release | Newest exact module validator, Tester, branding package, JUCE distribution terms, DAW/ASIO and independent reviewer absent | NOT RUN / NOT VERIFIED; NO-GO |

Source coverage remains PARTIAL. The 41-file inventory is not a reading receipt. No new release or audible-output approval. Diagnostic source and CMake are a preparation step only; no new native run requested while current run is active.

### Subsequent native evidence

Native run 47476617290 at ab70b763ee004d2a0bb74088fb0eeacfc848fb92 completed successfully, job 145537472389, module 1ac8526321404f4a7ccfb9929732d1b5226e1577e8ccb0c860e62b75e51f1690. 70/70 portable, 19/19 public modes, 105/105 realtime/offline equality with 9989280 compared words, 40/40 module bypass lifecycle cases, 10 native GUI cycles/1179 concurrent callbacks. 82/43000 deadline misses (12 active TalkBox only at 96k/64 or 128). Actual native ASIO remains NOT RUN. The intervening commit 5d740e3 adds only an audit diagnostic, its CMake target and documentation; no product code change. Scoped native workflow extended to execute that diagnostic alongside the existing reference checks, avoiding another full JUCE compile. No assertion of original sonic equivalence, complete audit or release readiness.


### Original routine evidence

Run 47477479415 (job 145540275499, 5c1045e1) executed 204 current RackKernel/VST2 extracted-original cases: 186 bit-identical (including three silent TestTone defaults), 12 Dynamics/BeatBox cases with max absolute error 1.1920929e-7 FS, six RezFilter cases max absolute error 0.00295107812 FS / worst relative RMS 0.00138309504 (deliberate lattice stability change). All 204 completed without numerical faults. 31/34 effects exact in all six sampled scenes; this is not exhaustive fidelity. Dynamics negative-ratio modification is not covered by these ordinary compression scenes; its independent law tests remain distinct. The original source Looplex blob was inspected, including actual processing, initialization, controls and idle/MIDI paths. New scoped 18-case original-routine diagnostic uses the exact replacing body except an isolated MSVC-compatible RNG, no legacy event/timer wrapper. Independently compares monitor PCM, recorded 16-bit words and playback including deliberate first-frame restart correction. New diagnostic NOT RUN at commit. Original MIDI/legacy timer behavior excluded, as documented; no product changes. No full audit or release approval.

### Final original-routine comparison and activation finding

Run 47477738473 (job 145541097444, commit 4912274) completed the original-routine diagnostic for all 35 effects. 204 RackKernel cases plus 18 Looplex scenes, 147456 exact monitoring words, 294876 compared playback words, 597 differing recorded words, max 1 LSB, maximum playback error 3.05175781e-5 FS. Original first unwritten-frame gap corrected (max 0.189971924 FS); the initial frame difference is intentional, not numerical equivalence. Prior 34-effect results reproduced; extracted-reference comparison is scoped, not full original binary/parameter/automation fidelity. No DSP changes here.

Activation audit: the pinned JUCE setActive uses a scope guard that unconditionally publishes the requested active flag and returns success after void prepareToPlay. Processor explicitly catches preparation failures and leaves prepared=false; the prior wrapper cannot convey them. Candidate checks readyForAudio after prepare, catches bad_alloc in the wrapper activation path, keeps active=false on failure, rejects inactive nonempty audio before remapping/queue publication, retains inactive zero-sample flush, and rejects negative setup block sizes and undefined mode values. Added actual public VST3 18 rejection, six inactive flush and six valid wet render cases. New native tests NOT RUN at commit. Allocation failure propagation is source-derived and remains NOT RUN with actual allocator failure; no test-only fault injection in distributable binary. Stock callback locks and native ASIO still open.

### Independent external QA preparation

Independent qualification preparation, current candidate 63abd6c: native run 47478144020 (job 145542395716) is still compiling; do not cancel. Verified Tester candidate 0.3.3 at 76cc9a941372345580c33de6785bb944184fec32, own successful native workflow 44775406400, SDK v3.8.1_build_84 exact 3cdf9ca5d1f5b1b21e0a86832aa4abe55607bd96. Inspected actual CMake, report identity paths, launcher/validator wrapper and production workflow fixture checks. Added tests/run_independent_qa.ps1 for exact supplied bundle: fresh Tester build, source and SDK pins, native guard/timing/validator selftests, independent GoodControl and BadNaN controls, full production Tester launcher, actual validator counts and complete report logs, module hash before/after. Warning/inconclusive is not PASS. Script NOT RUN (current container has no pwsh; existing Windows run not interrupted). No plugin arithmetic, resource or interface changes. Independent verification is still NOT RUN on the current exact binary; native ASIO, complete source coverage and owner release decision remain open.

### Activation result and independent qualification execution

Native run 47478144020 at 63abd6c5a9e14d1617249a4e5ebb4d6b9bfb7a00, job 145542395716, module SHA256 536476a039e42a6196c2b84893b482aa8e84aeeead982218ab61d37dbabf7dfd: 70/70 portable, 20/20 public modes, 105/105 offline/realtime cases, 9989280 compared words, 10 editor cycles/1167 callbacks. ACTIVATION_GUARD 18 rejected operations, six inactive flushes, six correct wet audio cases. Allocation failure injection NOT RUN. Timing 58/43000 deadline misses, ASIO NOT RUN. No artifact was retained in that run, so a new consolidated native build is necessary for independent QA on the exact same module. Integrate the pinned independent Tester/Validator script directly into mda-native.yml after the existing gates; no additional public binary artifact or distribution. Fix PowerShell function stdout contamination (native diagnostic output to host, return structured result only); explicit handling of expected nonzero native exit codes. New integrated execution NOT RUN at commit. No product DSP or source changes. Full audit and release remain open.

### Output trim GUI input correction

GUI review: Output Trim text conversion previously treated unparseable strings as zero dB (JUCE getDoubleValue returns zero), unexpectedly restoring unity from a muted/attenuated state. Replace it with a strict complete-string parser, accept decimal comma/point, optional dB suffix and Mute; reject malformed/nonfinite/out-of-range input and preserve the current slider value. Actual standalone GCC Release and ASan/UBSan tests passed 1000 gain cases, 801 dB text round trips, 11 valid syntax cases, 20 invalid cases. Locally tested expected blobs c70074063eccaf62720cf7dbe0e586b113901028 and cd71f63b424ddd47112b422e4247a515f470c539. Actual GUI integration and Windows regression NOT RUN. Running independent QA 47479117766 at previous candidate 7810279 is not cancelled; only these targeted product/test files changed, no workflow trigger. Its evidence will need to be scoped to that candidate, not claimed for this GUI correction. Also observed by source review: the existing finite 32-slot reservation policy intentionally prevents bank reuse; capacity can be exhausted by sequential deletions even with fewer than 32 active rows. This remains a documented usability limitation, not silently changed at the cost of misrouted host automation. Native actual text editing, user interactions, all fault paths and FULL AUDIT remain open.

### Independent QA findings and callback guard correction

Independent Windows run 47479117766 at 7810279171929f8106653639a8c4b661f57a653c, job 145545567150, module 71f01e2dc4d8a7670d87b4e4e9ab83fcf828c995a0ada4e20d749e87adad443f: independent GoodControl and BadNaN controls passed, Steinberg 47/47, 125A Tester 42 PASS / 4 WARNING / 0 FAIL. Three warnings arise from intentionally unsupported 192k setup: 40/50 setup combinations, 15 actual profiles plus five rejected, no processing failures. Validator also records unsupported 32k/192k. Do not silently expand supported rates or relabel independent WARNING as PASS. Remaining warning: 32 EnterCriticalSection attempts in 32-bit process, 0 observed imported heap calls. Actual pinned JUCE wrapper uses blocking callbackLock both normal and automated processing, plus FL-specific lifecycle mutex at process entry. Preserve suspension exclusion with JUCE ScopedTryLock at entry before touching context, queue or buffers; on contention return failure with no accepted automation/audio, remove inner redundant blocking locks, release before outgoing host notifications. FL process guard uses try-lock while lifecycle/control paths retain blocking behavior. Exact CMake transformations checked against actual upstream (17 unique replacements), no remaining inner blocking callback-lock statement. Added six native competing-callback cases at three rates, ordinary and queued contender, owner paused in actual public queue, verify early rejection, unchanged buffers/state, owner and subsequent wet PCM. Native execution, direct FL-host contention and actual suspension contention NOT RUN. The normal host must serialize callbacks; this test deliberately violates that contract to check bounded failure. The previous timing diagnostic had 117/43000 deadline misses; ASIO NOT RUN. GUI text correction from b5b4b59 included in next build. No DSP or sample-rate expansion. QA WARNING remains open; full audit not complete.


## Formal self-audit restart — 2026-12-05

Owner instructed self-audit, correction and subsequent independent Codex audit BEFORE the formal Studio Pro musical test. Owner may voluntarily try the private build in parallel; that is not approval. Retain all 35 effects. Extreme twelve-live-TalkBox timing stress is a documented capacity limit; do not treat that single scenario as a reason to remove TalkBox. No product modifications during inventory and findings collection.

Scope: challanger2000/125A-RetroRack, develop/mda-v0.1.0, exact fa011878ebdd5decd87098905adec6d637c6a7e7, tree 745321160bf60af7c4a380afc2718a2a6edd934f. No released MDA baseline. Engineering 3ddf6bda8e480c885a75ff7604405646dcbac69f. START-HERE blob 91a0e14dd24ff72874bbedf58962e0e8c14c444e and Audit Completion Contract blob 1bb7508e1fd482503d0c1198f2a8e38f40e0a88f read in full; prior unchanged mandatory reading ledger retained. Tree has 367 MDA files including 41 src C++/CMake files, one src README, and 85 tests-directory cpp/hpp/ps1/py files (not 85 test groups). Includes actual transitive research DSP, build/workflow, resource/packaging and test code; nonexecuted research and historical evidence separately identify in coverage ledger. Independent Codex review NOT RUN.

### Exact native test evidence

Run 47530559377 / job 145706549065: product fa01187, module SHA256 6ec9ecd4b91b428b6fcfcccf8afa32f4fde09500f34c1263c819bdde3e3a2a17. 70/70 regressions, 21/21 public host modes, 105/105 active-effect realtime/offline cases with 9,989,280 compared words, six callback exclusion cases, 47/47 Validator, Tester 43 PASS/3 WARNING/0 FAIL. Same three unsupported 192k warnings. All private packaging stages passed; strict release gate intentionally failed; artifact 15937591336. 42/43000 unpaced callback deadline misses; ASIO NOT RUN. Private package supplied to owner, no release authorization.

### Source coverage checkpoint and new findings

Complete Processor.hpp (359c029fb660d731c0fc865e98d5790426619170), Processor.cpp (0770a173bd55a12b54580d2a6534f51750e1e14a, lines 1–230, 231–490, 491–795), RackKernel.hpp (cd261f2406e4f72abe01e3a2425e5eceac7ce639), Catalog.hpp (bfb0c79126267e4708b6a647079e7eec0e921db1), ParameterBank.hpp (c04f622947e944e65d466e2aee7925f7d2ec652b), ProjectRecallOrder.hpp (745e30aea2bbbd1b4f3f69787a550ad67c2a0df2), OutputTrim.hpp (c70074063eccaf62720cf7dbe0e586b113901028), test_output_trim.cpp (cd71f63b424ddd47112b422e4247a515f470c539), test_all_kernels.cpp (2a2fb3dc17da89d928ac488307c92d889cbf7c87) inspected. Editor.cpp (5ff49b9b785ceffb51a6c43249bd0b79fa0ed019, 340 lines) previously fully inspected unchanged, reopened all Control/Row/Editor relevant passages. Pilot.hpp defaults/count reopened (a07ea1530f36b9c47729ec46e8692398e7a8e4e8); MultiBand setter inspected in Batch5DSP and reference, not full file. No complete source assertion. Pinned JUCE Slider.cpp setValue/constrainedValue/textChanged/getValueFromText and NormalisableRange snapToLegalValue (a076cf99220ab17ffb54d50d22152a371266844e), String getDoubleValue and CharacterFunctions readDoubleValue inspected.

| ID | Requirement and evidence | Status |
|---|---|---|
| A-MDA-01 / Medium | Exact Ctrl+left reset. Editor Control::mouseDown calls setValue(defaultValue*100, synchronous notification) with range interval .1; JUCE snaps before comparing to old slider value; onValueChange sends float(getValue()*.01) to Processor::editParameter. Executed independent source-derived numerical inventory over all 211 labelled effect controls and 35 original catalog entries: 209 default values survive rounding exactly, RingMod Freq .0625 becomes .06300000101327896 and Vocoder Mid Freq .666700005531311 becomes .6669999957084656. Also if a nondefault host value already rounds to the same slider position, JUCE sends no notification and Ctrl-reset is a no-op. Example .0626 and .0625 both snap to 6.3; must reset actual stored value independent of displayed quantization. Existing test_all_kernels writes DSP directly, native-editor checks lifecycle/size not physical controls. | Confirmed source/arithmetical defect; actual native click counterprobe NOT RUN. |
| A-MDA-02 / Medium | Invalid text must not silently change a parameter. Editor ordinary Control uses stock Slider::getValueFromText; only trim overrides. Pinned JUCE takes initial numeric section and getDoubleValue returns 0 when no digits; 'foo' entered on a nonzero knob produces 0, '25xyz' produces 25 rather than rejecting. textChanged sends a real synchronous change, onValueChange passes normalized result to Processor. Host Parameter::getValueForText separately accepts malformed multiple decimal points (allowed characters but partial numeric parse), and unrecognized toggle text maps to Off. Prior trim unit test checks strict trim parser alone; generic tester parameter string roundtrips do not establish malformed ordinary GUI text rollback. | Confirmed source-derived input-validation defect; actual native text event and audio/state counterprobe NOT RUN. |
| Catalog coverage | Executed source-derived mapping of each of the 35 catalog entries to Pilot/RackKernel count: all match; 211 visible effect parameter labels (including 13 MultiBand controls), no missing numeric lane in this inventory. | Scoped PASS for source label counts only; original semantic units/discrete selections and actual GUI routes NOT VERIFIED. |
| Retained slot capacity | Processor::remove leaves reserved bank set; Processor::add rejects once all 32 banks reserved even if current rack empty; save/restore persists reservations. Intentional prior design to avoid old DAW automation targeting a new effect; practical usability limit. | Documented limitation, not silently reclassified as passed unlimited add/remove. Review actual requirement and alternatives after audit. |

For correction phase: require exact default reset from off-grid stored value including same-display case, single host gesture, unchanged stale epoch behavior, audio/recall verification and negative control of old path. Require strict whole-string percent/boolean text semantics with current value preserved on malformed input; actual native ordinary knob and controller text path, trim unaffected. Do not repair piecemeal until audit scope complete. Regressions proposed, not executed. Further complete audit: full GUI/control chain (including file operations, meter, multiple editors, scaling), remaining source and transitive routines, automation and host wrapper, serialization/recording, failure paths and test assertions, CI/package, dependency/licensing, independent musical evidence. Continue at next unread source rather than restart. **PARTIAL / NOT VERIFIED. NO-GO for formal release/DAW acceptance; no FULL AUDIT claim.**


### Formal self-audit checkpoint — executed test-oracle challenge

Reconciled documentation-only continuation 78c7d401e6bfc7162f210c87f2e1e44d07bbb281 against pinned product fa011878ebdd5decd87098905adec6d637c6a7e7. No product source changed. Locally reopened actual delivered ZIP 125A-MDA-RetroRack-v0.1.0-Praxistest-Win64.zip (1,853,581 bytes): ZIP CRC check returned no bad entry, extracted module SHA256 6ec9ecd4b91b428b6fcfcccf8afa32f4fde09500f34c1263c819bdde3e3a2a17 matches native log. Bundle includes moduleinfo.json and notices, but no authoritative logo. No new native binary execution.

Additional complete inspection at product pin: CMakeLists.txt (69853d6e53442ddd58be7477c4a289e664958e4b), OutputPeak.hpp, VocInputSeed.hpp, HostParameterGroup.hpp, ProjectStream.hpp, AutomationBlock.hpp, AutomationCurve.hpp, AutomationRender.hpp, AutomationStages.hpp, LooplexAdapter.hpp, ProjectCaptureMailbox.hpp, BeatBoxCapture.hpp, BeatBoxDSP.hpp; test_output_peak.cpp, test_project_recall_order.cpp, test_automation_stages.cpp, test_parameter_bank.cpp. Public vst3_host.cpp scoped nativeEditorTest, allEffectsTest and callbackTimingTest passages only; rest NOT READ for this formal audit. An attempted broader assertion inventory exceeded the tool call limit; no completed inventory is claimed.

**Q-MDA-01 / High test-system finding — all-kernel finite-output oracle accepts a DSP that writes no output. Executed distinguishing negative.**

Actual exact test_all_kernels.cpp Git blob 2a2fb3dc17da89d928ac488307c92d889cbf7c87 recreated locally and hash verified. Test zero-initializes output arrays once per case and never poisons them before calls. It checks return and finiteness only. Local GCC C++20 -O2 -DNDEBUG compiled this unmodified test against a deliberately test-only stand-in Catalog/RackKernel with 35 entries; prepare/set/finite/process all report success, process writes neither output channel. This isolates the test oracle, not the actual product DSP. Output TOTAL failures=0 of 735, exit 0. A test-only copy that fills both active spans with quiet NaN before each call and a positive stand-in that copies both input channels passes all 735 (exit 0). The same poison copy with no-write stand-in correctly fails all 735 (exit 1). Re-executed positive followed by both negatives, exit 0/0/1. This proves an assertion gap, not 735 failures in the production plugin. Existing public allEffectsTest poisons host buffers and requires nonzero active PCM, so it has stronger external coverage, but product internal scratch is separate and no full independent per-effect oracle follows from nonzero+repeatability alone. The real corrected portable matrix with all production DSP and partial-write negatives still NOT RUN. Add detecting regression after audit, not a production patch here.

A-MDA-01 separately cross-checked in a local GCC Release source-derived numerical counterprobe: .6667f = 0x1.5559b4p-1, delivered 0x1.558106p-1 (.667f); .6668f = 0x1.5566dp-1 snaps to the same 66.7%; .5f control remains exact. Exit 0. Not a running JUCE GUI test.

Open hypothesis, not a confirmed defect: preset GUI asynchronous completion checks expected epoch before file loading (Editor.cpp:212–224), then loadPreset reserves a new recall ticket only after disk read. Host recall during read may invalidate the old GUI intent; assess actual ordering contract and controlled interleaving before claiming a fault.

**Current new findings: two product source defects and one executed test-oracle defect.** Full source/test coverage, native physical control tests, real DAW/ASIO, allocation failure, full original fidelity and independent review remain NOT VERIFIED. No source fixes, no native build trigger, no FULL AUDIT claim.


### Formal self-audit checkpoint 02 — 2026-12-05

Product pin remains fa011878ebdd5decd87098905adec6d637c6a7e7; documentation-only head b567e5562bf2470bc29917588d589d3b23cc11ce. Engineering remains 3ddf6bda8e480c885a75ff7604405646dcbac69f. START-HERE read in full, existing mandatory reading ledger retained; audit contract from preceding checkpoint unchanged. Guardrails 3386–3398 reopened, especially the explicit latest-invocation recall ordering rule. No product edits or new paid build.

**Direct source reading milestone:** all 41 of 41 pinned MDA-RetroRack/src C++/CMake files have now been inspected across the formal audit checkpoints (Editor complete unchanged prior blob plus reopened control paths). Inventory matched against the immutable product tree, not inferred from test counts. This is a direct src-directory milestone ONLY; complete transitive dependency, fixture, test implementation, packaging and end-to-end coverage remains outstanding.

Additional complete inspection this checkpoint: PatchVst3.cmake (74ba6149c4b0ae3ba39df876e33ed7669d665a44), ProjectPcmRecords.hpp, ProjectLoopState.hpp, RecordedPcmWire.hpp, RecordedPcmRate.hpp, BeatBoxKitWire.hpp, BeatBoxKitRate.hpp, RackStereoDSP.hpp, RackDelayDSP.hpp, RackDubDelayDSP.hpp, RackThruZeroDSP.hpp, RackRePsychoDSP.hpp, RackAmbienceDSP.hpp, RackDetuneCheckedDSP.hpp, RackCheckedBuffers.hpp (087bea41c0c8a8bb5c0adecd829a78a407f05e0f), ParameterWriteActivity.hpp, CallbackTiming.hpp, DynamicsDSP.hpp, SpecMeterDSP.hpp, RezFilterDSP.hpp, RackPilot.hpp (research rack, not the public VST3 implementation). Transitive LooplexDSP.hpp (a9be8d7362fc0add0c6b941b51d9f58f6f153ec0), LooplexSnapshotDSP.hpp (411cb84ed56868e9a05289f9105e9233f7196acf), PcmSnapshot.hpp (eedb3b268ba4d891464099faecc0ff498cd729ad), PcmStorageBudget.hpp, RezFilterLattice.hpp inspected completely; REZFILTER-INTEGRATION.md read. Trigger envelope computed but not used in cutoff is explicitly documented as the original algorithm, not automatically classified as a new defect.

Additional complete test source inspection: test_looplex_restart.cpp, test_beatbox_restart.cpp, test_pcm_storage_budget.cpp, test_automation_final_values.cpp, test_project_idle_capture.cpp, test_project_capture_mailbox.cpp, test_project_stream.cpp, test_parameter_prepublication.cpp, test_automation_projection.cpp, probe_original_rack.cpp. Public vst3_host.cpp scoped lines 120–330, 700–745, 825–880, 1275–1350 plus previous recorded excerpts. Pinned JUCE VST3 wrapper blob 40d8a747328b09dfea5b032de27774c0a5f5af2a lines 940–1005, 1180–1240, 1440–1510, 2510–2735, 3440–3665 inspected; SDK ProcessData constructor and setProcessing declaration/contract inspected. Remaining upstream code not claimed read.

#### A-MDA-03 / High — stopped controller edits can be accepted without reaching the processor after playback

Confirmed source-path inconsistency with existing stopped-controller delivery requirement; actual native reproduction remains NOT RUN. The pinned wrapper assigns vst3IsPlaying from processContext.kPlaying, or false for missing context (upstream lines 3569–3582). Neither setProcessing(false) (3470–3477) nor setActive(false) (2680ff) clears it. MDA PatchVst3.cmake direct setParamNormalized invokes Processor::editParameter only when !vst3IsPlaying; the stock Param::setNormalized processor update is explicitly disabled for MDA. Therefore last real playing callback -> stop (optionally deactivate) -> no intervening process callback -> direct controller edit can update cache and return success while leaving the DSP bank unchanged. On next activation the old bank is read. An actual host supplying an additional parameter queue or nonplaying callback may avoid this issue, so real Studio Pro prevalence is unknown. This is an MDA contract failure for the supported stopped direct-write path, not a blanket claim that VST3 hosts are required to use controller-only updates.

Existing tests masterRecallTest, moduleBypassLifecycleTest and automation-publication/endpoints call Host::run, which leaves processContext null; the SDK constructor initializes it null. These tests therefore clear playing on every process call and do not exercise the offending transition. AllEffectsTest and callbackTimingTest supply kPlaying but do not perform a stopped controller edit after that callback. This explains why existing PASS does not cover the issue.

Executed local reduced source-derived C++ model, stopped_context.cpp Git blob 1358e9e659649122fa215d8f02550a13ae272e5d, GCC Release -O2 -DNDEBUG and ASan/UBSan -O1 -g, both exit 0. Across four target values, stop-only or stop/deactivate, 25 repetitions: 200 accepted edits leave model processor value and independent stereo gain oracle unchanged; 600 controls pass (explicit flag clearing, existing missing-context fixture, continued-playing cache-only path). Model, not compiled JUCE or native product evidence. Actual reproduction should use real VST3 kPlaying ProcessData, stop, both active and deactivated edits, saved exact parameter value and first wet stereo PCM on restart; include ordinary playback automation and null-context positive controls. No fix applied yet.

#### A-MDA-04 / Medium — preset dialog's older load may overwrite a later host recall

Confirmed ordering gap in source under specified interleaving; native GUI/host rendezvous NOT RUN. Editor.cpp 195–231 checks current epoch before path.getSize/loadFileAsData. Processor.hpp loadPreset then calls beginProjectRecall only AFTER the file has been read. If host recall B completes during A's file read, A takes a new ticket after B and can replace B. The already implemented host-stream path reserves ticket before host stream callbacks, but GUI entry does not preserve the same policy. If later host recall B fails, A also escapes supersession despite Order's explicit rule that newer failed calls still invalidate older in-flight requests. User's normal preset loading matters; frequency of overlapping host recall is not measured. Need atomically validate expected epoch and reserve ticket before reading selected file, carry ticket into actual commit, preserve valid ordinary sequential load and failure behavior. Do not treat dialog open/cancel as accepted load; define actual selection invocation boundary.

Executed local reduced model with exact production ProjectRecallOrder.hpp Git blob 745e30aea2bbbd1b4f3f69787a550ad67c2a0df2 verified via git hash-object. gui_recall_order.cpp Git blob ace9960f9d808799d680cb3b4b5e6cc5d4207c3f. Both GCC Release and ASan/UBSan exit 0: 200 late-ticket ordering violations in deterministic interleavings (successful and failed newer recall), 600 controls for earlier reservation and sequential loads. Graph payload in model is an integer; no native GUI, actual disk or audio test inferred. Existing test_project_recall_order exercises host transport-like nested read, not GUI file read followed by a newly reserved ticket. Actual packaged regression needs controllable file-read rendezvous, real later host recall, retained saved B state and independently distinguishable output; earlier/newer failed and sequential controls.

#### Other review conclusions and remaining limits

- Looplex/BeatBox Record remains at saved normalized value while transport is deliberately restarted without replaying Record edge. test_looplex_restart and test_beatbox_restart explicitly test this; do not classify as unintended recording loss merely from that design. Actual control presentation and usability remain open.
- StorageBudget accounts three snapshot backing arrays, including staged/retired instances, not total process memory. Looplex preallocates 200 seconds even at its default 10-second logical capacity: roughly 67.55 MiB at 44.1k, 73.53 MiB at 48k, 147.06 MiB at 96k per instance (array-size calculation, not measured process RSS). Shared provisional 2 GiB budget, not unlimited simultaneous effects/instances; existing native allocation-failure coverage remains open. No speculative optimization.
- Original-reference diagnostic is explicitly diagnostic only; it also starts output vectors at zero and Measurement::add returns on nonfinite reference before checking product validity. These limit diagnostic assurance; no second independent confirmed product failure claimed. The previously established Q-MDA-01 no-write oracle finding remains open. Original fidelity is not certified by diagnostics' exit code.
- Four product source findings A-MDA-01..04 and one executed test-system finding Q-MDA-01 so far. Distinguish source-derived and reduced-model evidence from actual packaged VST3 reproduction; native counterprobes outstanding. Remaining transitive DSP source, test fixtures/assertions, exact wrapper dependencies and package/license controls, DAW/ASIO and independent Codex review still require work. No FULL AUDIT completion or release approval. No product changes.


### Formal self-audit checkpoint 03 — Limiter configuration-history counterprobe

Product pin fa011878ebdd5decd87098905adec6d637c6a7e7 remains unchanged; preceding documentation head 6507329a8b55f0744aba2f6fc3fcfbac18f13490. Engineering 3ddf6bda8e480c885a75ff7604405646dcbac69f unchanged; START-HERE read in full, prior mandatory ledger and audit contract retained. Continued transitive source inspection, complete pinned contents: Pilot.hpp a07ea1530f36b9c47729ec46e8692398e7a8e4e8, ExtraDSP.hpp 1b3f2f273b54f30558c8d41c8fa9dc8ee7a6a4c6, Batch3DSP.hpp 935a610ec93711b69eeadb6da671afe0b1a186df, Batch5DSP.hpp 2c9478d263fe7224ba7be08ed1b2b2703d272efb, Batch6DSP.hpp 5e76ef71a616d7466b428dec0815739e725642a5, OriginalReference.hpp d7dd201f3866ec4aa6bd663bc18efaba212de65e, OriginalBatch3.hpp efff15ee31452c87a27fd023bd2caa0c7134defc. test_rack_pilot.cpp complete; probe_original_rack.cpp relevant constructor/setter scenarios reopened, not a new complete read. No full transitive coverage claim.

**A-MDA-05 / Medium — Limiter identical default configuration produces different DSP coefficients after edits versus fresh recall. Executed exact production kernel counterprobe.**

Expected: fixed parameter state must define the same processing law on cold reopen and offline render, independent of previous UI edits; do not confuse this with ordinary dynamic detector history. OriginalReference.hpp Limiter constructor deliberately uses attack = pow(10,-0.01-2*Attack); setter uses pow(10,-2*Attack). The product Pilot.hpp retains both. RackKernel constructs the cold kernel and prepare() does not recalculate Limiter coefficients. Processor restore only invokes DSP setters for values differing from constructor defaults. If any parameter is changed and returned to its original default, the live DSP uses the setter law; the all-default state on fresh recall uses the constructor law. This is inherited original coefficient behavior, but the absence of configuration history in MDA rack recall is a reproducibility issue. Do not silently change the original DSP law until selecting a compatible policy.

Exact locally recreated production Pilot.hpp hash verified with git hash-object (a07ea1530f36b9c47729ec46e8692398e7a8e4e8; 6138 bytes). Probe source uploaded alongside this report, blob ba5b83b96790dab508a30fcaaf11d8bf5bacca0c. GCC C++20 Release -O2 -DNDEBUG -ffp-contract=off -fno-fast-math and ASan/UBSan -O1 -g -fno-omit-frame-pointer -no-pie both exit 0. Three sample rates, four input amplitudes .2/.4/.7/.95 FS, five edited-and-restored parameter lanes. No PCM processed before the comparison, both detector histories identical and complete parameter arrays equal. 60/60 pairs produce different stereo output; 30,630 of 30,720 compared words differ; max abs error .0125558376 FS. Attack coefficients .501187205 (setter) versus .489778817 (constructor). 60/60 controls where both kernels use setter law are exact. This is actual Pilot DSP execution, not packaged VST3 execution; user-visible audibility has not been evaluated. The diagnostic itself expects divergence (exit 0 means the failure was reproduced).

Existing test_rack_pilot.cpp applies identical setters to both actual and reference kernels, and its chain comparisons do not verify cold default recall after a live edit. Existing allEffectsTest compares two cold configurations; original-routine diagnostic applies same setter history to both sides, so neither discriminates this configuration-history path. Native regression: change and restore each lane while rendering silence (detector remains at unity), save state, compare wet PCM with independent fresh recalled instance on identical signal, and test activation and offline. Preserve original fresh default and changed-setting sound where compatible; decide explicitly whether to preserve the hidden setter mode or canonicalize it, with state migration and original-reference controls. No production fix yet.

Other inherited quirks reviewed without new product finding: Splitter resume computes pp and may reverse ll, whereas setters update ff/ll without recomputing pp (same original source); MultiBand low-band output uses tmp3 gain rather than tmp1 (original behavior, not an unexplained port difference); confirm semantic behavior before any alteration. These are not counted as new confirmed MDA defects.

**Cumulative five product findings, one confirmed test-system finding.** Native packaged reproduction for A-MDA-01..05 remains outstanding. Remaining transitive source, complete test assertion and fixture inventory, host/UI/resource/DAW coverage remain open. No new native workflow, no product modifications, no FULL AUDIT claim.


### Formal self-audit checkpoint 04 — Thru-Zero configuration history and historical regression scope

Product pin remains fa011878ebdd5decd87098905adec6d637c6a7e7, documentation head f226b87d75430653bb4bf55e4fe659463ca78e19. Engineering 3ddf6bda8e480c885a75ff7604405646dcbac69f unchanged; START-HERE read completely, prior mandatory ledger/contract retained. Complete transitive source inspection this checkpoint: Batch7DSP.hpp a796c6672a7f6fb167e2555109a26f25f4d6e499, Batch8DSP.hpp d98502ccbf53e9dfb4f2ba41ddffae9f694d6d70, TestToneDSP.hpp 2910bec040d08bff101888cad03c12fd7bf2171b, RackDitherDSP.hpp 1214f461f4761d3ece97d74b2cc540457b4bb588, RackDegradeDSP.hpp 3dc52603bce63b0120d715cd0dbb2b3badfb63f9, RackBatch4DSP.hpp 02974f2ed28153a50f8cf382de587d97f90eb5fe, RackExtraDSP.hpp 3e1ec7e0ba636a79aa77e69b922921755da25d74 and RackDetuneDSP.hpp 7aec58cca54a8448146910fe2d49f91948747796 (last two are historical; distinguish active dependencies). Reopened complete RackCheckedBuffers.hpp, RackThruZeroDSP.hpp and RackPilot.hpp. Additional complete test reading: test_rack_batch3/5/6/7/8.cpp, test_rack_delay.cpp, test_rack_dub.cpp, test_rack_extra.cpp, test_rack_extra4.cpp, test_rack_splitter.cpp, test_rack_state.cpp. Active production DSP source coverage advanced; upstream originals and other tests still outstanding. Attempted bulk assertion inventory again exceeded connector call limit; no full assertion inventory claim.

**A-MDA-06 / Medium — Thru-Zero default feedback changes after editing and returning to identical configuration. Actual checked DSP counterprobe.**

The inherited ThruZero constructor calls resume() (feedback = 1.9 * .30 - .95), then explicitly sets fb=0. Any setter calls resume() and reinstates feedback = approximately -.38. Processor::restore and rebuildState skip setters for values equal to constructor defaults, so a touched all-default live configuration can lose this feedback law when recalled. As with A-MDA-05, distinguish original implementation quirk from rack's configuration recall guarantee. No product algorithm change without an explicit compatible recall policy.

Local production RackThruZeroDSP.hpp matched Git blob e2a7fc0946050d391b0940152ee7ce76441a005f byte for byte. Its complete inherited ThruZero struct was extracted verbatim from RackBatch4DSP.hpp (02974f2ed28153a50f8cf382de587d97f90eb5fe); local extracted header verified by generating identical Git blob eff485988fdc0ba113a769ba8a58da5a925fcd5b directly from pinned source. Unused Delay and DubDelay structs were excluded in local fixture. Probe blob afcf9e4e63cb5c5d7d0b580910a936574df300aa, retained in research/portable-pilot. Compile from MDA-RetroRack with -I. (source include relative to MDA root); GCC C++20 Release -O2 -DNDEBUG -ffp-contract=off -fno-fast-math and ASan/UBSan -O1 -g -fno-omit-frame-pointer -no-pie -ffp-contract=off both exited zero. At 44.1/48/96 kHz, .1/.3/.6 FS stereo stimuli, each of five controls changed then restored, no prior audio processing: 45/45 live-vs-cold comparisons differ. 368640 compared stereo words, 302130 unequal; maximum absolute sample error 0.168274701 FS. Feedback -0.379999995 vs 0. All 45 matched-setter controls produce exact PCM. No nonfinite samples or checked DSP faults. Audible relevance likely larger than Limiter coefficient difference but listening NOT RUN. Actual VST3 recall reproduction NOT RUN. Proposed native regression covers all five lanes, saved config, identical fresh detector/delay history, both changed-and-restored default and untouched controls, first wet audio and reactivation.

**Important test-coverage clarification for A-MDA-05/06:** historical test_rack_state.cpp explicitly tests the Limiter touched/untouched default distinction and the preservation of the edited bit in RackPilot.hpp (SlotState::edited). The prior checkpoint's statement about test_rack_pilot remains valid, but test_rack_state is stronger and demonstrates that this problem was already solved in the exclusive-owner research rack. The product Processor wire config does not serialize that edited bit; it has distinct recall, activation and fault handling. The eleven newly inspected test_rack_* sources all exercise RackPilot.hpp, not the public VST3 Processor. Their exact kernel comparisons remain valid scoped evidence; their recall, allocation-failure rollback, capacity/reuse and whole-rack mute-on-fault assertions must not be used as evidence for production Processor lifecycle or behavior. E.g. test_rack_delay's failing new injection targets RackPilot::restore, not Processor::restore. Treat this as a coverage limitation, not an additional confirmed failing product path or independent oracle defect. Reuse the known configuration-history solution where compatible; do not introduce new hidden complexity unnecessarily. Test_rack_splitter explicitly distinguishes original resume from setter replay and preserves setter semantics, supporting the earlier decision not to classify the upstream quirk alone as a defect.

Cumulative six product findings (A-MDA-05 and 06 share a configuration-history root class) and one confirmed test-system finding. Native VST3 counterprobes, remaining upstream/fixture/host test audit, dependency and packaging checks, DAW/ASIO and independent Codex review remain NOT VERIFIED. No source fixes or native workflow. FULL AUDIT not complete.


### Formal self-audit checkpoint 05 — TestTone repeat scheduling and remaining coverage

Product pin fa011878ebdd5decd87098905adec6d637c6a7e7, documentation head d311e5bbda49124bef9449b1efab27e2dc9838bb; Engineering 3ddf6bda8e480c885a75ff7604405646dcbac69f verified unchanged, START-HERE read completely, existing audit contract and mandatory ledger retained. Reopened complete RackKernel.hpp, SpecMeterDSP.hpp, and current actual Processor/Editor spectrum/restore-related excerpts. Complete additional test reading: test_rack_last.cpp a765fb251387ad102cafae95486484de71f49d48, test_cold_loop_recall.cpp c5aeb435d8ddf9fcee9c5b4d02cc3b0b5ffae500, probe_partition.cpp b0071d799d5b3b2bc3ab7759543a918d93269f6b, PartitionProbe.hpp 3c60f98e3cdd36d6ceea43a1dd201ae570a4fe78. Read full TESTTONE-RESEARCH.md b9428542554b133da8fa44e7c19e459ad849ba67, THIRD-PARTY-NOTICES.md 0827e8d2aeb14649179aa46f650e047eb088afb1 and ORIGINAL-FX-BLOB-MANIFEST.txt 75425ba3c8e973cfda4de2423f78804397dd8b2d. The latter inventories 70 upstream files; listing their hashes is not inspecting those files or independently validating their licensing. This checkpoint does not claim complete upstream review.

**A-MDA-07 / Medium — TestTone's automatic sweep repeats depend on host callback boundaries. Exact production DSP reproduced.**

Original-derived TestToneDSP.hpp schedules repeat by calling setParameter at the end of processReplacing when s > sx, and applies update at the next callback's start. The remainder of the terminating callback therefore delays the next two-second pause/sweep sequence by a block-size-dependent amount. This was previously explicitly NOT VERIFIED in TESTTONE-RESEARCH. It affects normal generator use when comparing different host block sizes or offline export, not an extreme load scenario. Inherited behavior, not a new port arithmetic error. The owner requires reproducible rack audio; preserve original generator law and level, distinguish repeat scheduling from original sound fidelity. No unrequested DSP change.

Executed local exact production TestToneDSP.hpp (5940 bytes, git hash-object verified 2910bec040d08bff101888cad03c12fd7bf2171b), actual probe_tone_partition.cpp blob 386e2711de9cdda834dcebd7c04db4c972de38a3. GCC C++20 Release -O2 -DNDEBUG -ffp-contract=off -fno-fast-math and ASan/UBSan -O1 -g -fno-omit-frame-pointer -no-pie -ffp-contract=off. Both completed and full textual output diff was empty. Render 7 seconds per instance, three sample rates, nine modes, block64 baseline versus 128/512/8192, .4 normalized output level (approx -36 dBFS), min duration, .1/.8 sweep endpoints, silence input. All outputs finite and L/R equal. 81 differing-block comparisons: 54 non-sweep pairs exact, 24/27 sweep pairs differ, 3/27 sweep pairs exact. All 27 same-block repeat controls exact. 1,511,398 unequal left samples (same right count), max absolute error .0316978432 FS. Earliest mismatch at sample 220489 at 44.1k, 240065 at 48k, 480001 at 96k, after initial sweep ended. E.g. 44.1k log sweep block8192 vs64 differs in 51,015 left samples. Results do not claim first-sweep timing accuracy or actual native host reproduction. No audible test played.

Existing test_rack_batch8 compares same block sizes to the same original-derived routine. Existing allEffectsTest covers a short sine TestTone scene (not multiple automatic sweep repeats); probe_partition covers only one second default configuration, TestTone default Off, shorter than even the initial two-second sweep delay. Thus current tests cannot establish repeat partition invariance. Proposed correction gate: explicit sample-boundary repeat scheduling, independent start/end/pause oracle, preserve frequency and level during first sweep, descending/equal endpoints, all three sweep modes, varying normal host block sizes, identical stereo output on complete repeated cycle. Confirm actual native VST3 at distinct realtime/offline block partitions; no test-only artifact release.

Other source/test conclusions: test_rack_last verifies actual RackKernel meter transparency/peak/RMS, Dynamics closed-form gains, BeatBox and Looplex audio, RezFilter switching; these are stronger scoped tests, not evidence for actual editor spectrum presentation or native project capture. probe_partition intentionally diagnostic: same-size baseline required exact, other differences only reported, not automatically PASS. No additional test-system finding counted merely because a diagnostic is limited. Bulk assertion inventory not completed due connector call budget. Official JUCE distribution eligibility remains unresolved; notices do not assert commercial entitlement. Native GUI, remaining test implementation/assertions, upstream/reference coverage, package and dependency checks, ASIO, independent audit remain outstanding.

**Cumulative seven product findings and one confirmed test-system finding.** No new native workflow and no product modifications. FULL AUDIT incomplete.


### Formal self-audit checkpoint 06 — native host test oracle challenge

Product remains fa011878ebdd5decd87098905adec6d637c6a7e7, documentation head fae8ac317d1028db37633214b0f891cbdea74215; Engineering 3ddf6bda8e480c885a75ff7604405646dcbac69f verified unchanged, START-HERE read completely, existing audit contract and ledger retained. Complete actual source inspection of tests/vst3_host.cpp blob 664cc170b82a2c7ba342a167d48d266f3cad4ed8, lines 1–1513 in consecutive ranges 1–385, 386–738, 738–991, 991–1250, 1251–1513. Also complete .github/workflows/mda-native.yml e248aa0e24e2476511d8fd97fcace5e1ddcbeecf and tests/run_independent_qa.ps1 61942c4af8cea6b095a0d9575d1a458704d493f6. These contain substantial actual stereo and state assertions; do not invalidate all 21 native modes because of a single weak oracle.

**Q-MDA-02 / High test-system finding — allEffectsTest cannot distinguish working effects from dry passthrough for 34/35 selected effect types. Executed distinguishing negative.**

The actual allEffectsTest body (7231 bytes, lines 875–989 plus trailing newline) was extracted unchanged from the pinned test source and recreated locally; independently created Git blob 7be1f7d8e5a710bc6742df9f38f9dda39ae65c50 matched local git hash-object. Compile against deliberately test-only Host/Stream/API stand-ins that copy input to output for all effect types except TestTone (generated deterministic mono sine with required amplitude). The stand-in does not instantiate any real VST3 or DSP. The exact test oracle compares first, recalled and offline PCM, ensures finite/nonzero active PCM, checks dry bypass, and verifies state equality. None of those checks requires an actual effect contribution. RePsycho peak > .001 is also satisfied by dry input. The existing TestTone check constrains peak/stereo but does not check frequency.

Executed GCC C++20 Release -O2 -DNDEBUG -ffp-contract=off -fno-fast-math: deliberate dry stand-in passed 105/105 cases, 9,989,280 reported compared words, exit 0. ASan/UBSan -O1 -g -fno-omit-frame-pointer -no-pie reproduced exit 0 with same summary and empty sanitizer stderr. With NEGATIVE_NO_WRITE defined, the stand-in fails to write active Overdrive output, which the exact oracle correctly detects at all three sample rates: 102 PASS / 3 FAIL, exit 1. This demonstrates that poisoned-output checks work while actual effect engagement is unproved. It does NOT prove that 34 production effects malfunction.

A test-only variant adds two independent invariants after active-nonzero check: RingMod fresh default zero phase gives first stereo sample zero; Envelope, DeEsser, Vocoder, TalkBox fixtures produce equal L/R because actual effect output is mono and master mix is unity. Dry stand-in then fails all 15 corresponding rate/type cases: 90 PASS / 15 FAIL, exit 1. These additions are illustrative distinguishing controls, not a fully qualified corrected matrix; production positive run NOT RUN. Further correction requires a per-effect independent audible-behavior oracle, explicit active nontransparent settings (do not demand wet/dry difference from deliberately transparent settings or meters), positive and negative controls and actual VST3 execution. Keep existing native lifecycle/recall/finite/dry checks. No extra arbitrary tolerance or requirement to change original DSP.

Reproducer retained in research/portable-pilot/audit-all-effects/. To execute, extract the allEffectsTest function from tests/vst3_host.cpp at the pinned revision into all_effects.inc, including a final LF. Verify git hash-object equals 7be1f7d8e5a710bc6742df9f38f9dda39ae65c50. Compile probe.cpp with g++ -std=c++20 -O2 -DNDEBUG -ffp-contract=off -fno-fast-math, run, then repeat with -DNEGATIVE_NO_WRITE. Expected exit 0 for deliberately dry mock (oracle weakness), exit 1 for no-write mock. fixture.hpp/probe.cpp exact hashes 18a5c6aa2166bbadc18c578fd51c7621889d5baf / f80541f2697ce30aac45853aade4dde1407053f8. Not a release or product test.

Additional source observations, not counted as new confirmed findings: public main falls through to default state tests for unrecognized mode strings (verify current workflow mode dispatch exact; all listed current modes do have handlers or explicit no-argument call); Host::run initializes output buffers to zeros, unlike allEffectsTest poison, so zero-expected portions need more direct coverage; master live smoothing checks entire left trajectory but not every right sample. The timing mode is explicitly diagnostic, does not gate deadline misses, and cannot prove real ASIO. Workflow narrow push path selection is intentional CI cost management, not a guarantee of build-on-every-product-change; no automatic workflow launched by this audit checkpoint. Independent runner strict PASS path checks positive/negative controls and report identities but still needs a focused report-completeness review. Native actual physical control and VST3 counterprobes, remaining portable test/original/dependency/packaging review remain open.

**Cumulative seven product findings and two confirmed test-system findings.** No production changes or native execution in this checkpoint. FULL AUDIT incomplete; not ready for Codex handoff as completed audit.


### Formal self-audit checkpoint 07 — BeatBox playback oracle and automation test review

Pinned product fa011878ebdd5decd87098905adec6d637c6a7e7; documentation head 728a5d324a2841186ae75cf370eecf6361854115; Engineering 3ddf6bda8e480c885a75ff7604405646dcbac69f verified unchanged, START-HERE read completely, existing audit contract and ledger retained.

Actual complete test source inspection this checkpoint (some already read and reopened): test_automation_block.cpp 2334d89e8e6338afcedcca45dccf55fcf9deffe4, test_automation_curve.cpp eaaec2681e31da59e85774b22cb8253089d9b9cf, test_automation_final_values.cpp 9c6902a673e4b152d8dbb8ca011fd57114e7353e, test_automation_projection.cpp 38323dc67d09a1358ae63447dc24434e0d8e1b06, test_automation_render.cpp 4b1085daeb89ab9c0d49b49b1d80cb9ef0e45e72, test_parameter_bank_view.cpp 00db675503a7a1f7976985f621650bbbb910fd01, test_parameter_prepublication.cpp 037fe4bde17b744b483aad8515ea803947feb80a, test_parameter_write_activity.cpp ce5e0b3c54d780ee8f97fcf82ebb494d1584e05b, test_host_parameter_group.cpp af32aa95603ce3ffe9c9e2dbe800938793df7b92, test_beatbox_host_oracle.cpp 06c4e3a6e1f3fe28808d792249dc8521908165d3, BeatBoxHostOracle.hpp 55f2c41cff6f722e97c770ffeca955cc0f815e9e, test_looplex_host_oracle.cpp 49e58d99471cef845e3b8406ed854c3baefba56f, LooplexHostOracle.hpp 7fcb893acbf8df65fcf4e47aab674735a7284c58.

Automation tests use explicit aborting check functions, so the inspected assertions are not disabled by NDEBUG. Several include independent piecewise affine and gain expectations, rejection and coherent publication controls. Most instantiate 450 lanes rather than the current 451-lane product; their generic helper coverage should not be equated with complete current parameter-bank coverage. Current native trim tests provide additional specific evidence. No new automation product defect established in this checkpoint.

**Q-MDA-03 / High test-system finding — BeatBox playback oracle accepts nonfinite NaN samples as correct recorded playback. Executed exact test-header counterprobe.**

BeatBoxHostOracle.hpp playback() compares absolute sample error with a tolerance using > 1e-6f without an explicit finiteness check. IEEE NaN comparison is unordered and returns false, so a corrupted NaN output can pass on either channel or both. The independent wire inspect() does check recorded sample finiteness, but that is not a guard for rendered PCM. Existing test_beatbox_host_oracle.cpp negative changes a finite PCM word by .01f; native beatboxRecallTest invokes the same playback oracle for wet recorded audio. The repaired-CRC NaN wire control in the native test concerns input state, not the playback comparison. LooplexHostOracle.hpp uses direct inequality, which correctly rejects NaN; do not generalize this particular defect to that oracle.

Local exact header recreated and verified by git hash-object = 55f2c41cff6f722e97c770ffeca955cc0f815e9e. Actual probe retained at research/portable-pilot/probe_beatbox_oracle.cpp blob a56d401122674846f06c45ae130c9d7ccd0b3619. Compiled with g++ C++20 -O2 -DNDEBUG -ffp-contract=off -fno-fast-math and separate ASan/UBSan -O1 -g -fno-omit-frame-pointer -no-pie. Both ran exit 0 and printed identical results: positive=8 nanAccepted=2056 nanRejected=0 infRejected=4096 finiteRejected=2048. Synthetic finite four-channel kit payloads with 1024 and 2048 samples, four positions each (interior, ending, and after end); every individual stereo word replaced with NaN, both infinity signs, or finite .01 offset, plus all-NaN block. The test-only fixed header adds !std::isfinite(pcm[2*i]) and !std::isfinite(pcm[2*i+1]) before the existing error comparisons. Recompiled -O2 -DNDEBUG -DEXPECT_FIXED, exit 0: positive=8 nanAccepted=0 nanRejected=2056 infRejected=4096 finiteRejected=2048. Probe deliberately expects the defect unless EXPECT_FIXED is defined; not a product test or actual BeatBox DSP render. Existing repository test header remains unchanged pending correction phase. Reproduce from MDA-RetroRack with g++ -std=c++20 -O2 -DNDEBUG -ffp-contract=off -fno-fast-math -Itests research/portable-pilot/probe_beatbox_oracle.cpp -o probe. Native positive/negative product validation NOT RUN.

**Cumulative seven product findings and three confirmed test-system findings.** No new product issue asserted from NaN mock samples. No production changes, no native build trigger. Remaining portable tests, reference/dependency review, actual native counterprobes and complete requirements traceability remain NOT VERIFIED. FULL AUDIT incomplete.
