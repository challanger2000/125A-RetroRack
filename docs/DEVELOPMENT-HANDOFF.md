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
- At the same pinned Engineering revision, fully inspected STANDARDS/AI-ASSISTED-ENGINEERING.md (12ce40b), DSP-GUIDELINES.md (0307c6c), PROFESSIONAL-PLUGIN-BEHAVIOR.md (d9c696e), GUI-GUIDELINES.md (556fdbf), REPOSITORY-WORKFLOW.md (e355324), SOURCE-BASELINE-GATE.md (47a7ba3), BRANDING.md (0a8f374).
- Continuation 03: re-resolved Engineering main, unchanged at the above commit; START-HERE reread. QA/RELEASE-QA.md (fb11d2a), REALTIME-QA.md (9a15724), AUDIO-FIXTURES.md (367c478), AUDIT-COMPLETENESS-CONTRACT.md (1bb7508) inspected in full. RESEARCH/EXTERNAL-PROJECTS/BYOD.md (b7c79a1), pluginval.md (f665f5c), RESEARCH/REJECTED-APPROACHES.md (e21ea8c), OPEN-QUESTIONS.md (c7bb5ed), SOURCES.md (7dc00c3), ROADMAP/V3-CANDIDATES.md (b41bbfb) read in full. Current Branding README (22fb9f9) read. Test Lab README inspected (eb651aa). Commercial demo, marketing and unrelated DSP redesign references not applicable to this private original-module stream foundation; revisit if scope changes. Actual branding master and Knob Designer assets, JUCE dependency/license selection and proven GUI resize source are outstanding before GUI/JUCE integration.

Applicable rules from inspected material: challenge architecture and reuse proven components; preserve every approved control and verify the full parameter-to-audio path; define coherent rollback on invalid resource loads; no file/cleanup work in realtime processing; distinguish scoped evidence from full qualification. The earlier research-only checkpoint is superseded for the narrowly scoped portable stream foundation. Further framework- and GUI-specific reading is required before their implementation.

## Next

Proceed on develop/v0.1.0 from the verified stream foundation. Establish native module lifecycle, fixed-quantum control/event timing, DSP-specific latency and tails, serial rack ownership/publication, stable automation identity, state/preset tests, then compact JUCE GUI. No native Windows executor or Wine available in this continuation; native qualification remains NOT RUN. No additional downloads or installations on the owner's music computer without need. Do not copy private evidence or proprietary binary/preset payloads to the public repository or CI.

## Continuation 03 — block contract and first portable core

All 23 authorized original binaries reconstructed and SHA-256 verified against private catalog. At 48 kHz, 276/276 isolated direct renders completed with finite audio; 22 effects matched every alternative block size exactly; one effect differs from the 64-frame baseline on all ten alternatives. In 69/69 separate effect/rate comparisons at 44.1/48/96 kHz, a fixed 64-frame quantum under irregular host partitions reproduces the direct 64-frame reference byte-for-byte after removing exactly 64 samples of buffering latency. Single deterministic stereo fixture and construction settings only; not all presets or automation. Private evidence: 125A-RetroRack-Private-Research-03.zip, not committed.

Architecture decision (provisional): one shared fixed quantum for the whole serial graph, not separate buffers per effect. Alternative direct host-sized processing changes one original algorithm's output; a fixed quantum avoids that variation at a cost of 64 samples of additional reported PDC latency. Reconsider if original-host reference or native profiling contradicts this choice. Preserve original DSP instead of modifying its algorithm. Internal DSP-specific delays and tails are separate.

New portable C++23 foundation, independent of proprietary ABI: src/core/QuantumStream.hpp, tests/quantum_test.cpp, CMakeLists.txt. GNU 14.2.0 Release with NDEBUG and warnings-as-errors: CTest 2/2 (one positive PCM case and one deliberately failing oracle). Independent test-only bypass-delay mutation exited 1 with PCM mismatch. Committed file blob identities verified against local sources: 1f4702c63c63d28937d316780e9d6b90f16dacb9, 6f3753ac97d738f4341763bcf4a3e80719e86df7, 141fce24f211f738571b6970f4aa35de4415c4b4. No paid CI triggered. Not a complete rack, not a JUCE VST3, and not a native Windows compatibility or RT certificate.
