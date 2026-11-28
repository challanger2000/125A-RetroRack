# Development handoff — 2026-11-28

## Research evidence (private; not release approval)

- 23/23 local static binary observation reports reconciled against the extracted module bytes and internal report digests.
- 144 typed parameter descriptors inventoried; 673/673 non-trigger set/readback/restoration comparisons matched exactly in an isolated Linux research harness. Trigger actions subsequently tested; see live parameter evidence below.
- 116/116 factory preset records associated with 18 modules by identifier; 872 supplied values read back exactly and each preset completed a finite stereo processing run at 48 kHz / 64 samples in the research harness. Five sparse legacy records require deterministic treatment; conflicting enumeration metadata must be resolved from observed behavior.
- This is not a native Windows loader or full host test, not an original-host audio comparison, not a verified realtime contract. Raw evidence, proprietary resources and research artifacts remain private, outside GitHub. Private handoff archive: `125A-RetroRack-Private-Research-02.zip` (conversation attachment, cumulative).

## Live parameter evidence — continuation 02

- Three-instance negative/positive controls: 23/23 representative parameter writes alone did not change running output; after explicit DSP notification, 23/23 did. All pre-change A/B comparisons were identical.
- Tested 142 ordinary controls across declared endpoint pairs: 141 completed; 135 had discriminating output, six required contextual stimuli/mix and subsequently had positive audio discrimination. A dynamics ratio endpoint case failed in the mapped-PE research harness; a narrower range succeeded. Keep the failed case for native Windows reproduction; do not claim a native module defect or complete range coverage.
- Both trigger controls produced an observable change in the tested signal after notification. 144/144 descriptors now have at least one audio-effect observation. Exact trigger timing, full ranges, all enum choices, rapid automation, variable blocks and native host behavior remain unverified. Only a subset of allocation paths was instrumented; this is not realtime certification.
- No production source, private ABI detail, binary payload or raw preset metadata uploaded. No CI triggered. Next engineering focus: verified native module adapter and deterministic host-block adaptation, then rack/state/automation and GUI.

## Current mandatory reading checkpoint

Engineering main resolved to `7cbe0fe66b05ad9ec5a85e744994a5a5ea331191`.
- START-HERE.md blob `91a0e14dd24ff72874bbedf58962e0e8c14c444e`: fully inspected.
- README.md blob `bd94e5a896bcc905af65ca5659e533eee854b46f`: fully inspected in initial assignment.
- ENGINEERING-GUARDRAILS.md blob `7a6a174eea85b05152f477389c8d80a6e1eef406`: 3,198 lines; fully inspected in bounded contiguous ranges, 1–40 in prior continuation and 41–3198 in this continuation.
- At the same pinned Engineering revision, fully inspected STANDARDS/AI-ASSISTED-ENGINEERING.md (12ce40b), DSP-GUIDELINES.md (0307c6c), PROFESSIONAL-PLUGIN-BEHAVIOR.md (d9c696e), GUI-GUIDELINES.md (556fdbf), REPOSITORY-WORKFLOW.md (e355324), SOURCE-BASELINE-GATE.md (47a7ba3), BRANDING.md (0a8f374). Remaining applicable standards, QA, RESEARCH, ROADMAP and current Branding source: NOT READ. Complete before product implementation.

Applicable rules from inspected material: challenge architecture and reuse proven components; preserve every approved control and verify the full parameter-to-audio path; define coherent rollback on invalid resource loads; no file/cleanup work in realtime processing; distinguish scoped evidence from full qualification. Mandatory gate is INCOMPLETE. No product implementation or CI was started in this continuation.

## Next

Continue the reading checkpoint; then create the version development branch, establish the native adapter lifecycle and typed metadata/preset tests, verify dynamic rack processing and automation identity, then implement the compact GUI from the updated README. No additional downloads or installations on the owner's music computer without need. Do not copy private evidence or proprietary binary/preset payloads to the public repository or CI.
