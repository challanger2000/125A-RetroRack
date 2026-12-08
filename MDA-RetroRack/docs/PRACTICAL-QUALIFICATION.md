# Practical qualification decision — 2026-12-05

Owner decision: retain all 35 effects, including TalkBox; do not spend further development on the extreme twelve-active-TalkBox serial load at 96 kHz / 64 samples alone. Document capacity limits, do not disable original effects or silently change their sound. Crashes, invalid output, dangerous unexpected gain, corruption, and realistic-use audio failures remain blockers. This is a scope decision, not a FULL AUDIT or release waiver.

## Existing exact-build evidence

Windows run 47480555607, job 145550201166, product b45760f06fbcb89ba48bcbf9083d74e6586af0c5, module SHA256 9c7184c31c732c21819039a5381f1c2a21fd4d6c95f27763f128b94131470ddd. 70/70 regressions, 21/21 public modes, 105/105 active-effect offline/realtime cases (9,989,280 compared words), 10 native GUI lifecycle cycles / 1153 concurrent callbacks, 6/6 competing callback tests. Tester 43 PASS / 3 WARNING / 0 FAIL, Validator 47/47. Callback API tracing reported zero observed heap and potentially blocking calls in its limited imported-API trace. The three warnings refer only to unsupported 192 kHz setup. Supported setup matrix 44.1/48/88.2/96 kHz, 10/10 tested block sizes each. 32-bit sample processing, not 64-bit audio.

Actual unpaced native timing reanalysis from all 86 logged profiles:

| Profile | Measured callbacks | Misses | Worst p99 / deadline |
|---|---:|---:|---:|
| Empty |4500|0|0.24%|
| Four mixed effects |5500|0|11.19%|
| 12 Delay |5500|0|18.53%|
| 12 Combo |5500|0|28.91%|
| 12 Leslie |5500|0|37.35%|
| 12 TalkBox (dry control zero) |5500|0|64.01%|
| One active TalkBox |5500|0|12.71%|
| 12 active TalkBox |5500|42|147.08%|

37,500 callbacks outside the last group had zero measured deadline misses. Within the last group, misses occurred only at 96 kHz/64 samples. This is not a real ASIO measurement. Extreme finite cascade gain is separately documented in ORIGINAL-CASCADE-GAIN.md; no automatic limiter added. Do not audition extreme stress signals.

## Next practical gate

Prepare a private DAW-test package on the same product code (no DSP changes); maintain exact independent report and module identity. Permit sealing only when all current product gates pass and either independent PASS or precisely the three expected rate warnings and no failure. Any other warning/failure remains blocking. CI retains strict WARNING failure after private sealing; no release approval or public plaintext distribution. This new private-test path is not yet executed at commit. Mandatory release QA still applies.

Remaining: actual Studio Pro startup/shutdown and multi-instance operation, normal musical source material with sensible headroom, real ASIO timing, physical GUI controls and default reset, file operations, automation, save/close/reopen, offline export and listening. Complete independent audit and license/branding packaging checks before release. Do not use the test package for production projects or audition overload fixtures. The 32 retained automation bank limit remains documented; no silent reassignment.

## Owner scope decision — 2026-12-06

Keep the supported 44.1–96 kHz range, explicitly document the limitation in the user guide and product description. No 176.4/192 kHz expansion and no DSP edits solely to obtain a green CI result. The owner normally uses 44.1 kHz. Preserve the independent raw WARNING result and the exact existing private-test exception; no other warning is waived. No new release approval.


## W7 actual qualification — 2026-12-06

Run 47668470892 on 685ea5c2: 73/73 portable, 29/29 host modes, 5/5 GUI,
47/47 Validator, 16/16 and 32/32 actual SDK stream positive and negative checks,
32 active-recording saves and 32 mixed stable-recording automation saves PASS.
15,500 practical callbacks with zero misses; 43 misses in 43,000 broader stress
callbacks. Tester retains three 192 kHz warnings only. Private package not sealed.
No duplicate full build for documentation. Owner entitlement and package branding,
physical chooser and actual DAW/ASIO acceptance still open.


## Package byte-verification preparation

Before a new authorized private build is encrypted, invoke:

