# 125A RetroRack series

Independent VST3 products in one repository. No cross-product DSP or runtime dependencies.

| Product | Status | Source |
| --- | --- | --- |
| 125A EMU RetroRack | Existing 23-effect E-MU rack; rename pending, accepted private V1.0 preserved | [EMU-RetroRack](EMU-RetroRack/README.md) |
| 125A MDA RetroRack | V1.0 release candidate, 35 effects; public distribution approval pending | [MDA-RetroRack](MDA-RetroRack/README.md) |

Read [AGENTS.md](AGENTS.md) and [CURRENT.md](CURRENT.md) before development. Each product owns its own source, tests, resources, version, release markers and build outputs. [Shared](Shared/README.md) is reserved for verified, backend-neutral reuse; neither product currently depends on it.

EMU sources have been relocated unchanged; build with `cmake -S EMU-RetroRack -B build-emu` (portable core) or the separate native Windows workflow. MDA has its own Windows x64 VST3 target and cost-controlled native qualification workflow; see its product README. The public repository and CI must never contain proprietary E-MU assets. Each product's CURRENT.md distinguishes measured builds from authorized releases.
