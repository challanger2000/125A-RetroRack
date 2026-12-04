# Completion of the 35-effect rack inventory

Development baseline `55213dd94fca0315a0ea3053bd96e32e63b1d738`. The new rack
catalog contains all 35 FX and no instruments. Original SDK processor blobs
for BeatBox, Dynamics, RezFilter and SpecMeter match `FX-INVENTORY.csv`.
Original VST2 Looplex source matches `324b856acb4023ef2d2de4da42dffdaa9828156e`.
The SDK and mirror licenses are included with the MDA development package.

| Effect | Implementation | Evidence boundary |
| --- | --- | --- |
| BeatBox | Original detector, voice generation and levels. Per-instance Windows-format deterministic noise, no global RNG. Recording tracks valid sample length instead of clearing a whole sample array in a setter. Key preview is sample-counted. | Multi-instance, audible trigger and recording monitor tests. Original block-edge preview, capture persistence and original compiled VST3 comparison open. |
| SpecMeter | Original 13-band polyphase analysis, peak/hold, mean-square and correlation. Exact stereo pass-through. | Independent stereo/peak/RMS/correlation and high-band examples. Host read-only parameter exports and separately checked original display mapping open. |
| Looplex | Existing MIT single-owner core with typed events, bounded quantization and per-instance noise. Logical clear and dither history independent of host splits. Duration is selected by Reset. Audio capacity staged during non-audio preparation. | Recording, stereo playback and clearing in rack test. Legacy sustain/wheel MIDI supersets, captured audio persistence and original compiled comparison open. One instance reserves up to about 73 MiB at 96 kHz. |
| Dynamics | The documented negative-ratio denominator is singular at a reachable detector amplitude. For that branch use the pole-free gain `trim*(envelope/threshold)^(-ratio)`, matching gain and its log-log slope locally at the threshold. Ordinary compression, gate and limiter paths retain the original arithmetic. | Independent tests for the prior pole amplitude, unity dry, conventional gain and stereo ratio. Different curve above threshold for negative ratios, no global output limiter. Audible comparison and broader dynamics analysis open. |
| RezFilter | Reuses the existing Schur realization whose homogeneous update is nonexpanding. At coefficient 1 the original transfer is scalar feed-through for every Q. The continuation above 1 is excluded due to its negative-determinant domain and unbounded Nyquist gain near the original pole. | Targeted stationary endpoint and published alternating-coefficient counterexample. No amplitude clamp. A zero-input non-expansion bound does not establish a uniform driven-input bound. Modulated equivalence and production safety remain NOT VERIFIED. |

The initial standalone suite exercised all inherited rack adapters. The new
candidate is diagnostic. No listening at extreme settings, released plugin
status or native DAW approval follows from these tests.
