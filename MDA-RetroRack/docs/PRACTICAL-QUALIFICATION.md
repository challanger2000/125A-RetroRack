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
