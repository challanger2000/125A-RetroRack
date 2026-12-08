# 125A MDA RetroRack V1.0 — Benutzerhinweise / User information

Windows x64 VST3. This manual describes the V1.0 release candidate. Public distribution is a separate approval step.

## Installation / Installation

Close the DAW. Extract the complete `125A MDA RetroRack.vst3` folder from the ZIP into the standard VST3 directory `C:\Program Files\Common Files\VST3` (administrator access may be required). Replace an older copy rather than installing a second copy with the same plugin identity. Restart the DAW and rescan plugins if necessary. Keep your rack presets and DAW projects separately. Do not copy only the inner DLL.

## System requirements / Systemanforderungen

- Windows x64, VST3-compatible DAW; stereo input/output, 32-bit floating-point audio processing.
- Supported project sample-rate range: 44.1–96 kHz. Explicitly tested standard rates: 44.1, 48, 88.2 and 96 kHz. 176.4 and 192 kHz are not supported. Select a supported project rate before inserting the plugin. No internal resampling is promised.
- Supported block-size profiles in the independent tester: 1–8192 samples, at the four tested rates. Actual usable realtime capacity depends on the computer, driver and rack.
- The Microsoft Visual C++ v14 x64 runtime may be required: https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist/

**Deutsch:** Unterstützter Abtastratenbereich 44,1–96 kHz; geprüft bei 44,1, 48, 88,2 und 96 kHz. Projekte mit 176,4 oder 192 kHz sowie Abtastraten unter 44,1 kHz werden nicht unterstützt. Diese Einschränkung ist beabsichtigt, kein Grund für eine automatische Änderung der historischen DSP-Algorithmen.

## Rack operation

Add, reorder, bypass and remove any of the 35 MDA effects. Drag a module using the six-dot grip to the left of its name onto another module to change its position in the signal chain. The rack preserves separate automation banks; 32 reserved banks are available, and removing an effect does not automatically recycle its automation identity. Use Master Mix to blend the rack with the unprocessed signal; Output Trim adjusts the overall output. The trim and overload indicator are not a limiter: combinations of original effects may produce high finite gain. Reduce gain before monitoring.

Save Rack writes the selected .mdarack path only. Enter that extension explicitly if the chooser does not append it. Replacing an existing rack requires a separate explicit confirmation of its exact path. If another save creates a new target before the write completes, the new file is preserved and this save fails. Select Save Rack again to confirm a replacement or choose another filename. DAW project state and rack presets preserve settings; Looplex and BeatBox recorded PCM are included in supported project-state paths. Keep backup copies of important projects and rack presets.

## Capacity

All 35 effects are retained. Extremely demanding serial chains, in particular twelve active TalkBox stages at 96 kHz with 64-sample buffers, can exceed the processing deadline. Increase the buffer or reduce simultaneous load. The published test figures are not a guarantee of ASIO performance.

## Qualification

The independent Tester may report three expected warnings about rejected 192 kHz setup. The product does not claim support for that rate. Other warnings or processing errors must be investigated. Current test evidence and remaining release gates are recorded in [the correction ledger](CODEX-CORRECTION-LEDGER.md). Native DAW/ASIO and musical acceptance, licensing and release packaging are not yet approved.

## Individual effect presets

Use the Preset button in an effect's title row. Default restores its original control settings. Factory Presets offers the named original programs for Detune, Leslie, Splitter, Thru-Zero and Vocoder. Save Preset and Load Preset use small `.mdafx` files for the selected effect type only. Existing files are not overwritten; choose a new filename to save another version. Recording/reset commands, captured audio, rack order, bypass and master settings are not included. Use Save Rack for the entire rack. SpecMeter has no adjustable parameters. Ambience (Reverb) crossfades live Size changes over 30 ms; its fixed-size DSP remains unchanged.

## Tracker and legacy behaviour

Tracker derives its pitch from the left input and outputs the original left channel plus the generated effect on the right. Use a stereo track (dual mono is sufficient) for this asymmetric effect; a mono downmix may obscure it. The original modes are sine, square, saw, ring and EQ. Delays retain their original free-running time controls without host BPM synchronisation. No new algorithms or effects have been added.
