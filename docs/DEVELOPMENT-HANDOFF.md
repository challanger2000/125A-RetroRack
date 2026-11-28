# Development handoff — 2026-11-28

## Research evidence (private; not release approval)

- 23/23 local static binary observation reports reconciled against the extracted module bytes and internal report digests.
- 144 typed parameter descriptors inventoried; 673/673 non-trigger set/readback/restoration comparisons matched exactly in an isolated Linux research harness. Two trigger actions still untested.
- 116/116 factory preset records associated with 18 modules by identifier; 872 supplied values read back exactly and each preset completed a finite stereo processing run at 48 kHz / 64 samples in the research harness. Five sparse legacy records require deterministic treatment; conflicting enumeration metadata must be resolved from observed behavior.
- This is not a native Windows loader or full host test, not an original-host audio comparison, not a verified realtime contract. Raw evidence, proprietary resources and research artifacts remain private, outside GitHub. Private handoff archive: `125A-RetroRack-Private-Research.zip` (conversation attachment).

## Current mandatory reading checkpoint

Engineering main resolved to `7cbe0fe66b05ad9ec5a85e744994a5a5ea331191`.
- START-HERE.md blob `91a0e14dd24ff72874bbedf58962e0e8c14c444e`: fully inspected.
- README.md blob `bd94e5a896bcc905af65ca5659e533eee854b46f`: fully inspected in initial assignment.
- ENGINEERING-GUARDRAILS.md blob `7a6a174eea85b05152f477389c8d80a6e1eef406`: 3,198 lines; verified complete, bounded inspection lines 1–40 only. Resume at 41; remaining 41–3198 NOT READ. Larger truncated output not counted.
- Relevant STANDARDS, QA, RESEARCH, ROADMAP and Branding: NOT READ for this project. Resolve immutable revisions and complete before product implementation.

Applicable rules from inspected material: challenge architecture and reuse proven components; preserve every approved control and verify the full parameter-to-audio path; define coherent rollback on invalid resource loads; no file/cleanup work in realtime processing; distinguish scoped evidence from full qualification. Mandatory gate is INCOMPLETE. No product implementation or CI was started in this continuation.

## Next

Continue the reading checkpoint; then create the version development branch, establish the native adapter lifecycle and typed metadata/preset tests, verify dynamic rack processing and automation identity, then implement the compact GUI from the updated README. No additional downloads or installations on the owner's music computer without need. Do not copy private evidence or proprietary binary/preset payloads to the public repository or CI.
