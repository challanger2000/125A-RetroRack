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
See [CURRENT.md](CURRENT.md) for the current candidate and approval status, [docs/DEVELOPMENT-HANDOFF.md](docs/DEVELOPMENT-HANDOFF.md) for historical development and evidence, and [docs/research](docs/research) for research. The 1.0 version transition changes version metadata only; parameter IDs, state schema, DSP, GUI and plugin identity remain unchanged. Version 1.0.0 is the internal semantic version. Version 1.0 native compilation, scoped private PCM regression, validator and ZIP verification completed. Independent release qualification remains pending; see CURRENT.md for exact evidence and limitations.
