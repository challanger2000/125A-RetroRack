# W27 consolidated native evidence — 2026-12-08

Product candidate: `ad2822fa40d709338bf5c4b29f583596589fd7f0`. Actual build commit: `5d00c64754f0e6cea4cbd099a9644f3bf4410d3c` (only the workflow differs from the product candidate, verified by comparison of complete Git blob trees). [Run 47991709937](https://github.com/challanger2000/125A-RetroRack/actions/runs/47991709937), job 147225267409. Module SHA-256 `52ff775b46bbb6665973a55e7dfce7633332ab37ea8858cf2f696ee27f67b416` independently matched in PE inventory, public host, Tester/Validator and real SDK stream output.

## Actual results

| Check | Result |
|---|---|
| SA40 VST3 factory | PASS: 6 valid requests, 21 rejected invalid requests, unchanged metadata |
| VST3 parameter identity | PASS: native host constructor requires exactly 451 parameters, verifies every expected stable ID and uniqueness; all 32 modes passed |
| Native host modes | 32/32, all unique, exit 0 |
| Native GUI modes | 6/6, all unique, exit 0 |
| Portable regressions | W24 126/126 retained by verified unchanged-input guard; not rerun |
| Dependency pin guard | PASS |
| Canonical dependency notices | 366 verified files; 4 positive and 8 negative byte controls PASS |
| Package verification self-test | 2 valid synthetic archives, 28 rejected fixtures PASS |
| Official Validator | 47 PASS / 0 FAIL |
| 125A Tester | 43 PASS / 3 WARNING / 0 FAIL; positive and negative controls 51/0/0 and 30/0/29 |
| Real SDK file streams | 16 accepted, 32 rejected; exact state and audio PASS |
| Practical timing | 31 profiles, 15,500 callbacks, 0 deadline misses |
| Diagnostic timing | 86 profiles, 43,000 callbacks, 11 deadline misses, all in 12 live TalkBoxes at 96 kHz / 64 samples with automation |

The strict Tester gate reports overall workflow FAILURE solely for three warnings associated with intentionally unsupported 192 kHz: 0/10 setup combinations at 192 kHz; overall 40/50; actual 32-bit processing 15 accepted profiles / 5 setup rejections / 0 processing failures. No gate waiver. No public binary package was generated.

SA40 and the expanded notice/package verification native qualification are CLOSED. Previously tested product code is unchanged by this evidence checkpoint. No additional build is justified solely to repeat these results.

## Relevant dependency paths examined since W26

The exact JUCE pin was retained. Reviewed SmoothedValue reset, target and skip (b2412a0ba321289560b6adb185a8890bcdf8bd43); AudioSampleBuffer channel access (ffddd41d6ba724fa6473c8b1457189cd09f3a4f2); ScopedNoDenormals register save/restore (c9e035dc5ed5ab4162fc0033313b849ad066d7a2); MemoryBlock allocation/copy/move (5fc252231702fc5ebd598dfc35760cdcbbf248fe), throwing HeapBlock allocation (f663143ca5509bf5c42d0750f09198adcce7b92e), MemoryInputStream bounded read (fc9be89a1d5f2587f9934496ab309eb248e74f6a), InputStream scalar decoding (e33f11326fbfeaeaa089bc701348a4ace6e5e106), NormalisableRange mapping (a076cf99220ab17ffb54d50d22152a371266844e). Compared these interfaces to actual MDA stereo buffer handling, scalar decoding, declared configuration lengths, finite/range checks and CRC handling. No additional confirmed product defect from these scoped reads. W27 native tests support the relevant paths. This is not a claim that every transitive framework source file has been independently audited.

## Limits

Self-audit remains open for remaining applicable external dependency semantic/attribution reconciliation. HarfBuzz file preservation and Unicode attribution supplement have been staged/verified, but entitlement and complete third-party attribution are not certified. Physical Studio Pro/ASIO/GUI use, musical listening, clean-machine installation and actual authorized package verification remain unperformed. The independent Codex audit has not occurred. Do not equate the completed native correction qualification with completion of the full self-audit.


## W27 dependency scope reconciliation (follow-up, no new build)

Exact Windows logs were compared against the non-truncated 5,014-entry JUCE tree and its 17-entry framework dependency index (LICENSE.md blob c8a384e8c70dd5dbef64f5b476f64a9896a04871). Both compiled product projects report the same ten enabled JUCE modules. Only VST3 is enabled; ARA, browser and curl disabled. The 29 direct PE dependencies are Windows system libraries/API sets and MSVC/UCRT, with no external DSP DLL in that import table. Three VST3 exports. This does not certify dynamically loaded Windows DLLs or transitive machine installation.

| Indexed third-party family | W27 product disposition | Attribution |
|---|---|---|
| VST3 | applicable | four identical canonical MIT licence files |
| pslextensions | applicable/conservatively retained | public-domain PreSonus attribution confirmed in header |
| jpeglib | applicable; graphics loader includes bundled code | pinned IJG README and JUCE change note |
| pnglib | applicable; graphics loader includes bundled code | pinned PNG licence; JUCE changes documented below |
| zlib | applicable/conservatively retained | pinned licence and README |
| HarfBuzz | applicable; native compilation and unity source inclusion | all 355 original source/licence blobs preserved |
| SheenBidi | applicable; native compilation and unity source inclusion | Apache 2.0 licence, author notice below |
| AudioUnitSDK, Oboe, FLAC, GLEW (Mesa/Khronos), Ogg Vorbis, CHOC (QuickJS), LV2, AAX, Box2D, ASIO | excluded from this Windows VST3 product by disabled format/platform/module selection; LV2/AAX guarded units are not evidence of enabled implementation | no claim about separate tools or upstream checkout redistribution |

Seven applicable indexed families and ten excluded families (17 list entries, counting GLEW and CHOC subdependencies as part of their respective list entries). No unidentified indexed dependency left without a disposition. Unicode is an additional generated-data attribution, not an extra linked DLL. Published Unicode 16.0.0 UCD ReadMe (https://www.unicode.org/Public/16.0.0/ucd/ReadMe.txt) retrieved and verified date 2024-08-25, copyright 2024 Unicode, Inc.; the repository template is not the published ReadMe. SheenBidi source header identifies Copyright (C) 2014-2025 Muhammad Tayyab Akram, Apache-2.0. Its generated BidiTypeLookup table and JUCE's own generated Unicode table are conservatively covered by the accompanying Unicode notice, without asserting a generator version not established by the source.

### Direct functional interface review

- Preset transaction: read relevant implementations in pinned TemporaryFile.cpp (4639e0c3188cc619d21dddfe0fb3b37261c65a4c), FileOutputStream.cpp (ecbd1b06da5712a9a79fa473b394f4629f32e274), Files_windows.cpp (5b342ceadb1fca5b15e5fa8b2ca484e8024864ec). Direct write status and exact byte count, FlushFileBuffers failure status, closed stream, verified reread and same-directory replacement align with RackPresetFile.hpp. Replacement retries occur only off the audio thread. W27 save-path and state rollback results retained. Power-loss durability, external concurrent filesystem modification and actual native interactive file dialog are not proven by this.
- Dialog lifecycle: FileChooser.cpp (0cda08a6f7792cb38338184931c4b4724e1e4359) clears callbacks on destruction and exchanges the callback before completion. Windows native chooser (76f739138137775f1fb6397784add532129f63a9) propagates the overwrite warning to FOS_OVERWRITEPROMPT; Component SafePointer (03dceeab438290939ad2d3e858a8e32debb71f8d) uses WeakReference. These support the editor's exact-path and stale-lifetime handling, but are scoped source observations, not interactive OS-dialog execution.

No new confirmed product defect or DSP change. The indexed dependency disposition is complete for the declared product configuration; this is not full upstream semantic or legal certification. Remaining external semantic audit scope concerns actually used GUI framework control/event/message-loop paths and linked static implementation attribution beyond the indexed family inventory. Actual physical DAW/ASIO/GUI/listening, clean machine, authorized final package, and independent Codex review remain separate unperformed gates. The 125A completion contract prevents a FULL AUDIT claim until required evidence exists.


## GUI framework interface reconciliation — W27 follow-up

Product Editor.cpp (1d7a87cb0a9d45d4b550f8fa36a10974a70b8726) was read in full. Relevant pinned JUCE implementation ranges were inspected (not every method of each upstream class). The following table distinguishes source contracts from W27 actual evidence.

| Used interface | Pinned source / scoped observation | Actual W27 evidence and limitation |
|---|---|---|
| Slider percent/trim text, knob drag, Ctrl-reset, wheel, accessibility value | Slider.cpp d3a9b81dd6b8e935c513b1c6fcc55145fc29dab6: setValue, notification dispatch, textChanged, drag callbacks, mouse wheel, text conversion and accessibility setter. Default sendChangeOnlyOnRelease=false; single rotary edits and text commits dispatch synchronously; dontSendNotification skips value callback. MDA ends its own gesture before destruction. | Reset 2 cases, one begin/end/change each, malformed text rejects without changing state; 35 effects, 211 lanes, 422 edits, 189900 other-lane checks. Actual OS keyboard focus and accessibility input not executed. |
| Toggle and ordinary buttons | Button.cpp 102e50c3187d3b89fa708caf1f9d442f7005e59b: toggle state transition precedes onClick; dontSendNotification suppresses click callback; synchronous dispatch protected by deletion watcher. MDA uses epoch-checked mutations and silent synchronization. | GUI findings/coverage PASS; physical mouse/keyboard and arbitrary reentrant host UI behavior unverified. |
| Editor timer and teardown | Timer.cpp ce45c31faaffe60ac7452b9b133a539265c62f52: timer thread posts message; callback dispatched from message system; stopTimer removes registered timer. MDA stops timer before detaching viewport. Correctness assumes normal GUI-thread lifetime, not arbitrary cross-thread editor destruction. | Native editor 10 attach/remove cycles with 1119 stereo callbacks PASS. Physical DAW event loop not exercised. |
| Popup, add-effect, asynchronous file dialog | PopupMenu.cpp a21389471807042358c3fb27aea8df0387121d4c: async modal callback wrapper; previously reviewed FileChooser completion and weak-component references. MDA additionally captures epoch and validates selection. | Direct GUI add/mapping and save-path tests passed; actual native menu selection, dismissal and file chooser input are not equivalent to direct component invocations. |
| Scroll, ownership and resizing | Viewport.cpp dfa8ae61b21fd07fbdfddbb34b007124f0e494c0: non-owning viewed component detached without deletion; AudioProcessorEditor.cpp bcfff6edf01738b2fa41990f2ddd7fe6ebcf8f46 and ComponentBoundsConstrainer.cpp 5092f53b8adf623f2a4f93fde2ebc03c6e2da466: corner, resize bounds and aspect-ratio contract. | 35 layout scenes, 280 buttons, 281 fields PASS. Actual Studio Pro mouse hit testing, per-monitor DPI and host resize interaction NOT RUN. |
| Graphics/logo and meter | W27 compiled graphics/Direct2D dependencies; previous resource and layout review. Canvas uses bundle-relative SVG and 1 MiB size bound; meter path updates on GUI timer. | Resource 3 denials/3 controls/final used 0; meter-882 PASS; two native fixture snapshots at 920x600. Snapshot is not physical DAW GUI or verified branded final bundle. |

Specific remaining UI hypothesis, not a confirmed regression: pinned Slider::setValue hides/discards an in-progress text editor when a different value arrives. MDA timer synchronizes values unless the slider mouse button is down. Concurrent host automation may therefore cancel manual text entry before commit. No native OS interaction test or user-approved arbitration policy for this case; keep existing host-authority behavior pending actual DAW evidence instead of introducing speculative GUI changes. The W27 fixtures explicitly do not assert OS focus/key delivery. Do not count this as an executed negative or a product FAIL.

Unicode release attribution was actually re-opened at https://www.unicode.org/Public/16.0.0/ucd/ReadMe.txt and confirmed (date 2024-08-25; Unicode 16.0.0; copyright 2024). The prior repository template alone would not have established the date.

### Current practical disposition

Direct, application-used external GUI interface review above is recorded. No new confirmed product fault and no code change from this pass. No justification to repeatedly rebuild the exact same candidate or audit unused OS/platform modules as product functionality. This does not certify every transitive library line or complete static attribution, and is not full semantic coverage under the Engineering completion contract. Outstanding actual end-to-end gates remain native Studio Pro project workflow, physical editor operation (including manual typing under automation), ASIO/real musical audio and listening, clean machine/runtime, authorized package and license, and independent Codex review. Full audit remains PARTIAL / NOT VERIFIED. W27 remains the latest native product evidence; no new tests executed in this source-only follow-up.
