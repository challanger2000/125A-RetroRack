# 125A MDA RetroRack V1.0

A collection of 35 classic mda audio effects by Paul Kellett, integrated into a single stereo VST3 rack by 125A Systems.

**Requirements:** Windows x64, VST3-compatible DAW, stereo 32-bit floating-point audio, project sample rate 44.1–96 kHz. Rates below 44.1 kHz or above 96 kHz (including 176.4/192 kHz) are not supported. The Microsoft Visual C++ x64 runtime may be required: https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist/

**Installation:** Close your DAW. Extract the entire `125A MDA RetroRack.vst3` folder into `C:\Program Files\Common Files\VST3`. Administrator permissions may be needed. Replace an earlier copy instead of installing duplicates. Restart your DAW and rescan plugins if necessary.

**Use:** Add Effect adds a module. Drag the six-dot grip to the left of its name onto another module to move it, Bypass disables its processing and Remove removes it. Master Mix blends the rack with the input; Output Trim adjusts output attenuation. The peak indicator is not a limiter; reduce levels before monitoring. Save Rack and Load Rack use .mdarack files and preserve the complete rack. Ctrl-click a control to reset its value. Preset menus restore defaults, offer original factory programs where available and save/load .mdafx parameter presets for one effect. Recorder actions and PCM are not part of .mdafx presets; save the complete rack or DAW project instead. The effect preset save command does not overwrite existing files.

**Legacy behaviour:** The original MDA algorithms and control ranges are retained except documented reliability corrections. Ambience (Reverb) crossfades live room-size changes. Tracker processes pitch from the left input, preserves the left channel and generates its effect on the right; use stereo routing. Delay and DubDelay are not tempo-synchronised. Large chains, especially many simultaneous TalkBox stages with very small buffers at 96 kHz, may require larger audio buffers.

**Credits:** Original mda DSP by Paul Kellett (MIT). VST3 rack integration and GUI by 125A Systems. See included license and dependency notices for attribution.

Version 1.0.0. The plugin itself does not require online activation.
