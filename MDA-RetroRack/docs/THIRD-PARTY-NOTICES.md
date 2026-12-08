# Third-party notices

## mda VST plug-ins, MIT

The original DSP implementations are copyright (c) 2008 Paul Kellett. See
[the bundled license](../research/portable-pilot/LICENSE-mda.txt) and the
[pinned source and blob manifest](UPSTREAM-RESEARCH.md). The Steinberg sample
SDK revision is `586dc5e6c8012c3e4b01c79389375cbe96bdb1da`. No VST2 SDK
code is used by this target. The MIRROR-LICENSE file covers the separately
pinned VST2-source mirror by Shane Dunne.

## JUCE and VST3

JUCE is pinned to `dabd5ad13cd869cba41046947fffc8e5ce5cd662`. The JUCE
framework is dual-licensed under AGPLv3 or the applicable JUCE commercial
license. Public binary distribution depends on satisfying the applicable
terms. No commercial entitlement is asserted in this repository. The VST3
SDK bundled by JUCE is licensed under MIT. Include the exact dependency
license notices when packaging an authorized test build.


## Bundled graphics and compression dependencies

The JUCE-based implementation includes Independent JPEG Group software.
The pinned JUCE sources include the IJG README and the JUCE-specific
libjpeg change description, PNG Reference Library license, zlib license
and README, HarfBuzz Old MIT notice and SheenBidi Apache 2.0 license.
The pinned JUCE license index also identifies the PreSonus extension
interfaces as public domain. These acknowledgements are not a claim that
every source-file attribution has been reviewed.

The Windows VST3 target's declared JUCE module dependencies include
audio processors/headless, audio basics, GUI extra/basics, graphics,
events, data structures and core. The build does not target AAX, AU,
ASIO driver integration, LV2 or the JUCE examples. The actual compiled
dependency/feature inventory still needs to be checked against the
final distributable binary. Using ASIO in the DAW does not imply the
plugin links the ASIO SDK.

Run the staging tool from the exact clean pinned JUCE checkout:

```powershell
python MDA-RetroRack/tests/stage_dependency_notices.py C:/deps/JUCE C:/stage/DEPENDENCY-NOTICES
```

All twelve expected file paths and Git blob identities have been
independently resolved from the complete pinned JUCE repository tree.
The tool verifies the checkout and writes canonical Git blob contents
rather than line-ending-transformed working-tree copies. Its manifest
records the byte hashes of the staged files. Actual staging execution,
full attribution completeness, branding assets and legal authorization
remain separate release requirements. Do not copy fonts or private
branding source trees into a public build.



## Measured staging and licensing boundary — 2026-12-06

The exact pinned JUCE CMake project declares version 8.0.17. Its LICENSE.md
references the [JUCE 8 EULA](https://juce.com/legal/juce-8-licence/), not JUCE 9.
The current official EULA sections 1.2–1.2.1 list a free perpetual Starter tier
up to USD 20,000 in the preceding 12 months. For a natural person or unincorporated
business, the calculation covers all JUCE-related receipts and funding, including
indirect sources; a separate legal entity must use its wider total revenue and
funding including affiliates. Sections 1.5–1.10 establish owner and seat obligations
and allow distribution under a compliant licence. Compilation/test-only computers
or services do not require additional seats (1.7). This is an eligibility review,
not confirmation of the owner's personal entitlement or acceptance. Do not select
AGPL or assert commercial authorisation on the owner's behalf.

Windows runs 47665078336 and 47668470892 verified staging of the twelve known
canonical notice files, including negative byte-comparison checks. W7 actual
compilation logs confirm the declared JUCE module groups plus the plugin client.
They list ARA/LV2 and AAX client translation units; pinned upstream sources guard
the actual implementations by JUCE_INTERNAL_HAS_LV2, ARA enable flags and
JucePlugin_Build_AAX. Translation unit presence alone does not establish linked
SDK use. Full compiled macro/link/PE dependency inventory and clean-machine
runtime validation remain unverified. No public binary package has been produced.


## W25 actual binary inventory — 2026-12-08

Run [47967959539](https://github.com/challanger2000/125A-RetroRack/actions/runs/47967959539) verified 12 notice files and actual Release compiler definitions and PE imports/exports for the exact module SHA256 1ecdd326965d600b974e95bcf746712f7e7a1b590d4060292b1be7959c601210. VST3 enabled, all other plugin formats and ARA disabled, web browser/curl disabled. PE32+ x64 DLL, three expected exports, 29 direct import entries comprising Windows system graphics/UI/core libraries and Microsoft VC++ runtime (MSVCP140, VCRUNTIME140, VCRUNTIME140_1) / UCRT API sets; no additional external DSP DLL in direct imports. No delay import directory. Full list in SELF-AUDIT. This confirms compiled candidate scope; not proof of all static or runtime-loaded dependencies, attribution completeness, or clean-machine functionality. A compatible x64 Microsoft VC++ runtime must be available on the target. No public binary package, entitlement approval or actual clean-machine test.


## Dependency attribution boundary — 2026-12-08

The actual W26 build definitions and pinned host-format guards confirm that the LV2 hosting support libraries are disabled, despite compilation of their guarded translation unit. HarfBuzz's compiled amalgamation includes the Unicode 16.0.0-derived character database table (pinned hb-ucd-table.hh 8731a0bcf8d725b124dc0649a115e44c06c85b01). The twelve canonical notice files are not proof of complete data or per-file attribution. Resolve the appropriate Unicode data notice (https://www.unicode.org/versions/Unicode16.0.0/ and https://www.unicode.org/copyright.html) and all relevant HarfBuzz file-specific notices before asserting complete attribution. This does not select a license or attest entitlement. The staging and private-package verification now share the exact canonical notice-path/blob inventory, and the production verifier rejects substituted names or content even if the package's own manifest hashes agree. No additional public binary or license approval.
