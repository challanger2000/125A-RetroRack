# 125A MDA RetroRack V0.1.0 — independent Codex audit handoff

Repository: challanger2000/125A-RetroRack. Scope MDA-RetroRack only, branch develop/mda-v0.1.0. Current product/test audit pin a34ab90cdc566b4ce5d06d195d8b3c7beb0bfbbd. Actual W22 Windows verification 7834ef02f4b4b45b50e02a8ad8891c69021996c8 differs only by the workflow trigger; module SHA256 565b3fccac73b725d51ad935799b27611a50ecd677b2ac1d45a723c074159612. Audit this immutable product/test revision, not a moving branch. Prior independently audited candidate 776b2d07c5e2535d89b4dc5ad6a4e414674c4aff; immutable Codex evidence fb9313db5496a38422df62a7562bf8f004440dea; pre-correction audit pin fa011878ebdd5decd87098905adec6d637c6a7e7. Engineering main 3ddf6bda8e480c885a75ff7604405646dcbac69f. Do not review the EMU main branch by mistake.

## Auftrag
Eigenständiger vollständiger, adversarialer funktionaler und Quellcode-Audit des korrigierten Kandidaten. Zuerst 125A-Engineering/START-HERE.md und QA/AUDIT-COMPLETENESS-CONTRACT.md sowie alle relevanten verbindlichen Quellen vollständig lesen; eigene Lese- und Abdeckungsnachweise führen. Nicht die Ergebnisse des Implementierers als eigenen PASS übernehmen. Vor Änderungen zuerst Findings mit Quellpfad, Revision, reproduzierbarer Gegenprobe, erwartetem/tatsächlichem Ergebnis und Praxisrelevanz dokumentieren. Alle 35 Originaleffekte erhalten; keine zusätzliche Oversampling-/Limiter-Änderung oder Optimierung des Extremfalls zwölf aktiver TalkBoxen ohne nachgewiesenen praktischen Bedarf.

## Current native evidence (W22)

