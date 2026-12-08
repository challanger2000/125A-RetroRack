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


## Complete HarfBuzz source-notice preservation and Unicode data attribution — 2026-12-08

The pinned JUCE tree contains exactly 355 nonempty regular HarfBuzz files (COPYING plus 354 C/C++ source/header files, 4,867,690 bytes total; no font binaries). The canonical staging inventory now preserves all of them verbatim as accompanying third-party documentation outside the VST3 bundle. This is deliberately conservative: no license comments are removed or guessed by a text-extraction heuristic. No DSP, GUI code, linked library or user-facing control is changed. Together with the other eleven existing notice files, the expected inventory is 366 paths and exact Git blob identities. All HarfBuzz entries were resolved from the non-truncated 5,014-entry tree at the exact JUCE pin. Actual staging of the expanded set and the updated package fixture have not yet been executed on the Windows runner. The package remains private-test-only and does not attest commercial entitlement, complete attribution of other dependencies, or authorize release.

### Unicode data

The compiled HarfBuzz Unicode table identifies Unicode 16.0.0 as its source; the release-specific UCD ReadMe (2024-08-25) attributes the data to Unicode, Inc. Copyright © 2024 Unicode, Inc. See [the release data notice](https://www.unicode.org/Public/16.0.0/ucd/ReadMe.txt), [Unicode 16.0.0](https://www.unicode.org/versions/Unicode16.0.0/) and [Unicode terms of use](https://www.unicode.org/copyright.html). The Unicode License v3 is reproduced below from Unicode's own unicodetools repository LICENSE blob `d7e7973c2fd6f2586a8999a69dc21e39af26be0f`, preserving its original copyright line. The separate release-specific copyright above is retained. This does not claim that ICU or the unicodetools executable is linked into MDA RetroRack.

```text
UNICODE LICENSE V3

COPYRIGHT AND PERMISSION NOTICE

Copyright © 2001-2024 Unicode, Inc.

NOTICE TO USER: Carefully read the following legal agreement. BY
DOWNLOADING, INSTALLING, COPYING OR OTHERWISE USING DATA FILES, AND/OR
SOFTWARE, YOU UNEQUIVOCALLY ACCEPT, AND AGREE TO BE BOUND BY, ALL OF THE
TERMS AND CONDITIONS OF THIS AGREEMENT. IF YOU DO NOT AGREE, DO NOT
DOWNLOAD, INSTALL, COPY, DISTRIBUTE OR USE THE DATA FILES OR SOFTWARE.

Permission is hereby granted, free of charge, to any person obtaining a
copy of data files and any associated documentation (the "Data Files") or
software and any associated documentation (the "Software") to deal in the
Data Files or Software without restriction, including without limitation
the rights to use, copy, modify, merge, publish, distribute, and/or sell
copies of the Data Files or Software, and to permit persons to whom the
Data Files or Software are furnished to do so, provided that either (a)
this copyright and permission notice appear with all copies of the Data
Files or Software, or (b) this copyright and permission notice appear in
associated Documentation.

THE DATA FILES AND SOFTWARE ARE PROVIDED "AS IS", WITHOUT WARRANTY OF ANY
KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT OF
THIRD PARTY RIGHTS.

IN NO EVENT SHALL THE COPYRIGHT HOLDER OR HOLDERS INCLUDED IN THIS NOTICE
BE LIABLE FOR ANY CLAIM, OR ANY SPECIAL INDIRECT OR CONSEQUENTIAL DAMAGES,
OR ANY DAMAGES WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS,
WHETHER IN AN ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION,
ARISING OUT OF OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THE DATA
FILES OR SOFTWARE.

Except as contained in this notice, the name of a copyright holder shall
not be used in advertising or otherwise to promote the sale, use or other
dealings in these Data Files or Software without prior written
authorization of the copyright holder.

SPDX-License-Identifier: Unicode-3.0
```


### W27 native confirmation (2026-12-08)

[Exact W27 evidence](W27-NATIVE-EVIDENCE.md) and [native run 47991709937](https://github.com/challanger2000/125A-RetroRack/actions/runs/47991709937). SA40 native 6 valid / 21 rejected PASS; actual stable identity of all 451 parameters verified; host 32/32, GUI 6/6, Validator 47/0, SDK stream 48/48, 366 canonical staged files, synthetic package 2 valid / 28 rejected PASS. W24 126/126 portable evidence retained; Tester 43/3/0, strict job FAILURE solely known 192 kHz warnings. Practical timing 15500/0; diagnostic 43000/11. Native SA40 and expanded notice/package test gap CLOSED. Remaining applicable dependency semantic/attribution reconciliation and actual DAW/listening/clean-machine/authorization/independent Codex review remain open; FULL AUDIT not declared complete. No new build.


## W27 dependency-family reconciliation

SheenBidi source copyright: Copyright (C) 2014-2025 Muhammad Tayyab Akram (Apache-2.0). JUCE's pinned `modules/juce_graphics/image_formats/pnglib/libpng_readme.txt` (blob `156a8008281cf296d86719c3a4e878e45b3fce73`) records removal of C linkage declarations to avoid symbol collisions with independent libpng copies. These are JUCE's upstream modifications, not changes made by 125A. PreSonus Plug-In Extensions: written and placed in the public domain by PreSonus Software Ltd. No affiliation or additional SDK license is asserted. The published Unicode UCD ReadMe date and copyright above were independently retrieved and verified. See W27-NATIVE-EVIDENCE.md for the actual enabled/excluded dependency-family matrix and remaining attribution/authorization limitations.
