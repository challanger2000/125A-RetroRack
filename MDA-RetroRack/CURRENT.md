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

## V1.0 qualification and close-out — 2026-12-08

- Exact Windows build: `631e6e6d9c2bdc34dd18894a3516e0907141e377`, [run 48105418642](https://github.com/challanger2000/125A-RetroRack/actions/runs/48105418642). Version 1.0.0, unchanged VST3 class identity. Targeted portable, public host, GUI, native preset and package tests passed. Official Validator 47/0; independent Tester 43 PASS / 3 expected unsupported-192-kHz WARNING / 0 FAIL. Practical gate 15,500 callbacks, zero misses; diagnostic 43,000 callbacks, 22 misses. No native ASIO measurement. Strict public release gate remains red.
- Module SHA256: `3b4207ab6dba8d30b1efc2856886c023b49921b239cd8c5afa013bfda82be5e3`.
- Internally verified original ZIP SHA256: `271b8002ec1911d48d523a437fa7c9b874c6e103821961dc72aa626ee0d44962`.
- Locally verified audience-facing package `125A-MDA-RetroRack-V1.0-Windows-x64.zip` SHA256: `27d36bb9c277260dd490e49337758956f96ed5f82296d5458339a4c9e75daacf`. ZIP CRC clean, all 374 manifest hashes matched, module byte-identical to runner archive, 26-page bilingual manual included (SHA256 `bf47bebcbd079ecab5f24446832592977fb11e0f8d06d12446d2c5acbc9c9d0d`). This is a privately delivered package, not a public release or a claim of license entitlement.
- Development closed at the owner's request. No further features or routine builds planned. Public distribution still requires licensing clearance and release approval.
- All 17 MDA development, verification and audit branch tips are preserved in [archive/mda-development-v1.0](https://github.com/challanger2000/125A-RetroRack/tree/archive/mda-development-v1.0), archive commit `0687bd64e53dc706f76b0cea349b2d34daed44f2`. Archive has identical file tree to the packaging commit; each prior tip is an explicit parent. Individual branches are eligible for removal only after checking that they still point at the recorded commits. No EMU branches or files touched.
