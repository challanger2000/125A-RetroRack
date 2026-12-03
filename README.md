# 125A RetroRack series

Independent VST3 products in one repository. No cross-product DSP or runtime dependencies.

| Product | Status | Source |
| --- | --- | --- |
| 125A EMU RetroRack | Existing 23-effect E-MU rack; rename pending, accepted private V1.0 preserved | [EMU-RetroRack](EMU-RetroRack/README.md) |
| 125A MDA RetroRack | Preparation only; not implemented or released | [MDA-RetroRack](MDA-RetroRack/README.md) |

Read [AGENTS.md](AGENTS.md) and [CURRENT.md](CURRENT.md) before development. Each product owns its own source, tests, resources, version, release markers and build outputs. [Shared](Shared/README.md) is reserved for verified, backend-neutral reuse; neither product currently depends on it.

EMU sources have been relocated unchanged; build with `cmake -S EMU-RetroRack -B build-emu` (portable core) or the separate native Windows workflow. No MDA executable target or automatic MDA workflow exists yet. The public repository and CI must never contain proprietary E-MU assets. This preparation branch is not an accepted release.
