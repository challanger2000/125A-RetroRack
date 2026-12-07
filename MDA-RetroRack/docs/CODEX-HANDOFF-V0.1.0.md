# 125A MDA RetroRack V0.1.0 — independent Codex audit handoff

Repository: challanger2000/125A-RetroRack. Scope MDA-RetroRack only, branch develop/mda-v0.1.0. Current product source candidate 68447f3a812c2db1980420e00b4ddc9bbb7805c2 (subsequent qualification-only host changes do not modify product source). Not yet built on Windows. Prior independently audited candidate 776b2d07c5e2535d89b4dc5ad6a4e414674c4aff; immutable Codex evidence fb9313db5496a38422df62a7562bf8f004440dea; pre-correction audit pin fa011878ebdd5decd87098905adec6d637c6a7e7. Engineering main 3ddf6bda8e480c885a75ff7604405646dcbac69f. Do not review the EMU main branch by mistake.

## Auftrag
Eigenständiger vollständiger, adversarialer funktionaler und Quellcode-Audit des korrigierten Kandidaten. Zuerst 125A-Engineering/START-HERE.md und QA/AUDIT-COMPLETENESS-CONTRACT.md sowie alle relevanten verbindlichen Quellen vollständig lesen; eigene Lese- und Abdeckungsnachweise führen. Nicht die Ergebnisse des Implementierers als eigenen PASS übernehmen. Vor Änderungen zuerst Findings mit Quellpfad, Revision, reproduzierbarer Gegenprobe, erwartetem/tatsächlichem Ergebnis und Praxisrelevanz dokumentieren. Alle 35 Originaleffekte erhalten; keine zusätzliche Oversampling-/Limiter-Änderung oder Optimierung des Extremfalls zwölf aktiver TalkBoxen ohne nachgewiesenen praktischen Bedarf.

## Historical evidence (not current candidate)

W19 native source cdd8f76798ec2f1f70b4730b48d75fcdbdc240b1: run 47729467661. 100 portable, 31 public host, 6 GUI, 47 validator, 16 positive/32 negative SDK stream cases passed. Independent Tester 43 PASS/3 documented rate warnings/0 FAIL. New SA25–35 corrections and expanded portable tests are only locally verified in their recorded scope; exact current Windows product and public host mode audit-dsp-batch NOT RUN.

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


W20 update: run 47847186238 failed (116/117 portable, 30/32 public host, 6/6 GUI; Tester/Validator/SDK skipped). Current correction batch restores Tracker finite signed phase trajectory and separates TestTone exact sample-clock/partition validation from compiler-sensitive cumulative phase reference. See SELF-AUDIT W20 section. New exact source requires consolidated native qualification and independent audit; no release or package.
