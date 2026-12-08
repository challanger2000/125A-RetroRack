# MDA RetroRack — V1.0 release candidate (2026-12-08)

Version 1.0.0, Windows x64 VST3, 35 effects, stereo float, 44.1–96 kHz. Owner requested project close-out and a public edition. The release candidate changes version metadata, documentation and package presentation only; no DSP, GUI, class ID, automation ID or state-format changes from W32.

## Verified baseline

- Source `d21a3744e55ccb6809060db52a01ce1d0e2562ff`.
- Actual W32 runner `61f456a3543fef4b2f1ca2de8d88dd9edbd16b15`, [run 48098494320](https://github.com/challanger2000/125A-RetroRack/actions/runs/48098494320). Complete tree comparison: only the native workflow differed from the source.
- W32 module SHA256 `155ca28f85d55c5e23ff996aaf54130d07d6f7d4f56c0b6cfcf8c409cb3f650a`. W32 private ZIP SHA256 `17d3d896be09f38abc3da1ecd5f3055e0810b6bd384cbce958c9f145b237b272`; locally verified archive CRC and identity.
- W32 targeted portable tests: 144 Ambience transition cases, 52 valid / 2,408 rejected effect preset cases PASS; actual GUI 35 effects, 512 rendered dial frames, native effect preset isolation/file guard PASS; Validator 47/0; independent Tester 43 PASS / 3 expected unsupported-192-kHz WARNING / 0 FAIL; SDK stream 16 valid / 32 rejected PASS. 42 diagnostic deadline misses in 43,000 callbacks; no real ASIO measurement. Strict independent release gate remains red. W32 passed private-test package verification (378 staged files).
- Owner tested W32 in a DAW and discussed Tracker; no comprehensive owner listening/clean-machine acceptance recorded. Tracker retains original asymmetric stereo processing.

## V1.0 close-out

The versioned binary must be built and verified against its exact own factory identity and independent QA; W32 binary must never be renamed or represented as a V1.0 build. One consolidated version build only. Public edition is to contain the exact VST3, concise installation/usage notes and complete applicable third-party notices, without internal QA metadata and research clutter. Retain the full internally verified archive separately. Public distribution requires applicable JUCE 8 license entitlement/acceptance and remaining release approval; no assertion of entitlement is made. Do not change the documented rate range simply to silence warnings.

Historical checkpoints remain in the [previous current file at W32](https://github.com/challanger2000/125A-RetroRack/blob/d21a3744e55ccb6809060db52a01ce1d0e2562ff/MDA-RetroRack/CURRENT.md), [documentation index](docs/README.md), git history and recorded Actions runs. Do not delete the EMU product or unrelated branches.
