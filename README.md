# 125A RetroRack

Experimental Windows x64 VST3 audio effect rack using C++ and JUCE.

## Status

Private development candidate v0.1.9 (multiwriter and dense-queue corrections following the independent V0.1.7 re-audit); no final release. V0.1.8 native client and scoped original regressions passed, but competing writer counterexample reproduced. V0.1.9 local portable/core checks passed; native qualification outstanding. Provisional capacity 12 modules, not a real-time guarantee. 144 fixed host automation lanes with explicit assignments and permanent retirement of deleted identities; VST3 piecewise-linear curves are sampled at original DSP 64-frame input boundaries; global and lane values use one versioned host bus. Legacy larger project bytes are preserved if recall cannot be activated. See the development handoff for exact evidence and remaining gates.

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

## Next technical gates

Complete current engineering mandatory reading before implementation. Verify typed parameter and preset mapping (including sparse legacy presets, conflicting enumeration metadata, trigger controls and differing reset versus construction values), native module lifecycle, fixed/variable block handling, tempo, independent instances, realtime resource behavior, automation identity and recall. Reuse existing Test Lab infrastructure where it fits; validate the real product rather than treating static binary observations as functional approval.
