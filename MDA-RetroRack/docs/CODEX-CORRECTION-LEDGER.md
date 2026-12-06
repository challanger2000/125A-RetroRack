# Independent Codex audit correction ledger — V0.1.0

Original independent evidence (immutable): fb9313db5496a38422df62a7562bf8f004440dea, branch audit/mda-codex-v0.1.0. Compared to tested product 776b2d07c5e2535d89b4dc5ad6a4e414674c4aff using GitHub compare: exactly 114 added/changed documentation/evidence paths; zero production changes. Current development base 14f59944e074b6400b82f27983aeae683697116c; Engineering 3ddf6bda8e480c885a75ff7604405646dcbac69f verified and START-HERE reread. Full report supplied and read, independent artifact README, exact F01/F02 kernel probes, public-state and SDK stream source probes, file and host logs and build-pin probe retrieved from immutable evidence. No claim that all 114 files were manually inspected or all counterprobes rerun.

| Finding | Current disposition |
|---|---|
| F01 Degrade silence | Confirmed independent evidence, open. Preserve decimator counter, accumulation, held quantizer and separate filter cleanup. |
| F02 RePsycho/Leslie/DubDelay partition | Confirmed independent evidence, open. Retain original law and continuous modulation/retrigger timeline. |
| F03 contextless/rejected callbacks | Confirmed independent evidence, open. Preserve last accepted context; validate before committing it. |
| F04 bypass ramp boundary | Confirmed independent evidence, open. Define exact sample-count DSP advance at ramp completion. |
| F05 parallel save during automation | Confirmed independent evidence, open. Distinguish same-thread reentry from ordinary UI thread; coherent state including recording owners. |
| F06 SDK FileStream partial EOF | Correction candidate: consume valid bytes accompanying EOF-like status and verify termination/budget, retain output on true error. Added 21 positive and 20 negative portable cases plus original strict writer checks. Actual SDK/public ABI probe and native execution NOT RUN. |
| F07 mismatched extension overwrites confirmed path | Correction candidate: reject foreign extensions and write precisely the selected .mdarack path, never post-confirmation rename. Native physical dialog NOT RUN. Intentional UX decision: explicit extension required if chooser does not append it; do not silently rewrite. |
| F08 Linux Xlib Status macro | Correction candidate: rename internal transport enum to StreamStatus in production and primary portable test; original independent probe retained unchanged. Diagnostic Linux build NOT RUN. |
| T01 dry finite oracle | Existing separate mandatory engagement gate; do not claim finite test alone proves effect engagement. |
| T02 timing diagnostics | Open: qualify realistic profiles with explicit gates; preserve owner decision on twelve active TalkBox stages. |
| T03 dirty JUCE checkout | Correction candidate: require correct HEAD and clean tracked/untracked working tree including submodule status. Actual CMake clean/dirty control pending. |
| P01 package/licences | Open, no release packaging. |

All corrections in this tranche are **unverified source candidates**, no new CI requested until the remaining coupled DSP/host changes are consolidated. Preserve original independent probes/logs; adapt copies for corrected expected outcomes, retaining red-before evidence. All 35 effects retained, no main write. NO-GO remains.

## Tranche 2 — DSP timeline and host state candidates
- F01: decimator accumulator, held quantizer, counter and all eight filter stages persisted across arbitrary callback cuts. Removed callback-end denormal threshold reset rather than altering the original quantizer, filter coefficients or gain. Host ScopedNoDenormals retained; test actual onset and tails.
- F02: RePsycho retains previous wet sample for retrigger; expired envelope fades from silence; DubDelay keeps its original 100-frame control clock and interpolation state; Leslie retains original 32-step interpolation and legacy 33-frame control cadence across callbacks, with bounded phase at control tick. Original coefficient laws unchanged. Intentional removal of callback-end tiny-state truncation for affected filters; original archived references untouched. Need update legacy same-partition oracles that encoded the old defect, with independent uninterrupted original references and exact partition comparisons before consolidated build.
- F03: preserve last accepted transport if ProcessContext absent; publish explicit context only after accepted callback. Explicit lifecycle stop still clears controller playing flag.
- F04: render only the exact remaining ramp samples when fading to dry, freeze DSP at that boundary, leave suffix dry.
- F05: distinguish same-thread reentrant queue save from ordinary UI thread via thread-local guard chain. For parameter-only graphs use existing coherent immutable ParameterBank snapshot rather than reject a separate thread during an open group. Recorded/seed/history state retains audio-boundary capture and bounded idle fallback; ordinary concurrent recorded save still needs native qualification. 
- NOT RUN: all above edits, including historical same-partition comparisons, public host probes, actual recorded save and control-thread concurrency. No CI until regressions adapted. No release or main merge.
