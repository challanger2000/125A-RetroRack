# 125A RetroRack

Experimental Windows x64 VST3 audio effect rack using C++ and JUCE.

## Status

Project initialization. No plugin build or release is available yet.

## Design targets

- Eight configurable stereo effect slots with serial routing and individual bypass.
- Effect-specific parameter controls, host automation, and complete state recall.
- Local preset management and global wet/dry control.
- Independent operation without a sampler host.

## Local dependencies

Third-party proprietary runtime modules, installers, factory presets and private test fixtures are not part of this repository. Store authorized local assets under `private/`. Do not upload them to public CI, artifacts, releases or Git history. Public tests must use independently created fixtures or test doubles.

Initial engineering focus: verify runtime module compatibility, lifecycle, audio processing and parameter mapping before developing the rack UI. No claim of compatibility or QA completion is made here.
