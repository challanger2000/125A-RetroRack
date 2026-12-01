# 125A RetroRack

Experimental Windows x64 VST3 audio effect rack using C++ and JUCE.

## Status

Private development candidate v0.1.17 (packed original resources; unchanged V0.1.16 DSP); no final release. Candidate native qualification pending.

Original DSP operates at 44.1, 48 and 96 kHz. At other rates the existing 64-sample delayed-dry fallback is used and the editor reports an unsupported sample rate; original effect processing is not supported there.

## Owner-approved design

- Start with an empty rack. A compact **+ Add Effect** control always follows the final module.
- Dynamically create compact, vertically stacked effect modules with their individual original controls and available presets. Scroll vertically for long chains; no eight-slot limit. Support at least ten active modules and verify realistic longer chains before choosing a documented safe resource limit.
- Signal flows in displayed order, top to bottom. Drag-and-drop reorder retains module identity, parameters and presets. Add the same effect type multiple times. No dedicated duplicate command.
- Each module: effect name, individual preset selection, bypass, collapse/expand, remove. Compact, readable controls; use appropriate typed selectors/buttons instead of forcing all values onto knobs.
- Fixed header and master area, global wet/dry, complete chain presets, continuous window resize.
- Stable automation identity and full project recall, independent of reordering. No callback-side module loading, allocation, filesystem access or blocking. Test audio continuity and failure paths during edits.
- Standalone operation without a sampler host or installed sampler application.

## Local dependencies and distribution

Third-party proprietary runtime modules, installers, factory presets, raw analysis and private test fixtures are not part of this repository. Store authorized local assets under `private/`. Do not upload them to public CI, artifacts, releases or Git history. Public tests must use independently created fixtures or test doubles. The owner's assembled package is for private use; public repository visibility is not a license to publish proprietary assets.

The private VST3 bundle must contain `RetroRackEngine.dll`, `RetroRackReset.dll` and the exact hash-pinned `RetroRack.dat` (ZIP container with all 23 unchanged original effect DLLs) under `Contents/Resources`. Install the entire outer VST3 bundle, not just its PE module. The loader verifies the container before extracting to a randomly named per-process shared temporary directory, keeps staged images read-locked while in use, and attempts cleanup after the last engine reference is released. Extraction occurs at backend construction, never in the audio callback. After an abnormal termination, temporary files may remain. This is packaging/visibility only, not encryption, copy protection, or redistribution authorization. Loose OriginalFX is only used by the synthetic fixture path.

## Next technical gates

Complete current engineering mandatory reading before implementation. Verify typed parameter and preset mapping (including sparse legacy presets, conflicting enumeration metadata, trigger controls and differing reset versus construction values), native module lifecycle, fixed/variable block handling, tempo, independent instances, realtime resource behavior, automation identity and recall. Reuse existing Test Lab infrastructure where it fits; validate the real product rather than treating static binary observations as functional approval.