Run [47917221025](https://github.com/challanger2000/125A-RetroRack/actions/runs/47917221025), job 146970289900. 122/122 portable, 32/32 public host, 6/6 GUI, 47/47 Validator, 16 positive/32 negative actual SDK streams PASS. SA36 nonzero BeatBox Dynamics portable 240/240 exact, public four-rate nonzero scene max error 5.96046448e-8 FS. All four post-W21 portable additions passed MSVC. Product Tester 43 PASS/3 expected rate WARNING/0 FAIL, strict gate FAIL, no sealed package. Practical 15500/0; full 43000/42 misses only 12 active TalkBoxes at 96k/64. Additional post-W22 research probe of TalkBox local class extracts (512 exact same-partition inherited and in-place comparisons, max scalar residual 3.7252903e-9 FS) not native, no production changes. Own FULL audit remains partial; independent Codex not executed. See current audit section for exact boundaries.

## Historical native evidence (W21)

Run [47853261545](https://github.com/challanger2000/125A-RetroRack/actions/runs/47853261545), job 146747277171. 118/118 portable, 32/32 public host, 6/6 GUI, 47/47 Validator, 16 positive/32 negative actual SDK streams PASS on current module. 272 original engagement scenes PASS, not exhaustive fidelity. W20 Tracker and TestTone failures closed in scoped native tests. Product Tester 43 PASS/3 expected 192k WARNING/0 FAIL, strict gate remains failed, no artifact. Practical timing 15500/0 misses, full 43000/83 misses confined to twelve active TalkBoxes at 96k/64 or 128. Scope decision unchanged. This is implementer evidence, not independent review. FULL self-audit remains partial; independent Codex must establish its own coverage. Do not treat this handoff as final QA.

## Historical evidence (not current candidate)

W19 native source cdd8f76798ec2f1f70b4730b48d75fcdbdc240b1: run 47729467661. 100 portable, 31 public host, 6 GUI, 47 validator, 16 positive/32 negative SDK stream cases passed. Independent Tester 43 PASS/3 documented rate warnings/0 FAIL. SA25–35 local-only status belongs to W19 historical baseline, superseded by W21 scoped evidence.

Earlier baseline:
- Run https://github.com/challanger2000/125A-RetroRack/actions/runs/47564380570 ; job 145812695182.
- Exact built module SHA256 103815cb96f197fcac2cc1e8e1e1fc3db2ca933da93432e6f9c609e522b8985d.
- 72/72 portable, 27/27 public host modes, 4/4 shared-code GUI modes. 44 known-native, 21 text and 18 GUI defect scenes passed. 278 original-reference scenes, 980 poisoned kernels, 47/47 Steinberg, 43 PASS/3 WARNING/0 FAIL independent product tester.
- Overall CI red solely strict warning gate for intentionally unsupported 192k. No sealed binary. Not release approval.
- Detailed original findings and evidence: SELF-AUDIT-V0.1.0.md checkpoints 01–21. Prior original negative controls and red logs are retained.

## Specific independent checks
1. Exact reset dispatch and stale editor epoch, invalid text through actual JUCE Slider and public VST3 including boolean, Trim and display snapping. Verify preservation and host gesture count.
2. Stopped/playing lifecycle, zero-sample flush and controller cache, automation at actual sample offsets, graph ownership and reentry; do not assume normal test host matches all DAW schedules.
3. Preset order at real file dialog/read boundary, latest successful/failed host recall wins; stale epoch cannot supersede newer state.
4. Limiter and ThruZero original constructor/setter history: flag/lane wire compatibility, coherent mailbox/idle capture and staged edits, activation and rate migration, mixed nonempty BeatBox and Looplex recordings with VocInput/Trim. Inspect both old-format migration and new flags/CRC. No changes to original coefficient laws without justification.
5. TestTone sample-local repeat versus original single-sample sweep on long timeline; exact offline/realtime under different block partitions, also live mode changes, zero-length/degenerate sweeps and boundary settings.
6. Independently validate all DSP original-reference provenance and oracle adequacy (wet vs dry, finite samples, all writes, rollback, automation). Exercise real programme audio if fixtures available; no pretending synthetic signals are listening tests.
7. Actual callback resource, locks, memory, timing and host ABI. Native Windows CI is not actual ASIO. Practical profiles first; existing owner decision excludes unrealistic twelve simultaneously active TalkBoxes as optimization target.
8. Package P01: exact pinned notices, master logo, C++ runtime, clean-machine validation, licence eligibility, module/artifact identity. Do not release unverified.
9. Explicit final coverage matrix PASS/FAIL/NOT RUN; report no FULL AUDIT if critical paths unverified. Corrected source must then pass independent review and actual Studio Pro acceptance, not before.

No release or main merge authorized. No new product changes in this handoff. No claim that Codex has already audited.


W20 update: run 47847186238 failed (116/117 portable, 30/32 public host, 6/6 GUI; Tester/Validator/SDK skipped). Current correction batch restores Tracker finite signed phase trajectory and separates TestTone exact sample-clock/partition validation from compiler-sensitive cumulative phase reference. See SELF-AUDIT W20 section. W21 now provides native qualification of the corrected source; independent audit still open, no release or package.

Additional post-W21 portable test (production unchanged): 324 TestTone live mode transitions and 84 active-sweep edits, 1224 exact partition and in-place comparisons, independent restart/control oracle and detecting mutation. See self-audit follow-up; this new test was not part of W21; W22 now confirms MSVC execution; exact live-control timeline through the public host remains unverified. W21 original residual inventory including bass scenes: 198/278 exact, nontrivial differences concentrated in RezFilter and Combo; audit the documented intentional DSP corrections and reference adequacy independently.

Post-W21 SA36: audit found incorrect BeatBox Dynamics envelope at nonzero Dynamics values; parent 0127945fdbc8caa62eb17a23d613316ff7248699 has 180/240 original differences, local corrected candidate 240/240 exact. New public original-engagement scene sets nonzero Dynamics; W22 now confirms portable and public nonzero Dynamics qualification; use W22 product/test pin above.

SA36 follow-up: new portable boundary test (production unchanged) verifies 16 exact preview timelines, 64 partition/in-place comparisons and 36 full-capacity record/capture/cold-replay cases with two detecting mutations. See self-audit; MSVC now PASS in W22; exact preview/capacity timeline through the public host remains unverified.

Post-SA36 Dither/Shepard test-only extension: 2880 exact Dither reference/partition/in-place comparisons, 972 Shepard partition/in-place and mode-law checks, two detecting mutations. Local release/sanitizers and W22 MSVC PASS. See self-audit; do not extend results to full original fidelity or public VST3 automation.

W22 Combo residual attribution: independent scalar model reproduces all four nontrivial native peak/SSE differences from original callback-tail cleanup, with detecting negative. No new product change. RezFilter time-varying residual attribution remains separate, no claim of unmodified-original fidelity.

W22 RezFilter residual attribution: 8/8 native diagnostic residuals reproduced using exact local production headers and independent float historical/double direct-form scalar models. Difference under shared modulation law dominates; intentional stable state realization retained. Actual listening/fidelity acceptance and full audit remain open. No product change, no CI dispatch. See self-audit and research probe.

Consolidated direct-source delta reconciliation at 7f01561cbcb21d515ee440e59a1e483333866eb6: 54 direct files, 25 unchanged from prior 41-file reading baseline, 29 current changes/additions read; 3 changed transitive DSP headers read. Scope is not full transitive/fixture/assertion coverage; no independent approval. Two post-W22 portable additions (automation exhaustive, actual 451-lane ParameterBank) passed local execution; native pending. Product source remains W22 pin; tests/evidence advanced. Codex handoff remains NOT READY for an assertion that own FULL AUDIT is complete. Refer to current evidence matrix and explicit remaining gates.

- Local qualification at source archive 2b3e4181: all 125 portable Release and all 125 ASan/UBSan/float-cast-overflow/float-divide-by-zero groups executed and passed; 72 maximum-layout automation sequences with 19,957,896 lane-sample comparisons passed, detecting negative executed. W22 product unchanged; three added portable groups not yet run under MSVC; independent and physical/package gates remain open. See SELF-AUDIT for exact provenance and scope.

- Portable measured coverage: 125/125 instrumented groups passed; 1698/1710 executable lines initially hit, ten additional lines exercised by a retained rollback/boundary probe (89 allocation faults, 53 positive controls, 20 DSP boundary cases). Combined 1708/1710 on the original denominator; two remaining legacy MIDI lines not exposed in product. Scope excludes JUCE/VST3/GUI and is not branch coverage. Selected TSan 16/18 full-capacity groups passed; two reduced-capacity controls only. See SELF-AUDIT. No product change or new Windows build.

- Supplemental failure-injection probe covers four-voice BeatBox migration rollback at all eight allocation positions, with positive control, sanitizer and detecting negative; same 1708/1710 coverage denominator. No product change. See SELF-AUDIT.
