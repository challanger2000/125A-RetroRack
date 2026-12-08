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