```powershell
python MDA-RetroRack/tests/verify_private_package.py --self-test
python MDA-RetroRack/tests/verify_private_package.py stage build.zip $sha $env:GITHUB_SHA $env:GITHUB_RUN_ID
```

Both must exit zero; integrate into the seal step at the next authorized build, not a separate speculative rebuild. W7 has no retained artifact. A new exact-build QA run is unavoidable for a real package. No compiler, Python or development environment should be required on the owner's music PC. Owner licence and private recipient authorization remain separate from package integrity.


## W21 actual qualification — 2026-12-07

Run [47853261545](https://github.com/challanger2000/125A-RetroRack/actions/runs/47853261545), module ad16100edd0793fcc1e6133a8200c386a3bf6674b6b6aca9d2669701bb1c4bbd. Functional regression and official Validator pass (118 portable, 32 public host, 6 GUI, 47 Validator, 16 positive/32 negative SDK stream checks). Independent raw WARNING retained: 43 PASS/3 expected rate warnings/0 FAIL. Practical timing 15500 callbacks/0 misses; full 43000/83 misses, exclusively twelve active TalkBoxes at 96 kHz (64 samples: 21 without and 21 with automation; 128 samples with automation: 41). This does not change owner scope or establish ASIO readiness. No private recipient, no sealed package, strict gate failed. Independent Codex and complete self-audit remain open; do not start a package-only duplicate build now.


## W22 actual qualification — 2026-12-07

Run [47917221025](https://github.com/challanger2000/125A-RetroRack/actions/runs/47917221025), module 565b3fccac73b725d51ad935799b27611a50ecd677b2ac1d45a723c074159612. 122 portable/32 host/6 GUI/47 Validator/16 positive and 32 negative SDK stream groups PASS. Tester 43 PASS/3 rate WARNING/0 FAIL, strict gate FAIL, no sealed package. 15500 practical callbacks / 0 misses; full 43000 / 42 misses only extreme 12 active TalkBoxes at 96 kHz / 64 samples. Previous scope decision unchanged. Actual ASIO/Studio Pro, physical GUI, clean machine, entitlement and independent review NOT RUN/NOT VERIFIED. No duplicate package-only build now.


## W23 native qualification — 2026-12-08

Run [47952434153](https://github.com/challanger2000/125A-RetroRack/actions/runs/47952434153), job 147093705344, audit branch audit/mda-final-native-20261208, actual build commit adfa07926c270a402ab2e71a9219a27e4d69bf4c. Development baseline 40619e6b94d148d75b6a79930c71083dcc3405b1; compare confirms only four workflow trigger lines differ, and comparison against W22 product pin a34ab90cdc566b4ce5d06d195d8b3c7beb0bfbbd confirms no product source changes (documentation, standalone research and three added tests only). User explicitly authorized this single Windows build. Development branch retains manual-only cost guard. Built module SHA256 5d11fbb6b6ef77b71d0d110e112154a9dbf8002a655f87291790ec56dad697e9. Actual completed job log: 125/125 MSVC Release regression tests, 32/32 public host modes, 6/6 GUI modes, official Validator 47/0, 16 accepted and 32 rejected SDK file stream scenarios with exact state and audio PASS. Native post-W22 three-test gap CLOSED: automation 589824 scenes, 3907584 stage-sample checks and 995328 bypassed frames; full-layout bank 7216 scalar edits, 48 groups, 4 epoch transitions, 19630/20000 concurrent host/trim attempts accepted, 20000 coherent reads; pairwise 2380 pair-rate scenes, 28560 stereo blocks, 23742880 exact PCM words, 39662 changed stages, 2380 both-bypassed blocks, 4624 live setters. All three native tests exit successfully. No additional compiler-installation or rest package needed.

Timing: actual 86 profiles, 43000 measured callbacks, zero elapsed-deadline misses; practical subset 31 profiles / 15500 callbacks / zero misses. Previous W22 extreme-profile misses not reproduced on this run. Worst observed deadline utilization 97.065% (12 live TalkBoxes, 96 kHz/64 samples, automation, maximum 647.1 us vs 666.667 us budget); no guaranteed performance or ASIO claim. Finite overload remains a known risk, not a new DSP regression: peak 802.186 FS in synthetic 12-Leslie 44.1 kHz/512 cascade, identical reported peak in W22, no listening authorized for stress fixtures. Keep existing documented gain policy, no limiter introduced.

Independent tester controls: GoodControl 51/0/0, BadNaN 30/0/29 (detecting control). Actual MDA 43 PASS / 3 WARNING / 0 FAIL, all three raw warnings concern intentionally unsupported 192 kHz: setup matrix 0/10 at 192k, overall 40/50, actual 32-bit process matrix 15 processed/5 setup rejected/0 processing failures. Fresh-process audio 40 supported profiles pass, 60 unsupported, 0 failed. Strict independent warning gate exits 1; overall job FAILURE, not a newly reproduced product error. No scope or release gate waiver. Dependency notices: 12 staged verified files, entitlement and complete attribution not verified. SDK stream test checks same module hash. GUI fixture preview artifact 16120363002 exists; no sealed binary, no physical GUI/Studio Pro/ASIO/clean-machine/listening/entitlement acceptance. Independent Codex source/functional audit remains NOT RUN; independent generic tester execution is not that audit. Remaining full semantic assertion/helper reconciliation not declared complete. FULL AUDIT PARTIAL / NOT VERIFIED; native automated rest qualification CLOSED. No product edits or additional CI run for documenting W23.


### W25 native confirmation (2026-12-08)

Exact product e3693bc7cf60a33ee849ac1e8fa9116ed673cc13; run [47967959539](https://github.com/challanger2000/125A-RetroRack/actions/runs/47967959539), job 147146418157, module SHA256 1ecdd326965d600b974e95bcf746712f7e7a1b590d4060292b1be7959c601210. W24 126/126 portable results reused with actual unchanged-input guard. Native compilation, 32/32 host, 6/6 GUI, SA37/38 actual sharing-denial preservation/retry and bounded load, 47/47 validator, 48/48 actual SDK stream PASS. Independent checker actual three reports PASS; MDA raw 43/3/0, known unsupported 192k warnings only; strict job FAILURE. Timing 43000 callbacks/42 misses exclusively 12 live TalkBoxes at 96k/64; practical 15500/0; actual ASIO NOT RUN. PE/build definitions captured and reconciled, 29 direct imports, three VST3 exports; package checker synthetic 2/24 PASS, actual package absent. No additional build for documentation. Native correction and updated native harness evidence CLOSED. Independent Codex, actual DAW/listening/physical GUI, clean machine, entitlement/package and broader upstream review remain unverified. FULL AUDIT not declared complete. See SELF-AUDIT.


### W26 (2026-12-08)
Exact candidate 27d2068ae6bbcf7a74c1e7fb01a4d64fe2d857f7; [native run 47974215731](https://github.com/challanger2000/125A-RetroRack/actions/runs/47974215731). SA39 native contention PASS (10 cases, 1280 exact PCM words, zero blocked, 10 GUI notifications); 32/32 public host, 6/6 GUI, Validator 47/0, SDK stream 48/48 PASS. W24 126 portable groups reused with unchanged-input guard. Tester 43/3/0, strict job FAILURE solely known 192k warnings. Practical timing 15500/0; diagnostic 43000/42. Exact module 8db814b6f39153d589aebbb81a514a224773ab9d69ceec74d5b56fabe76fd986. Native correction qualification closed; no further duplicate build. Independent review can proceed on this candidate; full external semantic/attribution scope, physical DAW/ASIO/GUI/listening, clean machine, actual authorized package/licence still unverified. FULL AUDIT not declared complete.


### W27 native confirmation (2026-12-08)

[Exact W27 evidence](W27-NATIVE-EVIDENCE.md) and [native run 47991709937](https://github.com/challanger2000/125A-RetroRack/actions/runs/47991709937). SA40 native 6 valid / 21 rejected PASS; actual stable identity of all 451 parameters verified; host 32/32, GUI 6/6, Validator 47/0, SDK stream 48/48, 366 canonical staged files, synthetic package 2 valid / 28 rejected PASS. W24 126/126 portable evidence retained; Tester 43/3/0, strict job FAILURE solely known 192 kHz warnings. Practical timing 15500/0; diagnostic 43000/11. Native SA40 and expanded notice/package test gap CLOSED. Remaining applicable dependency semantic/attribution reconciliation and actual DAW/listening/clean-machine/authorization/independent Codex review remain open; FULL AUDIT not declared complete. No new build.
