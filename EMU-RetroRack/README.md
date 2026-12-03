# 125A RetroRack

**Version 1.0** · Windows x64 · VST3 audio effect rack · 125A Systems

RetroRack combines 23 original E-MU effects in a freely arranged, scrollable effect chain.

## Features
- Add effects, reorder by dragging their handles, bypass, collapse or remove individual modules.
- Original parameter ranges and factory presets where available; previous/next preset navigation and edited-preset indicator.
- Global Master Mix, chain save/load (.rrchain), project recall and assignable DAW automation.
- Continuous corner resizing. Original effect processing at 44.1, 48 and 96 kHz; other rates use the reported 64-sample delayed-dry fallback.

## Installation
Close the host, extract the package and copy the complete `125A RetroRack.vst3` bundle to `C:\Program Files\Common Files\VST3\`. Scan for VST3 effects in the host. Do not copy just the inner binary or modify the Contents/Resources directory.

The complete package is assembled separately from authorized local resources. Public source builds and CI artifacts contain only the generic client, not the original proprietary engine/resources. This repository does not grant redistribution rights to third-party assets. The complete package must retain the exact engine, reset companion, packed original effects and logo in Resources.

## Development and release

Current V1.0 private package: `125A-RetroRack-V1.0-Windows-x64-FINAL.zip`. See [CURRENT.md](CURRENT.md) for the accepted shutdown correction, exact source/build/package identity and evidence scope. Main is the current private reference; [historical candidate records](docs/HISTORY-V1.0-PRE-SHUTDOWN-ACCEPTANCE.md), [development handoff](docs/DEVELOPMENT-HANDOFF.md) and [research](docs/research) are separate. Internal version 1.0.0. Public redistribution approval and independent full audit remain unverified.