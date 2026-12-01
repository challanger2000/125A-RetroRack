# 125A RetroRack — V1.0 reference

**Version 1.0 (internal 1.0.0)** · Windows x64 VST3 · 125A Systems

- Current owner-accepted private handoff: `125A-RetroRack-V1.0-Windows-x64-FINAL.zip` (5,430,386 bytes).
- SHA-256: `14504985e871b6136e6e6027da36fe87fb84d6fbcecd0b06feaa42bcb732517f`.
- Exact product source: `a7777a6576764a623b351fbd0b1ce37bf29dba24`. Native Windows build [46730531154](https://github.com/challanger2000/125A-RetroRack/actions/runs/46730531154), client artifact 15533921547 SHA-256 `2041b2704ec3b56b7169cfa738b9c3510497516668fbc8e7175dfa9c9ed96a56`. Tested inner VST3 PE SHA-256 `02e48da54de8d78aeeab4f7f374d0cf5d93f5a2239daa9b0b99d959dcd56734a`. The final ZIP is byte-identical to the accepted ShutdownFix TEST ZIP; only the outer filename changed. No rebuild.
- Complete bundle, 23 packed originals, reset and engine, logo, moduleinfo, DE/EN PDF manual. Seven files, archive CRC and exact byte comparison against the native client, tested staged PE and unchanged old resources/manual verified. Original JUCE-generated moduleinfo syntax (including trailing commas) retained. All versions 1.0.0.
- JUCE 8 remains pinned. Shutdown correction replaces process-static native tiles with editor-owned software images. No DSP, parameter, state, visual design or plugin ID changes.

## Acceptance evidence — 2026-12-01

| Gate | Result and scope |
|---|---|
| Native Windows core | 30/30 PASS |
| Native GUI, metal surface, uniform fields and fixture lifecycle | PASS |
| Independent native editor host process exit | 3/3 PASS on generic client; baseline client also exited, so CI did not reproduce original hang |
| Real original effect PCM comparison under Wine | 417/417 exact (139 each at 44.1/48/96 kHz); three 12-module offline chains PASS, all exit codes zero |
| Steinberg validator under Wine, assembled product | 47/47 PASS, exit 0 |
| Owner DAW shutdown | Owner reported Studio Pro process no longer remains in Task Manager, 20:07 UTC |
| Owner 125A Plugin Tester | Owner reported all PASS, 20:09 UTC; detailed corrected report not supplied, exact count not independently verified |
| Independent complete audit | NOT VERIFIED |
| Third-party redistribution permissions and JUCE license eligibility | NOT VERIFIED |

The reported shutdown symptom is resolved in owner testing after the targeted change. Exact internal deadlock stack was not captured. The old 1.0 build is superseded, not a current package. Private owner handoff; not public redistribution approval. Do not publish proprietary assets.

## Repository navigation

`main` is the current private V1.0 source reference after fast-forward of the documented development history. Future changes require a deliberate development branch. Historical references retained, not competing current baselines:

- `develop/v0.1.0`: c7e62fe5c433eb7d8ff1a12b0a42b9695409ebe6 (ancestor).
- `develop/v0.1.5-automation`: shutdown correction and documentation history; superseded as active development reference by main.
- `qa/wine-runtime-trixie`: b06708d193a9c7a78b649d85445d3dfa226743d7 (one unique commit, retain QA infrastructure).

Old package `125A-RetroRack-V1.0-Windows-x64.zip` SHA-256 `b948bf5e8417a630404397f93f2af518cea0c95d771f71a21596716abd6b5f34` must not be used. Historical evidence: [pre-acceptance record](docs/HISTORY-V1.0-PRE-SHUTDOWN-ACCEPTANCE.md), [development handoff](docs/DEVELOPMENT-HANDOFF.md).
