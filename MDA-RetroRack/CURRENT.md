# MDA current status — 2026-12-08

Active development branch `develop/mda-v0.1.0`, all 35 original FX integrated.
No owner-approved release or distributable package.
Owner cost guard (2026-12-07): all four MDA Actions workflows are manual-dispatch only. No individual CI runs while local DSP corrections are being batched. Functional correctness first; GUI cosmetics deferred. A run already started before this policy is separate historical evidence. Latest measured Windows
candidate: `adfa07926c270a402ab2e71a9219a27e4d69bf4c` (development source/test baseline `40619e6b94d148d75b6a79930c71083dcc3405b1`; only audit-branch trigger differs), run
[47952434153](https://github.com/challanger2000/125A-RetroRack/actions/runs/47952434153),
module SHA256 `5d11fbb6b6ef77b71d0d110e112154a9dbf8002a655f87291790ec56dad697e9`. W23 functional regression gates PASS; strict independent warning gate FAIL.

- W23: 125/125 portable MSVC, 32/32 public host, 6/6 GUI, Validator 47/47, actual SDK stream 16 positive/32 negative PASS. Three post-W22 native gaps closed. Tester 43 PASS/3 expected rate WARNING/0 FAIL. 43,000 measured callbacks / zero elapsed misses; 15,500 practical / zero misses. Not ASIO. Local 125/125 ASan/UBSan and 18/18 selected full-capacity TSan tests passed. Current consolidated requirement matrix in SELF-AUDIT. Direct CTest bodies and 16 direct test helpers subsequently reconciled; two false-positive audio assertions corrected locally. Updated native harness awaits execution; independent Codex, actual DAW/GUI, package/entitlement and separate upstream/reference review remain unverified. No sealed package and no duplicate build; no product modification. All older W22 counts below are historical.

- W19: 100/100 portable, 31/31 public host, 6/6 GUI, 47/47 Validator, 16 positive/32 negative SDK stream cases PASS. SA23/SA24 native PASS; dedicated public VocInput 48/48 PASS. SA25 RingMod stereo isolation 768/768 local exact; SA26 Limiter polarity invariance 576/576 local exact plus 576/576 aligned controls; SA27 Loudness overload chronology 384/384, SA28 Limiter overload polarity 1152/1152 and SA29 Transient polarity-invariant detection 1536/1536 local exact; SA30 Tracker singular-period guard 2880/2880 exact partition comparisons, 360/360 valid-period/ordinary controls; SA31 VocInput near-silence noise selection 5400/5400 exact partition and in-place comparisons; SA32 Leslie full delay history 19,893,600 exact chronological frames and 576/576 partition/in-place comparisons; SA33 TestTone sweep clock 144/144 exact absolute-time comparisons, 216/216 non-sweep controls; SA34 BeatBox stereo Thru Mix 1200/1200 exact mix and in-place comparisons; SA35 BeatBox finite recording/kit snapshots 36/36 local. Current W21 native regression results supersede the earlier local-only qualification status; Tracker W20 correction and revised TestTone oracle both passed.
- PASS: 32 saves during active Looplex/BeatBox recording (20,480 cold-replayed
  frames), 32 mixed recorded asset saves during automation, 12 known notice
  files staged and verified.
- SA02 same-thread callback correction: 12/12 native cases PASS. SA04 RezFilter stationary/hold portable oracle PASS (4356 cases), not full modulation qualification.
- SA05 Ambience / SA06 Degrade native W10 PASS. SA07/08 Combo native W11 PASS (112 public comparison cases). SA09/10 Tracker/Vocoder native W12 PASS (32 exact public comparisons). RezFilter oracle precision fix passed local double and extended checks; scoped native MSVC run 47712262800 PASS (64 cases). W13 consolidated native regressions PASS. Scoped Windows run 47712616668 PASS: eight full-capacity Looplex scenes, 22,106,168 exact stereo frames and 66,312,000 exact stored sample values. BeatBox and SA01/SA04 native PASS in W13. SA11/12 W14 native DSP and 52 VST3 reference cases PASS; 87/88 portable groups, obsolete rack test reference FAIL, updated reference native scoped run 47718712196 PASS. SA13–18 DeEss/Loudness/MultiBand/Round Pan/SubSynth/Transient W15 native suite PASS; SA19 Loudness history, SA20 MultiBand crossover history and SA21 Thru-Zero feedback history W16 native PASS; SA22 Stereo phase W17 native PASS; SA23 VocInput tracking W18 native PASS; SA24 local PASS only. W14 independent Tester/Validator/SDK stream NOT RUN. W13 results below/above remain historical.
- W21: 118/118 portable, 32/32 public host, 6/6 GUI, 47/47 Steinberg Validator and 16 positive/32 negative SDK stream cases PASS. W20 Tracker and TestTone failures did not recur; 272/272 original engagement scenes (248 discriminating, 24 transparent) and 36 dedicated public stereo-mix/sweep cases PASS. W20 retained as historical red-before evidence. Own FULL self-audit remains PARTIAL / NOT VERIFIED; no user test package until own audit/corrections and independent Codex audit.
- F08 Linux diagnostic fixture: PASS at db544aa; Linux is not a release target.
- W22 independent Tester: 43 PASS / 3 WARNING / 0 FAIL, only documented 192 kHz
  warnings. Strict independent gate remains failed; no sealed artifact.
- Practical timing: 15,500 callbacks, no measured deadline misses; broader
  43,000-callback W22 diagnostic 42 misses, all in 12-active-TalkBox at 96 kHz / 64 samples. Not an ASIO measurement.
- Windows x64, 32-bit sample processing, documented 44.1–96 kHz.
- NO-GO for public release: no verified JUCE entitlement, authorized branding
  in package, clean-machine package qualification, physical file chooser,
  Studio Pro/ASIO or final independent closure. Extreme TalkBox scope decision
  remains unchanged; do not extend sample rates to force a green tester report.

- W22: SA36 BeatBox original Dynamics envelope corrected and native 240/240 exact. All 122 portable regression groups, 32 public host modes, 6 GUI modes, 47 Validator tests, 16 positive/32 negative SDK stream cases PASS. Native post-W21 TestTone live-control, BeatBox capacity/preview, Dither and Shepard regressions PASS. Nonzero BeatBox Dynamics exercised through public VST3 at all four rates (maximum peak residual 5.96046448e-8 FS in this scene). W22 supersedes earlier qualification evidence. No package sealed. Own complete audit coverage, independent Codex, actual Studio Pro/ASIO/physical GUI and packaging remain outstanding.

See [correction ledger](docs/CODEX-CORRECTION-LEDGER.md),
[practical qualification](docs/PRACTICAL-QUALIFICATION.md) and
[third-party notices](docs/THIRD-PARTY-NOTICES.md) for the actual evidence.
The entries below are historical development checkpoints, not current
dispositions.

## Post-audit correction candidates

MDA-03: candidate `6388ec55daa93326a1d1ee294ffde65222895415`
adds rate rejection at the pinned JUCE VST3 setup boundary, before any
setup state is modified. Regression `fa8249146266f315378be341ad57c46b1d475900`
adds public host mode `rates`: three supported rates, eight invalid values
per rate, then verify the previously accepted setup with actual stereo PCM
and saved state. Pinned upstream wrapper blob
`40d8a747328b09dfea5b032de27774c0a5f5af2a` inspected; the replacement anchor
was checked unique and located in setupProcessing. The exact isolated rate
predicate was exercised locally using GCC 14.2.0, C++20, -O2,
-fno-fast-math: three accepted and eight rejected (including NaN, infinities
and adjacent out-of-range double values); deleting the predicate gives
negative-control exit 2. This is a predicate-only test, not a VST3 test.
Current complete plugin sources and pinned JUCE checkout unavailable locally;
direct GitHub DNS resolution fails in the local environment. Public host
test, compiled wrapper, native regression and failure handling during
prepareToPlay remain NOT RUN / NOT VERIFIED. MDA-03 stays open pending
actual binary evidence. No CI requested; EMU unchanged. MDA-01/02/04/05/06
remain open. NO-GO unchanged.

### MDA-05 — Delay checked-write candidate

Product integration candidate `146381610ed8d2d6f809b4b71d6bed05da1e1b39`.
The original Delay scans 32,768 floats per block in RackKernel::finite.
The derived adapter validates each new feedback write before storing,
latches numerical failure and retains the original defined arithmetic.
Unmodified source blob 02974f2ed28153a50f8cf382de587d97f90eb5fe is verified
against the locally supplied historical archive. Adapter and test blobs
0ab6715d27a60c5a789cfdd84fd1a8bf4dcd4bdc and
be77be4e1e21ad7ae436216d9b43cbf455ac1bd6 match the actual compiled local files.

Actual GCC 14.2.0 Release and ASan/UBSan/float-cast-overflow, each:
43,200 bit-exact stereo blocks against the unmodified extracted routine,
including live parameter changes, 3 rates, 3 block sizes, 8 scenes, final
ring states. Six signed extreme cases yield finite original immediate
output but an invalid internal write; the candidate latches, never stores
nonfinite data, and reconstruction restores processing. Removing the
checked-write condition aborts the regression (exit 134).
The historical 30-adapter rack with the same three integration edits also
passes its Delay regression: 1,200 exact direct and 1,200 recall blocks,
918 nonzero tail blocks, zero tested render/reset/prepare allocations and
allocation-failure rollback. This is not a build of the current JUCE product.

Standalone 12-Delay serial chain, 96 kHz, 200 warmup and 500 timed calls
per case, same output checksum. Unpaced kernel-only wall time in this
environment (microseconds):

| Frames | Full scan p50/p99/max | Checked write p50/p99/max |
| --- | --- | --- |
| 64 | 171.65 / 553.86 / 2806.61 | 2.10 / 4.46 / 58.50 |
| 512 | 186.14 / 591.53 / 4574.89 | 16.33 / 59.93 / 106.40 |

Not a host callback deadline qualification; no CPU affinity was fixed.
Current VST3 module, JUCE callback lock, all other long-buffer scans,
worst-case live ASIO and native tests remain NOT RUN / NOT VERIFIED.
No original DSP source modification, no output limiting, no CI request.
MDA-05 remains open.

Reproduce from MDA-RetroRack:

    g++ -std=c++20 -O2 -Wall -Wextra -Werror -Wno-unused-but-set-variable -fno-fast-math -ffp-contract=off tests/test_delay_checked_write.cpp -o test && ./test
    g++ -std=c++20 -O1 -g -Wno-unused-but-set-variable -fno-fast-math -ffp-contract=off -fsanitize=address,undefined,float-cast-overflow -fno-sanitize-recover=all -fno-omit-frame-pointer -no-pie tests/test_delay_checked_write.cpp -o san && ./san
    g++ -std=c++20 -O2 -fno-fast-math -ffp-contract=off -I src research/portable-pilot/bench_delay_checked_write.cpp -o bench && ./bench

Negative: remove the per-write isfinite condition in a temporary copy;
require a nonzero exit. Never ship this mutant.

### MDA-05 — DubDelay checked-write candidate

Product candidate `1ddfadbff4c7ceb1c13b06a73810c40a344ca9bb` replaces
the per-block scan of 323,768 floats with a checked feedback write and a
range/finite check before converting the interpolated delay index.
The derived routine retains the original defined arithmetic. Exact source
and test blobs `67048d581172724e2c91592753ca508c9e168cb9` and
`48d05344ee289f8276e6f26b430b778791b79926` match the locally compiled files.
Actual local Release and ASan/UBSan/float-cast-overflow executables each
completed 64,800 bit-exact stereo blocks, including dynamic controls,
three rates, three block sizes and eight scenarios, with identical final
ring states. Six injected state fault/latch/reset checks across three
rates. Removing the delay-index guard reproduces NaN-to-int undefined
conversion with UBSan exit 1. No assertion of full VST3 or native
realtime correctness; current integrated product not compiled locally.
MDA-05 remains open.

### MDA-05 — RePsycho checked-write candidate

Product candidate `3e2de43de004f57f54a9cdfebd083fc1c6c5c5c0` removes
per-block scans of both 22,050-sample recording buffers. Original
Batch5DSP.hpp blob 2c9478d263fe7224ba7be08ed1b2b2703d272efb matched the
local archive. All original defined arithmetic is retained; finite
stereo input and the mono sum are checked before storing. Numerical
fault latches until reconstruction. Remote adapter and test blobs
f607fd34fcf68ef69385a665abecd6d3b1cd2422 and
294472cf58c617e3aae43871d27c1fa4f4653f2b match executed local files.
GNU C++20 Release and ASan/UBSan/float-cast-overflow executables each
completed 43,200 bit-exact stereo blocks and exact final ring states,
across three rates, three block sizes, eight scenarios, live controls,
silence and six signed overflow/latch/reset cases. Removing the
mono-sum guard gives negative-control exit 134. Full current rack/VST3
build, host deadline and native regression remain NOT RUN. MDA-05 open;
no CI requested or EMU modification.

### MDA-01 — portable automation curve candidate

Commit `5fd22cb8873a36c888ee0434614d344f825c9ae1`: based on the Steinberg IParamValueQueue linear segment contract:
implicit point at sample -1 with previous value, adjacent explicit points for a
jump, and constant continuation after the final point. The separate curve cursor
does not allocate or lock and rejects malformed point offsets/values before
rendering under the immutable queue contract. It is not yet wired to JUCE.
The saved source/test blob IDs match the locally executed files (9d5561a45e5ad971a1dea311136e46d211ab866b and eaaec2681e31da59e85774b22cb8253089d9b9cf).
Release and ASan/UBSan executables rerun: each 761,234 independent affine sample
checks across 771 partition settings, plus step, piecewise, zero-frame flush,
empty and invalid queue cases. Negative replacing interpolation with the next
point value: exit 134. Product wrapper, grouped state publication, ramp/DSP
partition equivalence and realtime deadlines remain NOT VERIFIED.
The local historical archive and compiler are accessible; the pinned JUCE checkout
and complete current product sources are not locally available, and local GitHub
DNS resolution fails. MDA-01 and MDA-02 remain open. No Actions requested.

### MDA-05 — Thru-Zero checked-write candidate

The previous implementation scans both 2,048-sample rings after every
render. The new derived adapter checks the two feedback writes before
storage, validates the interpolated delay index before integer conversion,
checks both feedback states and latches faults until reconstruction.
The original finite-path arithmetic, phase reset and denormal behavior
are retained. The Processor already discards the entire scratch block
when RackKernel::finite() fails; the current integrated product has not
been executed.

Actual GCC 14.2.0 Release and ASan/UBSan/float-cast-overflow executables
each passed 43,200 bit-exact stereo blocks and exact final ring states,
three rates, three block sizes, eight scenarios, live controls and
silence. Twelve injected hidden-overflow cases (three rates, both
signs and channels) retain finite stored state, latch and recover on
reconstruction; three injected invalid interpolation-index cases latch.
Removing the checked write fails the negative control (exit 134).
Removing the index guard produces a NaN-to-int UBSan failure (exit 1).
The negative controls used the preceding equivalent 2000-sample
upper-bound variant; the final 2047 bound passed both positive suites.
The tested original ThruZero extraction is 2106 ASCII bytes, FNV-1a
a536eec8, matching the corresponding segment of repository blob
02974f2ed28153a50f8cf382de587d97f90eb5fe. The candidate and test blobs
e2a7fc0946050d391b0940152ee7ce76441a005f and
00b0d99e378c5d8e9b35be33d3f9ba22f79ec88f match the local compiled files.

Scoped unpaced 12-effect serial kernel benchmark at 96 kHz (200 warmup,
1000 measured calls, matching checksums, no fixed CPU affinity):
64 frames full scan/checked p50 32.399/6.960 us, p99 112.984/53.329 us;
512 frames p50 53.904/42.359 us, p99 200.940/134.882 us.
This exploratory microbenchmark is not host or realtime evidence.
Current complete rack build, JUCE ABI, native Windows and audio
deadlines remain NOT RUN / NOT VERIFIED. MDA-05 stays open; no new
Actions run requested. Original DSP and EMU source unchanged.

Reproduce from MDA-RetroRack:

    g++ -std=c++20 -O2 -fno-fast-math -ffp-contract=off tests/test_thruzero_checked_write.cpp -o test && ./test
    g++ -std=c++20 -O1 -g -fno-fast-math -ffp-contract=off -fsanitize=address,undefined,float-cast-overflow -fno-sanitize-recover=all -fno-omit-frame-pointer -no-pie tests/test_thruzero_checked_write.cpp -o san && ./san

### MDA-05 — Ambience checked-write candidate

Derived from the pinned MIT Batch5DSP.hpp Ambience routine (blob
2c9478d263fe7224ba7be08ed1b2b2703d272efb, exact 1966-byte struct
FNV-1a b911e2a8, verified against local extraction). The candidate checks
four allpass ring writes and validates the size before converting delay
offsets. No limiter or original finite-path arithmetic change. Faults
latch until reconstruction. Existing scratch-block discard remains in
the processor. The new adapter and regression were locally compiled
against the extracted original: Release and ASan/UBSan/float-cast-overflow
each passed 43,200 bit-exact stereo blocks and exact final ring states,
three rates, three block lengths, eight scenarios, live controls and
silence. Six extreme signed input probes and three NaN size probes passed.
Removing all four write checks fails the negative control (exit 134).
The final relative include-path version also passed Release locally.
Actual local adapter and test blob IDs: 144c117efdfa734a221e9500e179dc60b23bd37d
and 11a2aded664db7d2cc4023d2b0e3b159df6af01d.

Unpaced 12-Ambience serial kernel experiment at 96 kHz, 200 warmup and
1000 measured calls, matching checksums, no CPU affinity:
64 frames scan/checked p50 32.217/5.667 us, p99 113.384/32.647 us;
512 frames p50 52.621/31.564 us, p99 242.102/96.252 us.
Not native host deadline evidence. Integrated complete rack build and
JUCE VST3 execution remain NOT RUN. MDA-05 stays open; no new CI requested.
The earlier reading checkpoint remains on the same Engineering commit.
Original DSP and EMU unchanged.

### MDA-05 — Detune checked-write candidate

The exact local original matches pinned RackDetuneDSP.hpp blob
7aec58cca54a8448146910fe2d49f91948747796. The derived adapter validates
the physical ring write and read indices, including the inherited endpoint
wrap, and rejects invalid logical ring lengths before processing. It removes
the full 4096-float post-render ring scan and duplicate cursor preflight.
Defined legacy arithmetic and reads after a logical ring resize are preserved.
A detected error can now follow partial scratch/state writes; the candidate
latches until reconstruction and RackKernel returns false, so the existing
Processor scratch-block discard path is required. No limiter added.
Actual local Release and ASan/UBSan/float-cast-overflow executables each
passed 43,200 bit-exact stereo blocks, exact final ring and window states,
three rates, three block lengths, eight scenarios, live controls and silence.
Six signed extreme input cases and nine invalid index/length cases passed.
Removing the write check aborts the regression (exit 134); removing the
first cursor guard causes NaN-to-int UBSan failure (exit 1).
Exact tested source and test blobs: 0233c9a93d21c391063899363bf861608ec22958
and db70a989ee00bc182e58a10a97f958d59e0fdcf5.
No measured speedup claimed. Integrated rack regressions, original endpoint
oracle rerun, compiled host and real-time evidence NOT RUN. MDA-05 open.
No new CI requested. Original DSP and EMU unchanged.

### MDA-05 — Stereo checked-write candidate

The previous Stereo adapter scans 4800 floats per render block. The derived
adapter checks the mono sum before storage and validates delay offsets and
cursor state before use. The original unusual 4410 write endpoint and 4410
read modulus, phase arithmetic, and defined PCM are deliberately retained.
No limiter or change to effect controls. Numerical faults latch until
reconstruction; the existing processor scratch-block discard is required.

The source extraction matches the pinned Batch3DSP.hpp Stereo struct
(blob 935a610ec93711b69eeadb6da671afe0b1a186df, 2187 ASCII bytes,
FNV-1a 9feefd8c). Local GCC C++20 Release and ASan/UBSan/float-cast-overflow
executables each passed 43,200 bit-exact stereo blocks and exact final ring
states, three rates, three block lengths, eight scenarios, live controls,
maximum controls and silence. Twelve signed overflow/latch/reset cases and
15 invalid cursor/phase/delay cases passed. Removing both per-write checks
or removing the modulated offset check separately yields exit 134.
Exact tested source and test blobs: 539865df565ffe4499448630e3bd0086991bf88d
and 9ece40485cb153a31a48076f79f3f6e4607a1e57.
No measured speedup claimed. Current complete rack build, JUCE ABI and
native realtime qualification NOT RUN. MDA-05 remains open.
Engineering pin unchanged. No CI requested; EMU and original DSP unchanged.

### MDA-04 — Looplex recorded-content persistence primitive

The actual pinned Loop and LooplexAdapter headers were matched byte-for-byte
against the local originals. Preserve interleaved original int16 PCM and
the actual recording capacity (which may differ from the current duration
control until Reset). The new exclusive-owner view and restore operation
copy only the recorded prefix, validate the original sample rate, capacity
and stereo alignment before changing state, and require no new allocation
on restore. The proposed project recall semantics are playback from frame
zero, with record stopped and transient wheel/dither state reset; no
resampling or replay of a record trigger. These are candidate semantics,
not owner-approved final host behavior. The render arithmetic is unchanged.

Actual local GCC 14.2.0 Release and ASan/UBSan/float-cast-overflow executables
each passed nine record/restore/clear cases at 44.1/48/96 kHz (1/63/512 frames),
45 rollback cases with retained PCM and position, a full-capacity wrap
and endpoint at 8 kHz, and actual LooplexAdapter record/recall/stereo
playback at 44.1 kHz including a saved record-on control that must not
retrigger recording. The missing-copy and odd-length-validation mutants
each abort with exit 134. Local tested source/test blobs:
a9be8d7362fc0add0c6b941b51d9f58f6f153ec0,
2daf645e3218a1c3dd9998e5957eabe9e890e51b,
8bba66e8b7c150ec94f478f0b01cb6e8ade2e3bb.

This is a non-concurrent persistence primitive, NOT a host state fix.
The view is unsafe during simultaneous rendering; no audio-thread view
copy, mutex or live state inspection is authorized. The remaining MDA-04
work is coherent snapshot ownership, versioned stream serialization,
activation/reactivation, sample-rate transition policy, BeatBox recordings
and VocInput seed, followed by actual host PCM and rollback tests.
MDA-04 remains open; no new CI requested. No EMU change.

### MDA-04 — portable recorded PCM wire codec

Candidate length-delimited PCM payload: LE32 recording rate, actual capacity
in seconds, stereo frame count; then signed LE16 interleaved stereo PCM.
The enclosing future versioned project format must supply record identity,
aggregate bounds and integrity checks. Both encode and decode operate on
exclusive control-thread data only. Rejection preserves the destination.
The previous local Looplex source, adapter and test blobs matched the
product commit; previous Release and sanitizer binaries rerun successfully.

Actual GCC 14.2.0 C++20 Release (-O2, strict FP) and ASan/UBSan/float-cast-overflow
executables each passed nine actual recording/encode/decode/restore/playback
scenes at 44.1/48/96 kHz, 36 rejection/rollback cases, independent explicit
little-endian signed PCM bytes, empty-record round trips, and maximum 200-second
96 kHz stereo capacity (19,200,000 frames, 76,800,012 payload bytes).
The maximum-capacity fixture uses synthetic PCM, not a 200-second live
recording. Both deliberate endian and trailing-byte-acceptance mutants
were detected (exit 134). Tested blobs:
545ebbe83be450cf79e6d9078f075e30517fa562,
b4e2ebfeab3ca083ef91cc22ec62c1ce3eccc92c.

Not wired into host state. The existing 8192-byte project cap and stack
read buffer cannot carry audio; simply increasing them is not appropriate.
At the existing 32-bank limit, even 32 maximum 96 kHz recordings would
exceed INT_MAX before metadata. A host-integrated design must establish
aggregate size and stream contracts without truncation, preserve old
project compatibility, and obtain coherent audio snapshots without audio
callback allocation, blocking or unsafe shared memory. Allocation-failure
injection, outer CRC, host stream integration, sample-rate changes,
activation and real DAW verification remain NOT RUN. MDA-04 open.
No change to the original DSP, no EMU changes, no CI requested.

### MDA-04 — coherent concurrent recording snapshot research

A full copy in the audio callback is unsuitable (up to 76.8 MB for one
200-second, 96 kHz stereo loop). A mutex in the callback is forbidden;
a retry-only sequence counter cannot guarantee a successful long save
during continuous recording. This isolated prototype instead uses
preallocated atomic stereo frame words, a frozen copy and generation
tags for 256-frame pages. One audio owner acknowledges a serialized
control request at a boundary; the first subsequent write to a covered
page copies only that page's original data. The reader loads the live
word BEFORE the tag using sequential consistency, then uses the frozen
word if tagged for that snapshot. The tag publishes the ordinary frozen
writes; release of the snapshot precedes reuse by a later generation.
No whole-buffer copying, allocation or waiting on the audio owner.
The control-side copy allocates. The prototype doubles PCM storage,
plus tags (154.2 MB decimal at 96 kHz/200 s assuming 4-byte atomic
frame words and 8-byte atomic tags); this is a tradeoff, not a chosen
production architecture.

Actual local GCC 14.2.0 Release, ASan/UBSan and ThreadSanitizer executables
each passed 120 snapshot cases, including zero/partial page lengths,
repeated generations, forced overwrites before copying, a concurrent
writer and exact immutable snapshot and final live-word oracles. Removing
the page-publication store aborts the Release regression (exit 134).
Tested source/test blobs ee52e765730a3f76895040e2c05dc3326b7fa3df and
48088440e9473d62e1fb4d967cef179bfffc11c0.

This is research only, not a change to Looplex audio arithmetic or the
product storage. It assumes one serialized reader and one audio owner,
valid frame indices, exclusive construction/destruction, no release
during copy and no concurrent service except the owner. Cancellation,
allocation failure, generation exhaustion policy, stopped-host boundary
handoff, coherent metadata and parameters, multi-instance aggregate
memory admission, actual deadline measurements, full-capacity concurrent
snapshot and complete VST3 integration remain NOT VERIFIED. No claim
that sanitizer success proves all schedules. MDA-04 remains open.
No new CI requested; EMU unchanged.

Reproduce from MDA-RetroRack:
    g++ -std=c++20 -O2 -Wall -Wextra -Werror -pthread tests/test_pcm_snapshot.cpp -o snapshot && ./snapshot
    g++ -std=c++20 -O1 -g -pthread -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie tests/test_pcm_snapshot.cpp -o snapshot-san && ./snapshot-san
    g++ -std=c++20 -O1 -g -pthread -fsanitize=thread -no-pie tests/test_pcm_snapshot.cpp -o snapshot-tsan && ./snapshot-tsan

### MDA-04 — snapshot cancellation and full-capacity concurrent regression

The prior phase-only prototype had no cancellation path. A request can remain
unserviced when transport stops. The research storage now gives every request
a unique 62-bit identity in the atomic state word; service publishes readiness
with an exact-token CAS. A cancelled old request cannot acknowledge a new one.
The serialized control owner can cancel pending or completed requests (never
during copy) and retry; it still needs an exclusive owner at a real stopped-host
boundary. Generation exhaustion rejects a new request rather than wrapping.
Copy catches bad_alloc and preserves the output on failure; this exception path
and generation exhaustion have not been independently injected.

Actual local GCC 14.2.0 Release and ASan/UBSan runs: existing 120 snapshot
cases plus 2,000 cancellation/acknowledgement races and exact stale-ticket
rejection, followed by concurrent copy and overwrite of all 19,200,000 stereo
words (200 s at 96 kHz). Both frozen snapshot and final live words compared
against independent patterns. An intentionally unconditional acknowledgement
mutant fails with exit 134. ThreadSanitizer: existing 120 cases PASS, the full
new test was killed by the environment (NOT VERIFIED); a separate reduced
capacity variant (65,537 frames, same 2,000 race cases) completed successfully.
The old header and existing regression were verified against parent blobs
ee52e765730a3f76895040e2c05dc3326b7fa3df and
48088440e9473d62e1fb4d967cef179bfffc11c0 before modification.
New exact tested blobs 4847586020fb646b4e730339126f36cc7dbce46c and
53b1fb87574a818adb6c6d107751c6b276658ea8.

Reproduce from MDA-RetroRack using g++ -std=c++20 -O2 -Wall -Wextra -Werror
-pthread tests/test_pcm_snapshot_cancel.cpp -o snapshot-cancel, then execute.
ASan/UBSan: -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie.
TSan: -O1 -g -fsanitize=thread -no-pie; full-capacity run can require
substantial memory. The reduced run changes only the full-capacity frame
constant to 65537u. No actual host callbacks or DSP render in these tests.
No chosen production storage policy; aggregate memory admission, coherent
parameter/audio snapshot, exclusive stopped-host ownership, real-time deadline
measurements and VST3 integration remain open. No new CI, no EMU changes.
Local GitHub clone failed due to DNS; exact scoped files were reconstructed
from the connector and verified by Git blob hashes.

### MDA-04 — snapshot storage connected to Looplex DSP research candidate

Added a separate LooplexSnapshotDSP.hpp research variant of the pinned
LooplexDSP.hpp. Stereo PCM is packed in one atomic frame word.
Recording capacity is published together with length by the owner at
the snapshot boundary. Prepare and restore require quiescence and refuse
outstanding snapshots. The original Loop and production LooplexAdapter
are unchanged. During the initial tests the branch advanced to 43f8db5;
its unique cancellation-ticket protocol was retained, not overwritten.
All tests below were rerun with this reconciled source.

Actually executed locally with GCC 14.2.0: Release with strict floating
point, ASan/UBSan/float-cast-overflow, and ThreadSanitizer, each reporting
3,600 bit-exact stereo blocks and 279 snapshot comparisons with a
separate render thread, at 44.1/48/96 kHz and 1/63/512 frames. Comparison
uses the unchanged pinned original research Loop, not original plugin
binaries. Snapshots equal its pre-render recorded PCM; final PCM, position,
record status, restore playback, cancellation, full wrap and clear with
outstanding snapshot exercised. Concurrent scheduling is not forced to
overlap in every case. Both negative mutations (omitted page publication
and incorrect right-channel unpack) aborted with exit 134 in Release.

Locally verified original blob a9be8d7362fc0add0c6b941b51d9f58f6f153ec0
and reconciled storage base 4847586020fb646b4e730339126f36cc7dbce46c;
tested candidate blobs 7d9539a64759fecfe31c93396dbcb4b33c399914,
ddb4188e0af62b96c45d1f0734a0789944d8cdf7,
fc5cbf5374ed31efc9c0edead5250a6394c97ee1.

Standalone reproduction from MDA-RetroRack/research/portable-pilot:
    g++ -std=c++20 -O2 -Wall -Wextra -Werror -fno-fast-math -ffp-contract=off -pthread test_looplex_snapshot.cpp -o test && ./test
    g++ -std=c++20 -O1 -g -pthread -fno-fast-math -ffp-contract=off -fsanitize=address,undefined,float-cast-overflow -fno-sanitize-recover=all -fno-omit-frame-pointer -no-pie test_looplex_snapshot.cpp -o san && ./san
    g++ -std=c++20 -O1 -g -pthread -fsanitize=thread -no-pie test_looplex_snapshot.cpp -o tsan && ./tsan

No actual VST3 integration, host snapshot handoff, bounded memory admission,
deadline qualification, sample-rate migration, allocation failure injection,
full-duration concurrent DSP stress, adversarial request/cancel race rerun,
or full test-suite rerun in this continuation. Original DSP comparison is
scoped; no comprehensive sonic or native DAW certification. MDA-04 remains
open. Separate research candidate does not change the production plugin.
No CI requested.

### MDA-04 — additional duration-change regression

During this continuation the branch advanced to ef70f6c3a8c39f550a9961e635f7cbdd0effa269
with a similar snapshot DSP candidate. Rather than add a duplicate implementation,
the new regression was adapted to that exact current candidate and rerun.
All three local header blobs matched the repository: original Loop
a9be8d7362fc0add0c6b941b51d9f58f6f153ec0, LooplexSnapshotDSP
ddb4188e0af62b96c45d1f0734a0789944d8cdf7, PcmSnapshot
7d9539a64759fecfe31c93396dbcb4b33c399914. New test blob
6efe9942074423dd1ad0b686cc139396a3b3f216.

Actual local GCC 14.2.0 Release (C++20 O2 strict FP) and ASan/UBSan/
float-cast-overflow executables each passed 2,340 additional bit-exact
stereo blocks, 19 exact PCM snapshots, 44.1/48/96 kHz and 1/63/512 frames,
and a separate 80,001-frame render at 8 kHz crossing the full ring.
The distinguishing test captures an 11-second logical capacity, clears
to 10 seconds, forces overwrite before copy, then continues on a separate
audio thread. Saved PCM and capacity remain those of the original capture,
while a new snapshot reflects the new capacity and PCM. Restore playback
matches the unchanged research Loop. Returning a constant 10-second
snapshot duration instead of the captured metadata aborts (exit 134).
Thread overlap is not instrumented. TSan and complete suite not rerun
in this continuation. No original-plugin binary comparison or VST3
integration claim. No new production DSP code, no CI requested.
MDA-04 remains open; NO-GO unchanged.

Reproduce from MDA-RetroRack:
    g++ -std=c++20 -O2 -Wall -Wextra -Werror -fno-fast-math -ffp-contract=off -pthread tests/test_snapshot_loop.cpp -o snapshot-loop && ./snapshot-loop
    g++ -std=c++20 -O1 -g -fno-fast-math -ffp-contract=off -pthread -fsanitize=address,undefined,float-cast-overflow -fno-sanitize-recover=all -no-pie tests/test_snapshot_loop.cpp -o snapshot-loop-san && ./snapshot-loop-san

### MDA-04 — Looplex adapter integration candidate

The production development-branch LooplexAdapter now uses the previously
qualified snapshot Loop instead of the exclusive recorded-PCM view.
Existing RackKernel already constructs this adapter. Request, service,
copy, cancel and release are explicit; the service is only for the audio
owner at a boundary or a demonstrably quiescent owner. A retained instance
and serialized control reader are required. Re-preparation is rejected
while a snapshot is outstanding, even at the same sample rate. The
ordinary Reset control still clears live content without changing an
already captured snapshot. No host state or Processor change yet.

Actual local GCC 14.2.0 Release, ASan/UBSan/float-cast-overflow and
ThreadSanitizer: nine adapter lifecycle/recall scenarios, 360 exact-value
stereo blocks against the unchanged research Loop, 189 playback blocks
against saved PCM, three rates and three block sizes. Tests cover
cancellation, stopped/exclusive capture, concurrent clear and recording
with changed logical capacity, rejected preparation and restore, and
record-on recall without retriggering. Separate render thread is used;
overlap is not forced in every schedule. Removing the outstanding-snapshot
guard causes regression exit 134. The existing recorded-PCM test was
updated to use the snapshot API and rerun in Release and ASan/UBSan/
float-cast-overflow: nine record/restore/clear cases, 45 rollback cases,
full ring wrap and adapter PCM recall PASS.

Actual local tested blobs: LooplexAdapter fac90b929ce28f83311eb92527fd25cdf5315a3b,
LooplexSnapshotDSP 7640c0499fb1cba1cf411f8223243d7a826742d8,
new test 6c652eea03c8768a1302044e7938fd435b67525c,
updated test e90036cb467385fe114ad39dbbd707ec6c26ac68.
The intervening commit 44c6ca3 adds a duration-change regression;
preserved without overwriting its files.

This is an adapter candidate on the development branch, not a complete
VST3 build. Full RackKernel compilation and regression, host state
serialization, whole-graph snapshot/lifetime ownership, sample-rate
migration, aggregate memory admission and actual deadlines NOT VERIFIED.
At 96 kHz the existing 200-second maximum preallocation becomes about
154.2 MB per Looplex instance plus temporary control-copy memory; no
approval of this aggregate footprint implied. The host currently still
loses recorded content on recall/reactivation. No CI requested; EMU
unchanged. MDA-04 remains open; NO-GO unchanged.

### MDA-04 — eliminate redundant snapshot copy allocation

The production development adapter already uses LooplexSnapshotDSP. Its
control-side copy formerly allocated a packed stereo word vector and a
second unpacked PCM vector simultaneously. Both copy APIs now share the
same SC live-before-tag read path; signed LE channel bit patterns are
decoded directly into the final int16 array. The audio writer, storage
publication protocol and DSP arithmetic are unchanged. At 19,200,000
stereo frames the removed packed array is 76,800,000 bytes (76.8 MB).
This is a control-copy allocation saving, not a reduction in the
preallocated live/frozen recording storage or complete project footprint.

Actual local GCC 14.2.0 Release and ASan/UBSan each passed seven direct
copy sizes (0, 1, 255, 256, 257, 65,537 and 19,200,000 stereo frames),
forced pre-copy overwrite and separate writer thread, independent signed
PCM and final live-word oracles, and exact metadata. Injected allocation
failure in all six nonempty storage cases and the actual Loop copy
retains old destination and metadata; retry succeeds. Allocation counting
confirms exactly one final PCM allocation for nonempty copies and zero
for empty copies. The actual Loop API is additionally checked. Reverting
only the Loop to its former two-allocation copy fails the new regression
(exit 134). Prior duration-change test rerun in Release and ASan/UBSan/
float-cast-overflow: 2,340 bit-exact stereo blocks and 19 snapshots PASS.
Thread overlap not forced in every schedule; TSan not rerun here.

Local original base hashes checked: PcmSnapshot
7d9539a64759fecfe31c93396dbcb4b33c399914, LooplexSnapshotDSP
7640c0499fb1cba1cf411f8223243d7a826742d8, reference Loop
a9be8d7362fc0add0c6b941b51d9f58f6f153ec0 and prior duration regression
6efe9942074423dd1ad0b686cc139396a3b3f216.
Exact tested new blobs:
994cc34e509f2d4d13ef4136387a613a1f0107da,
55ea739572168e2e9d411b768d5f286098c039c3,
449183251fe00b941bb0696c7f485de9d181b395.

Reproduce from MDA-RetroRack:
    g++ -std=c++20 -O2 -Wall -Wextra -Werror -Wno-mismatched-new-delete -pthread tests/test_snapshot_direct_copy.cpp -o direct-copy && ./direct-copy
    g++ -std=c++20 -O1 -g -pthread -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -no-pie tests/test_snapshot_direct_copy.cpp -o direct-copy-san && ./direct-copy-san

No full RackKernel/Windows VST3 execution, host state persistence,
aggregate memory admission, ASIO deadlines or full audit verified.
MDA-04 remains open. No CI requested; EMU unchanged.

### MDA-04 — versioned project PCM envelope candidate

The current Processor MDR1 configuration format is retained byte-for-byte.
A separate MDR2 candidate encloses it with length-delimited Looplex PCM
records keyed by the existing automation bank, one record per Looplex
row including empty recordings. The envelope validates both CRCs,
slot identity, duplicate/missing records, exact payload sizes and
recorded rate/capacity. Parsing returns borrowed views, without allocating
or decoding PCM. The existing Processor remains responsible for complete
semantic parameter validation. The caller must supply a resource budget;
aggregate lengths are bounded by the current signed-int host interface.
No policy yet selected for 32 simultaneous maximum-capacity recordings;
the codec rejects an unrepresentable size before allocating. No change
to the existing product stream or parameter IDs in this commit.

Actually executed GCC 14.2.0 Release (C++20 O2 strict FP) and
ASan/UBSan/float-cast-overflow: each 12 recording/serialization/restore/PCM
round trips at 44.1/48/96 kHz, lengths 0/1/63/512 frames, two Looplex
banks and an ordinary effect, 10,190 rejection checks (including every
truncated prefix, altered metadata with recomputed CRC, duplicate
banks, missing records and insufficient budgets), exact full 200-second
96 kHz synthetic PCM record and aggregate signed-int limit. The older
MDR1 structural/CRC format is recognized. Independent bitwise CRC and
standard CRC32 check vector agree. Removing the outer CRC validation
aborts the negative regression (exit 134).
Reconstructed exact local dependencies verified by Git blob hashes:
LooplexDSP a9be8d7362fc0add0c6b941b51d9f58f6f153ec0 and RecordedPcmWire
545ebbe83be450cf79e6d9078f075e30517fa562.
New tested blobs f06d1252b4e984b540d45dbe69fb24813c547024 and
79577d64aaf3df6d03228a550cfdfb3395b6fb66.

Candidate only; no actual Processor integration, native host stream,
coherent parameter/PCM ownership, sample-rate conversion, production
aggregate admission policy or full VST3 regression verified. Structural
legacy acceptance is not a DAW compatibility test. The synthetic
full-capacity fixture is not a live 200-second recording. Direct
GitHub clone was unavailable (DNS); scoped files reconstructed from
connector. No CI requested, no EMU changes. MDA-04 remains open.

Reproduce from MDA-RetroRack:
    g++ -std=c++20 -O2 -Wall -Wextra -Werror -fno-fast-math -ffp-contract=off tests/test_project_pcm_records.cpp -o project-pcm && ./project-pcm
    g++ -std=c++20 -O1 -g -fsanitize=address,undefined,float-cast-overflow -fno-sanitize-recover=all -fno-omit-frame-pointer -no-pie -fno-fast-math -ffp-contract=off tests/test_project_pcm_records.cpp -o project-pcm-san && ./project-pcm-san

### MDA-04 — adapter-to-project PCM bridge

A fixed-capacity capture group acquires the actual LooplexAdapter snapshots
at a single externally owned audio boundary. It rolls back only its own
requests on failure. A serialized control reader can inspect the captured
length and duration and check the encoded size budget before PCM allocation.
Bank identity, rather than row order, determines the destination. A separate
helper restores decoded PCM into an already prepared, unpublished adapter
after configuration and finishRecall. The caller must retain all instances,
publish boundary completion, and discard the whole staged graph on failure.
The budget bounds encoded bytes, NOT the total retained/temporary RAM.

Actual local GCC 14.2.0 Release (C++20 O2 strict FP) and ASan/UBSan/
float-cast-overflow executables each passed three two-instance scenarios
at 44.1/48/96 kHz: distinct stereo PCM, differing lengths, reordered
configuration, forced overwrite and separate writer thread, restore into
fresh adapters, playback of the old saved and new live signals, duplicate
identity rejection, rollback preserving a pre-existing snapshot request,
insufficient encoded-size budget, CRC rejection and legacy no-audio recall.
Swapping bank identity during encoding is detected (exit 134).
Thread overlap is not forced in every schedule. Test checks audible PCM
against independently selected constant levels, tolerance 0.0001 FS.
Exact tested blobs:
c1a938a9a17e4493ac975e2fd66a177b4829e200 (storage),
9dabd49268965296239a8adb504d079a985300a0 (Loop),
d9c8d6c9694ebbeb4387d346cc2002ca41699fc0 (adapter),
31b40b68778234c61568d426c6c65edfc2bc3fb2 (bridge),
7058a411c8b823d60fb8ad48b599583d764aaa7a (test).
Exact local base blobs verified before modification.

Reproduce from MDA-RetroRack:
    g++ -std=c++20 -O2 -Wall -Wextra -Werror -fno-fast-math -ffp-contract=off -pthread tests/test_project_loop_state.cpp -o project-loop && ./project-loop
    g++ -std=c++20 -O1 -g -pthread -fno-fast-math -ffp-contract=off -fsanitize=address,undefined,float-cast-overflow -fno-sanitize-recover=all -fno-omit-frame-pointer -no-pie tests/test_project_loop_state.cpp -o project-loop-san && ./project-loop-san

No Processor or JUCE wrapper changes. The bridge is a tested integration
component, not the host persistence fix. Whole-graph lifetime/ownership,
coherent parameter capture, stopped-host handoff, actual aggregate RAM
admission, sample-rate changes, full build and real DAW/ASIO tests remain
open. Complete source/dependency checkout unavailable locally; exact scoped
sources reconstructed and verified. TSan and full existing suite not rerun
in this continuation. No CI requested; EMU unchanged. MDA-04 remains open.

### MDA-04 — bounded project-stream transport

Added a control-thread stream transport with a caller-provided byte budget
and the signed int interface limit. Reads accept successful fragments,
preserve the existing zero-count EOF policy, reject invalid counts and
errors, and probe one byte at the exact limit to detect oversize data.
Destination changes only on successful complete read. Writes retain the
existing MDA short-success rejection contract, with checked chunks.
A partial host stream on failure is not claimed to be a committed save.
The generated VST3 wrapper now calls this component (source integration
candidate), retaining the existing 8192-byte product state limit. No
MDR2 host persistence or new aggregate memory limit is enabled yet.

Actual local GCC 14.2.0 Release and ASan/UBSan executables each passed
34 transport round trips and 77 rejection checks: seven-byte reads,
two EOF conventions, exact limits, chunk boundaries, a 76,800,012-byte
synthetic record, independent byte oracle, malformed counts/statuses,
over-budget and empty streams, simulated bad_alloc and rollback,
zero-progress and short-success writes. Accepting an oversize prefix
or allowing a single short write followed by successful completion
both fail the negative regressions (exit 134). The first repeated-short
negative was insufficient (also rejected zero progress); the oracle
was corrected to distinguish this behavior.
Exact local tested blobs 1cb11897ee6f1c0dfb1b3dfd76ca303204364c63
and ecbc79300eff5e2b3fecfaa418725360bdec05b7.
Pinned JUCE IBStream declaration reviewed (f25fd78bd296db33002e1918f33e17f5d13d7fe8),
existing PatchVst3.cmake and public host short-write test reviewed.

Reproduce from MDA-RetroRack:
    g++ -std=c++20 -O2 -Wall -Wextra -Werror tests/test_project_stream.cpp -o project-stream && ./project-stream
    g++ -std=c++20 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie tests/test_project_stream.cpp -o project-stream-san && ./project-stream-san

Full source/JUCE checkout not present; git clone fails DNS. Generated
wrapper and actual VST3 host tests NOT RUN. Tests use synthetic streams,
not a real host or actual recording. Simulated bad_alloc originates in
the reader, not a forced allocator failure in vector growth. The byte
limit is not a total RAM bound; allocation peaks, graph ownership,
snapshot handoff, sample-rate changes, aggregate admission, real-time
and actual host recall remain open. No new CI, no EMU changes.

### MDA-04 — same-rate activation must preserve Looplex audio

Processor::rebuildState previously constructed a new empty Looplex on
every prepareToPlay, even with no sample-rate change. The source candidate
now retains the existing shared Looplex instance at the same rate and
restarts its playback after all other replacement allocations succeed.
The lifecycle caller must have exclusive audio ownership. Restart
preserves the PCM and logical capacity, stops recording, resets the cursor
to frame zero and clears transient dither/wheel state, as in recorded
PCM recall. A previously high Record parameter is not a new record edge.
This is the chosen candidate lifecycle policy, pending actual host tests.
Other effect rebuild behavior is unchanged. No new serialized format is
enabled here; sample-rate-change migration remains unresolved.

Actually executed GCC 14.2.0 Release (C++20 O2 strict FP) and ASan/UBSan/
float-cast-overflow, each nine adapter restart scenes and 162 exact
playback blocks at 44.1/48/96 kHz and 1/63/512 frames. Nonconstant stereo
recordings verify the cursor restart and channel identity; recording
with unchanged high Record value does not overwrite PCM, a real off/on
edge does. Empty loop, retained snapshot, explicit Reset and fresh
project controls pass. Replacing restart with the old destructive Reset
fails (exit 134). Prior two-instance project bridge regression rerun in
Release: three scenarios PASS. Exact local base hashes checked; tested
new blobs 7ded817650c40a8cfda0bfd4d8119562e4ecb6d1,
1630db33c98f5bff519b88368b6b07e52baf698a,
b4999fe1fb15a34055a4d15d59ae0f85e25fa3c5.

A new public host test mode looplex-lifecycle records distinct stereo
PCM, deactivates/reactivates at the same rate and checks playback, then
recalls a fresh project to verify the old loop does not leak. Host
regression and Processor/RackKernel integration NOT RUN: full source
and JUCE checkout unavailable locally, direct GitHub DNS fails.
The local adapter regression does not prove the host dispatch path.
No new CI requested; EMU unchanged. MDA-04 remains open; NO-GO unchanged.
Disk/project persistence, rate-change policy, aggregate memory admission,
coherent parameter/PCM ownership and deadlines remain open.

Reproduce from MDA-RetroRack:
    g++ -std=c++20 -O2 -Wall -Wextra -Werror -fno-fast-math -ffp-contract=off -pthread tests/test_looplex_restart.cpp -o restart && ./restart
    g++ -std=c++20 -O1 -g -pthread -fno-fast-math -ffp-contract=off -fsanitize=address,undefined,float-cast-overflow -fno-sanitize-recover=all -fno-omit-frame-pointer -no-pie tests/test_looplex_restart.cpp -o restart-san && ./restart-san

### MDA-04 — preserve recorded loop duration on sample-rate migration

Control-thread-only periodic PCM conversion candidate. Keep same-rate PCM
bit-identical; at a different rate, map the whole loop onto the nearest
representable target frame count (minimum one for nonempty input). Centered
Blackman-windowed sinc with 192 taps, normalized per phase, cutoff 0.90
times the minimum of unity, physical rate ratio and rounded length ratio.
Use exact rational phases up to 1024, otherwise interpolate a phase table;
wrap the input periodically to preserve the loop seam. No new third-party
dependency or changes to the Looplex render arithmetic. The native int16
storage entails rounding and saturation; rate changes are not bit-identical.
The 0.90 cutoff and 192-tap candidate are measured choices, not a fully
qualified production SRC response. RESEARCH/RESAMPLING-OVERSAMPLING.md
reopened; a periodic offline loop conversion is not plugin oversampling.
A dependency-based resampler would require separate pinned Windows builds
and verified periodic boundary behavior. Same-rate bypass remains mandatory.

Actual local GCC 14.2.0 Release (O2 strict FP) and ASan/UBSan/
float-cast-overflow executables each passed 36 tone conversions,
45 edge/DC/length cases, nine actual adapter migrations and nine versioned
project-envelope restores across every 44.1/48/96 kHz pair, plus a
nonstandard-rate phase-interpolation case. Source PCM retained and
pre-existing capture request retained on rejected migration. Three invalid
inputs preserve output. Independent analytical stereo tone RMS relative
error <=5.70783345e-5 for tested tones 100/1k/10k/17k Hz; three selected
above-Nyquist tone alias ratios <=2.86154863e-5 (about -90.87 dB).
This is not a full passband or worst-case stopband measurement. Disabling
rate-dependent cutoff triggers exit 134. Existing nine same-rate restart
scenes (162 exact playback blocks) and three two-instance project bridge
scenes rerun in Release before the final internal SRC optimization; neither
uses the differing-rate convolution path.

Optional --full run uses a 200-second 96 kHz synthetic stereo DC recording,
converts to 8,820,000 frames at 44.1 kHz with exact DC content. Initial
generic interpolation implementation took 8.655 s, optimized exact-phase
and contiguous input path took 2.403 s in an isolated benchmark, final
committed regression --full took 2.098 s locally. No DAW or Windows
performance claim; full-duration arbitrary music and upsampling runtime
not measured. This operation must never execute in processBlock.

Exact tested local blobs: RecordedPcmRate
9fe8528cb370cd0f356ef9a7ad03c5a7011c852b, LooplexAdapter
30a9e8dec067576f77a540d2cca72a496a580a66, ProjectLoopState
39b84fbdbc4c48a3e1b68095fed3636164990fee, test
78ed2157b9f7e11a930b3009c595ce2421eed3b4. Local retained dependency
hashes checked before changes.

Processor lifecycle source candidate now migrates Looplex PCM to a new
unpublished instance when the sample rate changes; a failed conversion
does not publish the replacement graph, and existing prepare failure
leaves prepared=false. The actual Processor/JUCE build and lifecycle
host tests NOT RUN (complete checkout unavailable; GitHub direct DNS
failure). The bridge's restoreStaged supports different target rates but
the host project format is not yet enabled. Future cold recall must avoid
resampling to the default rate before the real setup is known, and avoid
avoidable repeated conversion. Aggregate memory admission, full SRC
response/real-audio qualification, live host state capture and actual DAW
recall remain open. No new CI, EMU unchanged, MDA-04 remains open.

Reproduce from MDA-RetroRack:
    g++ -std=c++20 -O2 -Wall -Wextra -Werror -fno-fast-math -ffp-contract=off -pthread tests/test_recorded_pcm_rate.cpp -o rate && ./rate --full
    g++ -std=c++20 -O1 -g -pthread -fno-fast-math -ffp-contract=off -fsanitize=address,undefined,float-cast-overflow -fno-sanitize-recover=all -fno-omit-frame-pointer -no-pie tests/test_recorded_pcm_rate.cpp -o rate-san && ./rate-san

### MDA-04 — wire up Processor save/restore candidate

The existing tested project PCM envelope and adapter are now connected to
Processor::saveProjectState and restore. Ordinary racks still emit exact
MDR1 configuration; Looplex racks emit MDR2 including per-bank PCM.
The VST3 wrapper and rack file save propagate failure, rather than write
a knowingly empty state. A cold restored Looplex is constructed at its
native recording rate until actual host activation; differing-rate
activation migrates once. Each retained instance's actual prepared rate,
rather than only the global default, determines reuse.

The fixed CaptureMailbox transfers a retained list of Looplex instances
to a single audio owner. At callback exit the owner captures the group and
reads parameter values, without heap allocation or wait in the mailbox.
Control may cancel pending work or abandon an executing request; retained
shared owners survive until cleanup acknowledgment. When the plugin is
inactive, the control owner can service the request under the lifecycle
quiescence assumption. While active, a 250 ms candidate control-thread
deadline avoids indefinite waits if the host stops calling process.
**Active but callback-idle saves can currently fail; no silent PCM loss
or successful empty save is intended.** This is a material unresolved
host-compatibility blocker, not a release policy. Existing MDA-02
coherent automation-group serialization remains open; reading all
parameters at a boundary is not proof of atomic groups or accepted versus
applied Reset/Record consistency.

Local GCC 14.2.0 Release, ASan/UBSan/float-cast-overflow and TSan each
passed 200 mailbox cases (100 completed, 50 deterministically abandoned
during execution, 50 canceled before service), exact per-bank old PCM
after overwrite, failure rollback preserving a separate request and reuse.
An omitted abandonment cleanup mutant fails (exit 134).
Release and ASan/UBSan/float-cast-overflow each passed nine cold/active
recall rate pairs, exact original PCM including a 30 kHz tone at 96 kHz,
single-conversion equivalence, legacy controls and bank rejection.
Actual tested blobs:
757be025390249d95d2ee3ed4c0f4b9ad81c85e3 (mailbox),
e9e5a0aacb24d9ba2d6df219931c7ef0016b9762 (mailbox test),
1ab9becd07a00cc1e5c4ba5af4ef66eedb70c40f (bridge),
c5aeb435d8ddf9fcee9c5b4d02cc3b0b5ffae500 (cold recall test).
Reused local exact source blobs from prior candidate verified by Git hashes.

Processor, Editor, generated JUCE wrapper changes are SOURCE CANDIDATE
ONLY, not compiled here (full pinned JUCE and product checkout absent;
GitHub DNS unavailable). Actual host dispatch, control/graph ownership,
host lifecycle quiescence, active-idle saves, real parameter/PCM coherence,
nested recall ordering, allocation failure and aggregate memory admission
remain unverified. The project size cap is now the signed int transport
limit, NOT a total RAM admission policy; before release it requires
bounded actual resource policy and end-to-end negative tests. No new
Windows build or host acceptance. No CI requested, no EMU changes.
MDA-04 remains open; NO-GO unchanged.

Reproduce from MDA-RetroRack:
    g++ -std=c++20 -O2 -Wall -Wextra -Werror -fno-fast-math -ffp-contract=off -pthread tests/test_project_capture_mailbox.cpp -o mailbox && ./mailbox
    g++ -std=c++20 -O1 -g -pthread -fsanitize=address,undefined,float-cast-overflow -fno-sanitize-recover=all -no-pie tests/test_project_capture_mailbox.cpp -o mailbox-san && ./mailbox-san
    g++ -std=c++20 -O1 -g -pthread -fsanitize=thread -no-pie tests/test_project_capture_mailbox.cpp -o mailbox-tsan && ./mailbox-tsan
    g++ -std=c++20 -O2 -Wall -Wextra -Werror -fno-fast-math -ffp-contract=off -pthread tests/test_cold_loop_recall.cpp -o cold && ./cold
    g++ -std=c++20 -O1 -g -pthread -fsanitize=address,undefined,float-cast-overflow -fno-sanitize-recover=all -no-pie tests/test_cold_loop_recall.cpp -o cold-san && ./cold-san

### MDA-04 — active but callback-idle project save candidate

The previous source candidate could time out when an active host was
not issuing process callbacks (including ordinary stopped transport).
After cancellation/cleanup of the mailbox, it now attempts a read of
atomic live PCM words and atomically published duration/length metadata.
The whole-rack audio epoch marks entry and exit of every Processor render
including bypass/zero frames and mailbox service. The control reader
accepts copied PCM only if an even epoch is unchanged through metadata,
configuration reading and independent PCM copying. A resumed callback
invalidates a conflicting observation; the existing destination remains
unchanged. No control access to mutable non-atomic DSP cursor fields,
no new callback mutex, no audio wait or allocation. The retained
allocation and rate are immutable during the save under control mutex.
The approach assumes a single audio writer and no sequence wrap during
one observation. Frozen/optimistic record preflight shares one path.

Actual GCC 14.2.0 Release, ASan/UBSan/float-cast-overflow and TSan each
passed 200 stable two-slot PCM captures, 400 deterministic rejections
(size, odd epoch, stale epoch, actual recording changes between copying
the two slots), 2,000 concurrent attempts per executable and final
stable capture. Release observed 1 stable/1,999 rejected concurrent
attempts; sanitizer runs rejected all 2,000 during the active writer.
This does not prove a continuous writer will admit an optimistic save;
that case uses the mailbox. Removing the per-copy/final epoch checks
fails the distinguishing negative regression (exit 134).
Release reruns: mailbox 200 cases, cold recall nine pairs, two-instance
bridge three scenarios, restart nine scenes/162 PCM blocks, rate
conversion 36 tone/45 edge/nine migration cases PASS.
Exact tested blobs:
7db3971c4ffc5c0e90c909f96dad68b9d428382a,
6bc89991430721948d65e97a8c58e07f029a268f,
5c0155b8b54e0d8c62651e0bb4420aa7f6b07166,
3368ab80a6b45b08af4bc6aef259959efc30376c,
e8c0712ed39d54aa398fde6239f198a6800024e5.

Native Processor/VST3 compilation and actual active-idle host save
NOT RUN. The fallback still follows the provisional 250 ms control
wait and can fail if a new callback overlaps capture. The epoch guards
audio PCM, not independently accepted automation groups; MDA-02 remains
open. Actual resource admission, nested host recall, lifecycle ordering,
audio timing, full suite and DAW acceptance remain unverified. No new
CI requested; EMU unchanged. MDA-04 remains open; NO-GO unchanged.

Reproduce from MDA-RetroRack:
    g++ -std=c++20 -O2 -Wall -Wextra -Werror -fno-fast-math -ffp-contract=off -pthread tests/test_project_idle_capture.cpp -o idle && ./idle
    g++ -std=c++20 -O1 -g -pthread -fsanitize=address,undefined,float-cast-overflow -fno-sanitize-recover=all -no-pie tests/test_project_idle_capture.cpp -o idle-san && ./idle-san
    g++ -std=c++20 -O1 -g -pthread -fsanitize=thread -no-pie tests/test_project_idle_capture.cpp -o idle-tsan && ./idle-tsan

### MDA-04 — aggregate Looplex backing-array admission

Each Storage now reserves the checked byte total of the live atomic
stereo words, frozen words and page tags before allocating any of the
three arrays. A shared atomic budget counts actual Storage ownership,
including pending replacements and old instances still held by a graph
or save operation. The reservation unwinds on any constructor failure
and is released after destruction of the arrays. The audio writer and
PCM encoding are unchanged; reservation takes place off the audio path.

A **provisional development policy**, not an owner-approved release
limit, is 2 GiB of these backing arrays per loaded plugin module across
its instances. It deliberately accounts staged replacements as well as
current storage. With the tested 4/4/8-byte array element sizes, each
200-second allocation uses 70,835,632 bytes at 44.1 kHz, 77,100,000 at
48 kHz, and 154,200,000 at 96 kHz. At a single rate, before allowing
headroom for replacements, this permits 30, 27 and 13 allocations
respectively. Individual maximum recording duration remains unchanged.
The candidate limit can reject an add/recall/rate transition even when
more physical RAM is available. The final limit and failure UX remain
to be qualified. This is NOT a total RAM bound: temporary PCM and
encoded buffers, JUCE/host copies, allocator overhead and other effects
are excluded; separate modules/processes need separate accounting.

Actually executed GCC 14.2.0 Release, ASan/UBSan/float-cast-overflow
and TSan each passed seven allocation boundaries, three separately
injected real backing-array allocation failures, 50 rounds of eight
simultaneous reservations (exactly three admitted per round), actual
adapter rate-replacement rejection preserving existing PCM, retry and
shared-owner lifetime checks. The artificial budget occupier reserves
bytes without allocating a giant dummy buffer. Removing rejection on
failed acquisition triggers exit 134. Release reruns of six current
Looplex regressions: restart (9 scenes/162 blocks), project loop bridge
(3), mailbox (200), idle capture (200 stable/400 deterministic rejected/
2,000 concurrent attempts), cold recall (9), rate conversion (36 tones/
45 edge cases/9 migrations) all passed. Exact tested source blobs:
02bb05db49ad5d5578a64b2d27c508083a5aeee9,
5f1e4f7ffec474cb4a9c2221aaf4bbdd95a53594,
48e9767c4d008eea0a609a04eed3d079b75bfa88.
Local input blobs for Storage, Loop, adapter and bridge checked before work.

Full native Processor/JUCE checkout and Windows build not present in
this environment. Native rejection result/GUI, total memory admission,
temporary-state copies, full audit and actual DAW qualification NOT RUN.
No new CI requested; EMU unchanged. MDA-04 remains open.

Reproduce from MDA-RetroRack:
    g++ -std=c++20 -O2 -Wall -Wextra -Werror -Wno-mismatched-new-delete -fno-fast-math -ffp-contract=off -pthread tests/test_pcm_storage_budget.cpp -o budget && ./budget
    g++ -std=c++20 -O1 -g -pthread -fsanitize=address,undefined,float-cast-overflow -fno-sanitize-recover=all -no-pie tests/test_pcm_storage_budget.cpp -o budget-san && ./budget-san
    g++ -std=c++20 -O1 -g -pthread -fsanitize=thread -no-pie tests/test_pcm_storage_budget.cpp -o budget-tsan && ./budget-tsan

### MDA-04 — direct project PCM encoding

Frozen and optimistic live captures now emit their stereo words directly
as little-endian bytes into the private MDR2 staging vector. Both
record-view and direct paths share descriptor validation, exact size
measurement, envelope writing and CRC. The old intermediate array of PCM
copies is no longer allocated during project encoding. Frozen reads
retain the same sequentially consistent live-before-tag protocol.
Optimistic reads still require an unchanged whole-rack epoch through the
last copied byte. Only verified complete output is published. Audio
render arithmetic and maximum recording duration are unchanged.

Actually executed GCC 14.2.0 Release and ASan/UBSan/float-cast-overflow
each passed a 76,801,228-byte two-loop envelope (200-second 96 kHz
synthetic imported stereo recording plus 257 frames at 48 kHz), actual
DSP overwrite of the first 513 frames, exact independent byte-pattern
oracle, equality to the PCM-view encoding, frozen/live capture, exact
budget acceptance, one-byte-short rejection before allocation, and
injected allocation failure preserving old output. The encoding allocates
exactly one output vector; 76,801,028 bytes of intermediate PCM are
eliminated for this fixture. A mutant reading the overwritten live
instead of frozen words fails (exit 134). This is encoding memory
reduction, not a measured total process peak or a claim that the final
JUCE/host copies have been removed.

Release reruns: six existing Looplex regression groups (restart, bridge,
mailbox, idle capture, cold recall, rate conversion) PASS. Original
envelope test: 12 round trips, 10,190 rejections, full-duration and
aggregate signed-limit test PASS. Updated idle-capture test (same
forced change between copies, now directly into wire bytes) also
passes TSan: 200 stable, 400 deterministic rejections, 2,000 concurrent
attempts rejected, final stable capture. The actual plugin and wrapper
remain unbuilt; no real DAW or Windows memory measurements, no total
memory bound, no full audit. No CI requested; EMU unchanged.

Exact tested blobs (in path order):
PcmSnapshot e8f1fb87ee5366d9366275ad89327e85da146b83,
LooplexSnapshotDSP 411cb84ed56868e9a05289f9105e9233f7196acf,
LooplexAdapter 17cf52566920c452ae024eeb302f019ac723cd33,
ProjectPcmRecords e2c6571469186fda5b3cee554a86da31cee063d9,
ProjectLoopState 5315293b44777590d117e180735d735be863bd07,
idle test 26f6eb62ba4be48d5ea97a7c58e9438dade72868,
direct test 4f1eb4eb56dcb9c985b7a5f74f982b737d1818ab.

Reproduce from MDA-RetroRack:
    g++ -std=c++20 -O2 -Wall -Wextra -Werror -Wno-mismatched-new-delete -fno-fast-math -ffp-contract=off -pthread tests/test_project_direct_wire.cpp -o direct && ./direct
    g++ -std=c++20 -O1 -g -pthread -fsanitize=address,undefined,float-cast-overflow -fno-sanitize-recover=all -no-pie tests/test_project_direct_wire.cpp -o direct-san && ./direct-san

### MDA project recall invocation ordering

Source inspection found that the VST3 wrapper read the host's stream before
entering the existing transactional restore. An older invocation could
therefore resume after a nested newer recall and publish its own state.
The candidate assigns an invocation ticket under the existing control
mutex before QueryInterface/refcount, seek or read of the host stream.
The actual restore checks that ticket while holding the same mutex,
before allocating or publishing replacement nodes. Direct JUCE state
and rack-file load also acquire a ticket. Newer invocations supersede
older ones even when the newer one fails; in that case the last committed
graph remains. This is the chosen candidate ordering policy, not a
separate owner-approved specification. No audio-thread lock added.

Actual local GCC Release and ASan/UBSan/float-cast-overflow passed
80 forced supersession scenes: same-thread nested valid recall, invalid
newer recall, three-level nesting and two-thread forced read rendezvous,
plus sequential controls. The portable fixture uses actual ProjectStream,
MDR2 envelope and Looplex adapter; it checks retained wire bytes and
513 stereo playback frames per expectation. It mirrors the Processor
lock/publication rule but does NOT execute Processor or JUCE.
Removing the fixture's commit check fails (exit 134).
TSan attempt exceeded the available local execution timeout; NOT VERIFIED.
Exact local tested blobs: 745e30aea2bbbd1b4f3f69787a550ad67c2a0df2
and aba630936c2d444b3fe547f8650377d5f366a5fe.
Added actual public ABI recall-order regression for read, seek and
QueryInterface reentry and independent Overdrive PCM controls. Native
host regression and Processor integration NOT RUN: pinned JUCE checkout
absent and direct GitHub DNS fails. This is not a confirmed actual-host
counterexample or comprehensive concurrency qualification. Existing
MDA-02, MDA-04, realtime and memory gates remain open. No new CI, EMU
unchanged.

Reproduce from MDA-RetroRack:
    g++ -std=c++20 -O2 -Wall -Wextra -Werror -fno-fast-math -ffp-contract=off -pthread tests/test_project_recall_order.cpp -o order && ./order
    g++ -std=c++20 -O1 -g -pthread -fsanitize=address,undefined,float-cast-overflow -fno-sanitize-recover=all -no-pie tests/test_project_recall_order.cpp -o order-san && ./order-san

### MDA-04 — native public host project-recall regression

Extended the existing public VST3 harness to compile as a Windows x64
test executable (LoadLibraryW, InitDll/ExitDll, GetPluginFactory,
FreeLibrary); existing X11 editor and preload lock probes remain Linux
only. Optional MDA_BUILD_HOST_TESTS CMake target uses the pinned JUCE
VST3 SDK headers, not a second plugin implementation. New looplex-recall
mode records 80 distinguishable stereo blocks at 96 kHz, verifies the
entire 41,082-byte MDR2 envelope against an independent oracle, checks
active callback-idle save, a live save during ongoing playback, short
write failure, stopped-active and inactive saves, full component close
and reload, fragmented cold recall, cold save before activation, two
complete loops, corrupt/truncated state rejection, playback after failed
recall, same-rate reactivation, and legacy empty project isolation.
The host test is SOURCE ONLY until actually compiled and executed.
No production DSP changes in this commit.

Local GCC C++20 Release and ASan/UBSan/float-cast-overflow each passed
the new portable oracle regression using the actual current Looplex
adapter, capture, envelope and restore: 10,240 recorded stereo frames,
20,480 replayed frames, 41,082-byte envelope. Independent per-sample
oracle rejects modified recorded PCM even with repaired CRC, truncated
wire and changed playback PCM. It does NOT run the public VST3 harness
or prove Windows host behavior. Exact verified local blobs:
LooplexHostOracle.hpp 7fcb893acbf8df65fcf4e47aab674735a7284c58,
test_looplex_host_oracle.cpp 49e58d99471cef845e3b8406ed854c3baefba56f.
Local dependencies verified: ProjectLoopState 5315293b44777590d117e180735d735be863bd07,
LooplexAdapter 17cf52566920c452ae024eeb302f019ac723cd33,
ProjectPcmRecords e2c6571469186fda5b3cee554a86da31cee063d9,
PcmSnapshot e8f1fb87ee5366d9366275ad89327e85da146b83.

Native build prerequisites genuinely absent locally (no JUCE headers;
direct GitHub clone DNS failure). Pinned JUCE Windows module export
definitions and SDK INLINE_UID_OF inspected. Windows loader, public
host regression and full build NOT RUN. MDA-04 and full audit remain
open. Known MDA-01 sample offset and MDA-02 parameter coherence
findings are not fixed by these tests.

Reproduce portable:
    g++ -std=c++20 -O2 -Wall -Wextra -Werror -fno-fast-math -ffp-contract=off -pthread tests/test_looplex_host_oracle.cpp -o oracle && ./oracle
    g++ -std=c++20 -O1 -g -pthread -fsanitize=address,undefined,float-cast-overflow -fno-sanitize-recover=all -no-pie tests/test_looplex_host_oracle.cpp -o oracle-san && ./oracle-san
Native: configure pinned JUCE with MDA_BUILD_PLUGIN=ON,
MDA_BUILD_HOST_TESTS=ON, build MdaRetroRack_VST3 and mda_vst3_host,
run mda_vst3_host with actual module path and looplex-recall argument.

### Windows development check — first full portable-suite results

Actual public Windows run 47360642634, job 145136903759, product commit
b0a3bd427b0fe779b31f412a1b020e371a9ab8a4, MSVC 14.44.35207:
all 46 portable executables compiled; 43 passed, 3 failed with
0xc0000409 and no assertion diagnostics (test_project_direct_wire,
test_snapshot_direct_copy, test_stereo_checked_write). Actual plugin
compile and public host tests skipped. No Windows plugin PASS.

Source-proven test assumption defect: the two allocation-count tests
compare raw operator-new request bytes to vector payload bytes. MSVC
STL tag vs-2022-17.14 xmemory blob f65246466cc6eb8038e6a2d2c9938e2a629e4aa9
uses a 4096-byte threshold, 32-byte alignment and raw extra 31+pointer
bytes (twice pointer bytes in Debug). For the x64 Release build that
is 39 bytes. This makes the old exact raw-byte expectation incorrect
on the inspected STL implementation. The actual first failing line
was not logged, so this is not yet a verified complete explanation
of the native failures. New tests require the same exact one-or-zero
allocation count and platform-specific exact raw size, preserve every
PCM and rollback assertion, add source-location diagnostics.
The 4095/4096 and debug/release arithmetic is checked at compile time.

Actual local GCC 14.2 Release and ASan/UBSan/float-cast-overflow
each passed the updated full direct-wire (76,801,228 bytes) and seven
direct snapshot cases. Stereo regression with diagnostics passed
43,200 bit-exact blocks, 12 overflow/latch/reset and 15 invalid-state
checks on both local GCC and Clang Release; production RackStereoDSP
blob verified unchanged, original Stereo excerpt length 2190 and CRC
62e6fce4 matched pinned Batch3DSP. Scoped excerpt, not whole checkout.
Native Stereo failure remains unresolved; no relaxation of the exact
comparison. Diagnostic prints rate/block/scene/sample, raw float bits,
phase/cursor and buffer location. No speculative DSP change.
All three edited tests use always-active check, not standard assert.

Exact local tested blobs:
VectorAllocationOracle.hpp e68c64c493f599d82bbb66ffba378864ced93203,
test_project_direct_wire.cpp 39c9dcd32d932e0b1fb4228bfea2de1f5c0e2033,
test_snapshot_direct_copy.cpp 547390f9335ad8a17ff8ed64f785fc8abd8a3296,
test_stereo_checked_write.cpp b5f8d9f7ffd3a7a4482c813453737bfa8387f5e2.
Windows workflow now separates portable compile/test, collects native
build and host diagnostics after a portable test failure, and explicitly
fails the job before sealing on any portable test failure. No skipped
or failed test counts as PASS. One consolidated new Windows check is
required; actual results remain NOT RUN for this revision.
No product DSP/processor changes, no EMU changes. NO-GO unchanged.

### Windows development check — actual native Looplex qualification and Stereo correction

Actual run 47365709177, job 145154808142, product
7ab9ba6e0b2ae7aeca96c03513feffdc8fded47c: 45/46 portable regressions
passed. Both previously failing allocation tests passed under MSVC.
The Windows VST3 and standalone native public host compiled; module
SHA256 b7d56bafde4b04a30ef7b291fe5e79a419caa31e8d942e75d9ae359aa9b878e8.
All five public host modes returned exit 0: state, rates (24 invalid
setup rejections), recall-order (query/seek/read nested callbacks),
looplex-lifecycle, looplex-recall (41,082-byte recorded state, active/
idle/inactive saves, cold reopen, 20,480 replayed stereo frames, rollback
and restart). This is actual native Windows public VST3 ABI evidence,
NOT DAW/ASIO, full audit or release evidence. No artifact sealed because
the separate Stereo regression failed.

The sole remaining failure: Windows 44100 Hz, block size 63, scene 1,
block 259, frame 1: original right 0x3d58da5d vs candidate 0x3d5db6fe,
left both zero, final phase 0x401c6e0f, delay 793.968018, modulation
2058.20996. Reconstructed the same state locally: phase at frame 1
0x401c6ba3, buffer cursor 1326. Float expression rounds to 2116,
double evaluation gives 2115.999953768604 (integer 2115).
Reading original buffer offsets 2115/2116 reproduces BOTH exact
Windows output bits. Local GCC original and previous checked candidate
both use 2116. A forced-double test-only mutant reproduces precisely
the native differing samples in reversed order and exits 134.
This isolates the observed discrepancy to delay-index conversion
precision, but the exact MSVC optimizer mechanism is inferred rather
than proven by native disassembly.

Candidate now uses the original direct int(del+fabs(mo*sin(ph)))
expression with local coefficients instead of a separate rounded
floating temporary. Check finite nonnegative delay/modulation and
their double-precision sum <=4410 before the loop (normal parameter
maximum 4200); check phase finiteness before every modulated access.
Existing original 4410 write endpoint/read modulus unchanged. No
forced cross-platform rounding policy. Added explicit integer-boundary
reference test on the actual compiler, in addition to the complete
bit-exact regression. GCC and Clang Release with NDEBUG and GCC
ASan/UBSan/float-cast-overflow each passed 43,200 exact blocks,
12 overflow/latch/reset cases, 15 invalid-state probes and the new
boundary test (index 3442). The precision mutant fails.
Exact tested blobs RackStereoDSP 117a373e1819c61ed2e4264ac4a348f8febaca7b,
test_stereo_checked_write c88c021a6d7be496e2ff7525a2f0dab2d77760a4.
Local original Stereo excerpt was previously verified against the
pinned source; full actual VST3 on this new revision NOT RUN yet.

Scanned all 46 registered test translation units on the parent revision;
none contains an ordinary assert() call. The two without check/require
use explicit error-return checks. This is only a direct assertion
inventory, not proof of all included-header checks, negative controls
or audit completeness. New consolidated Windows run prints actual
portable test output even on success to preserve boundary evidence.
No other DSP or EMU changes. MDA-01/02/04 (BeatBox/VocInput and remaining
resource/lifecycle cases), realtime, full DSP fidelity and Studio Pro
acceptance remain open; NO-GO unchanged.

### Stereo — reuse the original render routine instead of duplicating it

Actual Windows run 47367504419 job 145161188602, commit
810032f98228a63ba6623dec4be2cc396e464cca: 45/46 portable groups PASS,
same Stereo mismatch at 44100 Hz/63 frames/scene 1/block 259/frame 1
with exactly the previous output bits. The direct-expression transcription
did NOT resolve the actual MSVC behavior. Native VST3 compilation and
all five public host modes again passed, module SHA256
29779f12b4a0ef5d32f5000658c4731e71ffa587fc0b4be432b8a053e01287f7.
No sealed artifact. The precise optimizer mechanism remains unproven.

Architecture reconsidered: retain the original routine, validate before
calling it, rather than continue modifying a second copy or force a
platform-specific transcendental precision. RackStereoDSP now delegates
to unmodified Batch3DSP::Stereo::processReplacing. The adapter checks
finite sums across the input block before any mutation, checks delay and
modulation bounds and finite cursor/phase. Normalized rate parameter
yields dphi <= 3.141*10/44100 < .001; original phase is reduced modulo
6.2831853 after a block. RackKernel limits block size to 8192; within
those bounds there is no phase overflow or out-of-range conversion.
Separate input/output buffers in the processor are assumed; arbitrary
partially overlapping buffers are not a supported new contract.
Input preflight costs O(block frames), not a full delay-buffer scan,
and deliberately rejects a bad entire block before writing anything.
No allocation or lock introduced, but actual native timing remains
NOT VERIFIED. Original source/header/generator not changed.

Actually executed GCC and Clang Release with NDEBUG and GCC
ASan/UBSan/float-cast-overflow each passed 43,200 exact blocks, the
existing integer-boundary fixture, 12 overflow/latch/reset cases and
15 invalid state probes, plus 13 additional independent delay-address,
late-overflow rollback and invalid phase/parameter cases. The new
reference comparison shares the original routine; it checks adapter
equivalence, not independent mathematical fidelity of that routine.
Independent known-delay sample tests cover write endpoint 4410 and
read modulus 4410; changing the shared original read index by +1
fails (exit 134) even though the 43,200 shared comparisons still pass.
Removing the preflight also fails (exit 134) at late-overflow rejection.
Exact local tested blobs RackStereoDSP 0a856cd7404e3b79604a11680ffc889ae51bb3ba,
test_stereo_checked_write 4dd5b127810966bf0dc1bb6074f309fffefb197a.
Original local Stereo excerpt matches pinned length 2190 and CRC32
62e6fce4; whole upstream header not locally rebuilt.
The actual MSVC original and guarded paths may still be optimized
differently; no native equivalence claimed until execution.

A consolidated public Windows check is necessary, triggered by these
specific Stereo source/test paths (rather than arbitrary source edits).
No release clearance, no full audit, no EMU changes. MDA-01/02/04,
realtime, full fidelity and DAW acceptance remain open.

### Native Windows baseline and BeatBox same-rate lifecycle

Actual Windows run 47369126215, job 145166944158, commit
3002418c78fae6a2574d03e4bc6eb45634d40ec0: 46/46 portable groups PASS,
including Stereo 43,200 exact blocks, 13 additional independent cases,
integer-boundary reference index 3441. Native VST3 compiled, module
SHA256 f08adabfc53730703d38663b677f0131c7db41b56117e4b55615dc998b0c77a4.
All five public host modes returned exit 0, including Looplex recall
41,082 bytes and 20,480 replayed frames. No artifact uploaded. This is
scoped native evidence for the parent, not full audit or DAW approval.

BeatBox's samples were previously lost when Processor rebuilds its
graph on activation. Candidate copies only the four kit arrays and
three lengths into the newly staged same-rate replacement, after
applying controls and finishRecall. This is a fixed 1,280,000-byte
sample copy outside the audio callback, no additional array allocation.
Detector, preview, recording transport and parameter setup retain the
existing fresh-instance behavior. The caller must own the source
quiescently. Rate-change policy and project serialization remain open.
This candidate does not change original rendering arithmetic.

Actual local GCC Release with NDEBUG/strict FP and ASan/UBSan/
float-cast-overflow each passed nine restart cases (44.1/48/96 kHz,
63/257/512 frames), 7,488 independently calculated stereo playback
frames (absolute tolerance 1e-6), factory-kit equivalence, three
recorded drums, stale-high Record not retriggered, explicit off/on
recording, and different-rate copy rejection. Substituting left for
right snare storage fails (exit 134). Original local source matched
Git blob dbc9cdc9a21488a54bee0fdaa03c91e5a963b5a7 before changes.
Exact tested blobs BeatBoxDSP 9401b10c9b730fcec78b6479fe0023521be7e328,
test_beatbox_restart a1122b688250170ccda6b6755cded181bca60e9c.
Processor and RackKernel integration not rebuilt in this turn; actual
Windows/DAW BeatBox lifecycle not yet verified. No new CI launched.
MDA-04 remains open; NO-GO unchanged.

### MDA-04 — lossless BeatBox kit persistence payload

BeatBox now exposes a quiescent kit view and same-rate transactional
restore with exact float32 samples and lengths for both mono drums and
the two stereo snare channels. A recorded-voice mask distinguishes
factory and user recordings, including partial kits. The mask is set
only when actual sample data is recorded, and copied on same-rate
reactivation. The BBK1 payload preserves all four sample arrays'
meaningful portions in IEEE float32 LE, rather than quantizing them to
Looplex's native int16 format. Existing generation/render arithmetic
unchanged. Size and finite checks precede mutation; malformed payloads
leave destination unchanged. The enclosing future project envelope must
supply CRC and bank identity. This is a payload codec only, not a
thread-safe capture or a new host project format.

Actual GCC Release with NDEBUG/strict FP and ASan/UBSan/
float-cast-overflow each passed 26 round trips, 24 covering all eight
factory/recorded mask combinations at 44.1/48/96 kHz and two real
full-capacity kit recordings (639,992 and 1,279,992 bytes at 44.1 and
96 kHz). 12,288 independently calculated stereo playback frames
with 1e-6 tolerance, exact sample-bit and LE-byte checks, 288 budget/
malformed/rollback checks, stale-high Record not retriggered. A
channel-order mutant fails the independent byte oracle (exit 134).
Nine prior BeatBox restart cases (7,488 playback frames) rerun in
Release and passed. Actual allocator failure not injected for this
codec. Exact local tested blobs BeatBoxDSP
c486e61cf8f3c96a209bfe65637db3db9c2ff5dc, BeatBoxKitWire
99e87d44c3ea0c85ede449fdfaa4a9292d1375ea, regression
11415cecbf32a6e417475a88560308c69faed50f.

Reproduce from MDA-RetroRack:
    g++ -std=c++20 -O2 -DNDEBUG -Wall -Wextra -Werror -fno-fast-math -ffp-contract=off tests/test_beatbox_kit_wire.cpp -o kit && ./kit
    g++ -std=c++20 -O1 -g -fsanitize=address,undefined,float-cast-overflow -fno-sanitize-recover=all -fno-fast-math -ffp-contract=off -no-pie tests/test_beatbox_kit_wire.cpp -o kit-san && ./kit-san

Open: coherent capture while audio is running (borrowed kit views must
not be read concurrently with recording or reset), rate migration of
recorded one-shots without periodic loop seam assumptions, bank-typed
project envelope/host integration, native qualification. Existing
RackKernel reset reconstructs BeatBox in-place; introducing a heap
snapshot allocation into that noexcept path would be unsafe. Reuse
of Looplex word snapshot machinery must respect that constraint.
No Windows run launched, EMU unchanged, MDA-04 and full audit open.

### MDA-04 — BeatBox snapshot capture candidate

Reuse the established PcmSnapshot Storage (atomic 32-bit words, first-write
256-word page COW, generation tags) for float32 BeatBox data and metadata.
Keep the original arrays and arithmetic unchanged. A mirror is initialized
when a staged Instance attaches the preallocated capture owner after prepare.
Recording mirrors only the actual new words and publishes kit lengths/mask
at block exit. Kit copy/restore refreshes the mirror while quiescent.
A boundary request freezes one generation covering all four arrays and
five metadata words. Control copies and decodes that generation without
reading mutable DSP arrays. No audio allocation, no full kit copy on audio
capture, no new lock. Storage reserves about 2.57 MB backing arrays per
attached instance against the provisional shared 2 GiB storage budget
(previously used only by Looplex). Control copy currently materializes
a full 320005-word vector plus the meaningful kit; this is not total RAM
admission. Additional native realtime cost remains unmeasured.

Actually executed GCC Release with NDEBUG/strict FP, ASan/UBSan/
float-cast-overflow, and TSan each passed 60 three-voice snapshot scenes
at 44.1/48/96 kHz, forced shortening/overwrites, repeated concurrent
reader/writer attempts, request cancellation, exact factory/recorded
bytes, refresh after copy/restore, full-capacity old/new snapshots and
reservation lifetime. A recording-right-channel mirror mutant fails
with exit 134. Previous nine restart scenes (7488 playback frames) and
26 payload round trips (12288 playback frames, 288 rejections) rerun
in Release and passed. Actual thread overlap is attempted, not timed
or required in each scene; the initial overwrite is deterministic.
Exact local tested blobs: BeatBoxCapture
36ece52101cc859b58531a22e940ad09cbbf3682, BeatBoxDSP
861f1f81f655cd6fd3beaa1c1a063b562c756e0e, BeatBoxKitWire
36675f31c8371da0bf62906f26853afd27e217be, regression
c508b31041f184d9efaceaa5ff1dec09e600bbe1. Local reused Storage and
budget blobs e8f1fb87ee5366d9366275ad89327e85da146b83 and
02bb05db49ad5d5578a64b2d27c508083a5aeee9 matched.

Processor Instance allocates and attaches the owner; save mailbox does
not yet request/service BeatBox captures. This is a source candidate,
not native-tested integration. The attached lifetime assumes existing
Processor behavior (no in-place RackKernel reset of a published BeatBox);
if that changes, reattachment/reset isolation must be designed and tested.
Next: mixed typed envelope, mailbox and idle save fallback, native host
roundtrip and rate migration. No new CI launched, no EMU changes. MDA-04
and full audit remain open.

Reproduce from MDA-RetroRack:
    g++ -std=c++20 -O2 -DNDEBUG -Wall -Wextra -Werror -fno-fast-math -ffp-contract=off -pthread tests/test_beatbox_capture.cpp -o capture && ./capture
    g++ -std=c++20 -O1 -g -pthread -fsanitize=address,undefined,float-cast-overflow -fno-sanitize-recover=all -fno-fast-math -ffp-contract=off -no-pie tests/test_beatbox_capture.cpp -o capture-san && ./capture-san
    g++ -std=c++20 -O1 -g -pthread -fsanitize=thread -no-pie tests/test_beatbox_capture.cpp -o capture-tsan && ./capture-tsan

### MDA-04 — mixed Looplex/BeatBox project state candidate

Extended the existing bounded project encoder and mailbox, not a second
capture mechanism. MDR3 uses the same header and bank/length records,
with one mandatory BBK1 payload per BeatBox row and original PCM payload
per Looplex row. Effect type is determined by the CRC-protected MDR1
configuration; mixed, duplicate, missing, invalid bank or malformed
float data is rejected. MDR1/MDR2 legacy BeatBox rows retain factory
initialization; Looplex-only encoding remains byte-identical MDR2.
Capture requires every recorded-capable row, even if its recording is
empty/factory. One boundary services both types. The stopped-host
optimistic path uses atomic mirror words and the same outer AudioEpoch.
BeatBox data now goes directly from the retained/live generation to the
private project wire buffer without the previous full intermediate copy.
No new audio-thread allocation or full kit copy.

Processor save now gathers both adapters under the existing retained
owner and capture mailbox scheme. Restore stages BeatBox at the saved
rate on cold load and applies its kit after controls/finishRecall.
**Recorded BeatBox rate migration is not implemented yet**: active
different-rate custom recall is rejected and lifecycle rebuild returns
false rather than replace the recording with factory samples. The
existing prepare failure behavior can leave processing unprepared;
this is a release blocker, not final UX. Factory-only kits at a
different rate use the newly generated factory kit. Native Processor
compilation and actual host/DAW roundtrip NOT RUN. MDA-02 parameter
coherence and realtime/overall memory admission remain open.

Actual GCC Release with strict FP, ASan/UBSan/float-cast-overflow
and TSan each passed 12 mixed rack scenes (two distinct recorded
BeatBoxes, one Looplex and ordinary effect), frozen and active-idle
exact payload round trips, reordered rack identities, cold saved-rate
selection, legacy MDR1/MDR2 factory migration, 96 deterministic
rejections, including wrong bank and NaN with repaired CRC, forced
recording change between payload copies, missing record, size budget
and pre-existing snapshot rollback. These are adapter/envelope/mailbox
tests, not an actual VST3 execution. A mutant replacing frozen-word
reads with live-word reads fails (exit 134).
Nine prior regression groups rerun Release PASS: project_pcm_records
(12/10190), project_loop_state (3), project_capture_mailbox (200),
project_idle_capture (200/400/2000), project_direct_wire (76801228
bytes, one allocation), cold_loop_recall (9), beatbox_capture (60),
beatbox_kit_wire (26/288), beatbox_restart (9).
Exact locally tested blobs:
PcmSnapshot eedb3b268ba4d891464099faecc0ff498cd729ad,
BeatBoxCapture 7303976ce51379e5f4bf6376133903071dfdb996,
BeatBoxKitWire cd34b60a4a4736eaaafbbe8005ffc3c44d815651,
ProjectPcmRecords 2a403f4c5aac69b61fc4bd4c2849547e194b624b,
ProjectLoopState c54806f0edf4e3686517f11cbf2e0d1c6b9f9e12,
test_project_mixed_pcm 007e4cddd742b1d8211e67f2e884dae18da8e6ab.
No CI launched; EMU unchanged. NO-GO and full audit open.

Reproduce from MDA-RetroRack:
    g++ -std=c++20 -O2 -Wall -Wextra -Werror -fno-fast-math -ffp-contract=off -pthread tests/test_project_mixed_pcm.cpp -o mixed && ./mixed
    g++ -std=c++20 -O1 -g -pthread -fsanitize=address,undefined,float-cast-overflow -fno-sanitize-recover=all -no-pie -ffp-contract=off tests/test_project_mixed_pcm.cpp -o mixed-san && ./mixed-san
    g++ -std=c++20 -O1 -g -pthread -fsanitize=thread -no-pie tests/test_project_mixed_pcm.cpp -o mixed-tsan && ./mixed-tsan

### MDA-04 — BeatBox recorded kit rate migration

Control-thread-only float32 one-shot sample-rate conversion uses the
established Looplex Blackman-windowed sinc design (192 taps, 1024
interpolated phases, cutoff 90% of lower Nyquist), but intentionally
zero-extends one-shot boundaries instead of wrapping a periodic loop.
Exact source-time grid, duration rounded to the nearest target frame
(minimum one), no int16 quantization or clipping. Same-rate data is
unchanged. At different rates only recorded voices are converted;
factory voices are the original newly generated destination-rate kit.
All conversions must succeed before the staged kit is committed.

Original BeatBox recording limits step at 49 kHz (19998/39998 mono,
59998/119998 stereo frames). The worst native recording length just
above 49 kHz requires about 78364 mono and 235098 stereo frames at
96 kHz. A same-size destination would truncate a valid recording.
Candidate doubles physical playback arrays and capture offsets to
80000/240000; native recording limits are unchanged. Playback cursor
limits extend only when a migrated sample length requires it. This
adds 1.28 MB of DSP arrays and about 2.57 MB of backing capture
allocation per BeatBox versus previous candidate. Shared backing
budget already accounts mirror allocation, not DSP arrays. BBK1 wire
layout unchanged; larger validated sample lengths now supported.
Overcapacity or nonfinite conversion rejects without committing.
Repeated rate changes may accumulate resampling and duration-rounding
error; extreme repeated migrations and complete frequency/transient
response are not qualified.

Actually executed GCC 14.2.0 Release with NDEBUG/strict FP and
ASan/UBSan/float-cast-overflow each passed nine 44.1/48/96 kHz rate
pairs, actual mixed-format adapter recall matching quiescent migration,
same-rate exactness, unchanged factory voices, source preservation,
selected analytic tone error <=5.0827982e-7 relative RMS (interior
700/1000 Hz), selected 32 kHz alias ratios <=1.5756382e-6 for 96 to
44.1/48 kHz, one-shot no wrap, tiny input, invalid and capacity
rollback. Actual full-capacity recorded hat/kick/stereo snare from
49001 to 96000: 236544 stereo playback frames against stored kit
oracle, including beyond the original playback bounds and eventual
silence; frozen mirror exact; re-recording retains original limit.
A periodic-wrap mutant fails independent tail-impulse check (exit 134).
Release reruns four prior groups: beatbox_restart 9, beatbox_kit_wire
26/288, beatbox_capture 60, project_mixed_pcm 12/96 all PASS.
Exact tested blobs:
BeatBoxCapture 208cd87878624f2a87f1e947a0147b998ec6b22c,
BeatBoxDSP 8e3a349e5841b374641805541d7819b2260682a3,
BeatBoxKitRate 3abd9cce498b5d4b204263f070a17aff2986a4ff,
ProjectLoopState 586061c6449f931991f4b61cb79b58eb1ba6ce4d,
test_project_mixed_pcm 7e5de952f12d79fd9f103396f07c801706aa47e1,
test_beatbox_kit_rate 605567f86299f8c7b1fb9e8b1816ac5c0ac6c719.
Processor lifecycle and project restore source now use candidate.
Native VST3 compile, BeatBox host recall/rate migration, real realtime,
MDA-02 parameter coherence, resource failure and full audit NOT VERIFIED.
No CI launched; EMU unchanged.

Reproduce from MDA-RetroRack:
    g++ -std=c++20 -O2 -DNDEBUG -Wall -Wextra -Werror -fno-fast-math -ffp-contract=off -pthread tests/test_beatbox_kit_rate.cpp -o rate && ./rate
    g++ -std=c++20 -O1 -g -pthread -fsanitize=address,undefined,float-cast-overflow -fno-sanitize-recover=all -no-pie -ffp-contract=off tests/test_beatbox_kit_rate.cpp -o rate-san && ./rate-san

### MDA-04 — consolidated native BeatBox regression preparation

Added an independent single-bank recorded BeatBox fixture oracle for
MDR3/BBK1, not using the production project reader or DSP. It checks
exact wire identity/CRC/length/rate and all original recording words,
selected constant plateau levels after 48 to 96 kHz migration, and
complete output including the tail's return to silence. Actual local
GCC Release and ASan/UBSan/float-cast-overflow each passed 3072
recorded and 3584 replayed stereo frames on the actual current
adapter, snapshot, project encoder and rate converter. Repaired-CRC
sample change and modified playback negative controls both detected.
Exact local tested blobs oracle 55f2c41cff6f722e97c770ffeca955cc0f815e9e,
test 06c4e3a6e1f3fe28808d792249dc8521908165d3. Local BeatBoxDSP,
Capture, KitRate, KitWire, ProjectLoopState and ProjectPcmRecords
matched the pinned source blobs.

The public native host now has beatbox-recall mode: host parameter
ID discovery, all three actual recordings, monitor PCM, idle/live/
inactive save, same-rate reactivation, cold reopen, rate transition,
active recall at a different rate, corrupt CRC and NaN with repaired
CRC rejection, playback rollback and legacy factory initialization.
The native code is a candidate until it compiles and runs; the local
oracle regression does NOT instantiate the VST3 wrapper. Existing
Looplex host modes retained, mixed rack coverage currently portable
only. Trigger one consolidated public Windows development check
covering accumulated BeatBox changes, new fixture and all previous
portable/native modes. No release artifact requested or sealed.
No full audit, realtime or DAW acceptance claimed.

### Native recording baseline and MDA-02 host-group save candidate

Actual Windows job 145219971616, run 47384173357, commit
b8ce0c8cfd1daafa4184bf1f61b8e3866efdd897: 52/52 portable regression
groups PASS, all six public VST3 host modes exit zero, compiled module
SHA256 8c86298f74d00b9104db7db8feabc70513350661bf92a7bbd3dc572e0bde6f62.
BeatBox actual state sizes 16518/32902 bytes at 48/96 kHz, live/idle/
inactive save, cold and rate recall, PCM and rollback passed.
Looplex actual 41082-byte state and 20480 replayed frames passed.
This evidence is scoped to the parent build, not complete DAW or audit
qualification. No artifact was uploaded.

MDA-02 candidate: one lock-free sequence brackets the pinned wrapper's
entire processParameterChanges call, including host queue callbacks and
zero-frame flush. A control snapshot checks the sequence before and after
reading all 450 atomic parameter words into staging storage. An open or
intervening group causes an explicit save failure rather than a mixed
project. The recorded-state mailbox publishes the validity of the same
snapshot along with its ready phase; the idle fallback and ordinary
configuration-only save use the same validated copy. No new audio lock,
allocation or unbounded retry. An overlapping save may be rejected,
requiring a host retry; this is a deliberate development choice over
serializing an invalid group. This does not yet fix parameter offsets,
stale queues across recall, arbitrary controller/GUI write coherence,
or transaction-level audio/state consistency beyond this group check.

Actual local GCC Release: 200 forced partial groups, 200 forced complete
groups interposed during reads, 2000 concurrent attempts (210 accepted,
1790 rejected), all accepted snapshots coherent. ASan/UBSan and TSan
same tests PASS (14/1986 and 0/2000 accepted/rejected respectively);
the final stable save is verified in every run. Mutant skipping odd
sequence check exits 134. Exact tested blobs HostParameterGroup
cc69cf1a1e0d4958874158ca16898c81105e5a71 and test
af32aa95603ce3ffe9c9e2dbe800938793df7b92.
Added public native atomic-save fixture for 40 mid-group saves reentered
from second queue callback, 20 actual audio and 20 flush groups; expected
state and full stereo PCM after each. Actual Processor/wrapper compile
and native host execution NOT RUN. No new CI launched; consolidate with
next automation corrections. MDA-01/02 and other open release gates
remain, no full audit assertion.

### MDA-01 — bounded multi-parameter automation timeline candidate

Reopened pinned VST3 SDK ivstparameterchanges.h: continuous queues
describe piecewise-linear curves, implicit previous point at offset -1,
jumps expressed with consecutive old/new points. Reuse AutomationCurve
rather than invent a new automation interpolation law. Added block
planner with 450 fixed lane slots, immutable borrowed host queue
readers and same-offset staged update batches. All queue metadata
and points validated before allowing the first batch. Redundant
constant points do not split the original render block. Discrete
boolean-style controls use explicit step mode, a candidate policy
requiring actual host/parameter qualification. Empty audio or zero
frame flush has one virtual sample for applying parameters.

Local GCC 14.2 strict-FP Release, Clang Release and GCC ASan/UBSan/
float-cast-overflow all actually executed: 7 timeline scenes (1/2/63/
128/257/512/8192 frames), 9155 modeled stereo gain frames against
independent affine oracle, 263168 exact dyadic partition checks
across block lengths 1..257, 57600 dense updates (450 lanes x128),
450-lane flush, original offset-59 jump, constant plateau and
interleaved step, 10 malformed group rejections. Negative ignoring
the next boundary fails at line 48 (exit 134). Prior exact pinned
test_automation_curve.cpp (blob eaaec2681e31da59e85774b22cb8253089d9b9cf)
rerun Release: 761234 sample checks across 771 partitions PASS.
Fixed Block<450> storage is 43288 bytes on local GCC/Clang x64,
no heap matrix in planner; no measured full plugin RT cost.
Exact locally tested blobs:
AutomationCurve a9c445c5ff576ad503b7b546c3d40363d59b1ae1,
AutomationBlock 052a2e5f4662266be4ca582b5f5af5129d667ffc,
test_automation_block 2334d89e8e6338afcedcca45dccf55fcf9deffe4.

This is SOURCE CANDIDATE/portable planner evidence only. Stereo
gain checks model the transfer law, do not instantiate RackKernel.
Borrowed queue data must remain immutable for the process call;
a later failed host point read aborts planning, no rollback of
previously rendered segments. Integration must pin one graph epoch
before host callbacks, bracket the whole group and callback, apply
each batch before its segment, and adopt/service project capture
only at actual host block boundaries. Must characterize original
block-sensitive DSP and realtime cost, especially dense automation,
rather than treating sample-sized DSP calls as automatically safe.
Current production wrapper still uses stock JUCE last-point path;
MDA-01 not fixed at public VST3 boundary. MDA-02 native verification
also open. No new CI launched, no EMU changes, full audit open.

### MDA-01/02 — native integration candidate for sample-local automation

The actual pinned JUCE wrapper is now patched to use the MDA timeline
for inputParameterChanges (other calls retain normal JUCE processing).
A HostBlock owns the parameter-group guard and audio epoch from before
the first queue callback through all render segments and final parameter
commit. It adopts once at entry and services the recording mailbox once
at the real host boundary after closing the group. The processor's
existing render arithmetic is factored into renderSegment with an
optional block-local parameter array. Values from ramps are private
during processing; only changed final values are written using the
original generation-tagged stores and notified under the original JUCE
inParameterChangedCallback scope. No new heap allocation or DSP lock
in the timeline; existing JUCE callback lock remains. Reentrant
mid-group getState now rejects before acquiring the control mutex.
Zero-frame flush updates values without audio. Epoch checks precede
and follow borrowed queue callbacks; stale groups cannot write new
project words. Malformed groups are rejected during preflight.
Unknown IDs retain stock JUCE ignore semantics, count <=450.

Actual local GCC Release with NDEBUG/strict FP and ASan/UBSan/
float-cast-overflow each passed 960 modeled stereo timeline frames,
three forced generation revocations (before execute, during queue read,
during render), five complete final commits including no-audio flush.
Removing the per-segment generation checks fails (exit 134).
Exact locally tested shared helper AutomationRender
fbd87c5ba1eba6260fd526d85b2b285558e14002 and test
4b1085daeb89ab9c0d49b49b1d80cb9ef0e45e72.
Portable tests use modeled gain, not actual RackKernel/JUCE. The
Processor and wrapper changes have not compiled locally. Native
fixtures added to the existing consolidated Windows run: 40 partial
group reentrant saves including flush, all 128 stereo samples at
offset 59, two-lane/single-lane ramps, invalid point rollback and
reentrant recall revocation. Prior six native modes retained.

Limitations: a late queue read failure or revoked epoch may already
have advanced old DSP state; error returned and final commit omitted,
not transactional audio rollback. Same-epoch concurrent GUI setters
can still conflict with the bounded individual final tagged writes
and potentially leave a partial commit; not a complete MDA-02 fix.
No atomic multi-writer parameter-bank publication claimed. Direct
controller reentry, dense sample-sized segments across all 35 effects
(including block-sensitive original DSP), notification costs, master/
bypass smoothing policy, native timings and full audit remain open.
This is a candidate, no release authorization. No EMU changes.
One consolidated public Windows check initiated for accumulated
automation changes; native results NOT RUN until actual execution.

### MDA-01 — confirmed original DSP partition sensitivity

The whole-rack segmentation in parent 7d42c5c is not sufficient for
fidelity. Actual pinned Batch7DSP Leslie restarts its local rotation
interpolation counter k=0 per render call, advances speed/phase at
each initial call and recomputes trigonometric state. Changing only
the call partition while holding every Leslie parameter fixed changes
the sound. Independent deterministic one-second asymmetric stereo
stimulus, 512-frame reference and 128/32/1-frame candidate partitions:
at 44100 Hz peak difference .381997522/.446676075/.496507861 FS;
48000 Hz .364845283/.427434984/.478659689; 96000 Hz
.24935782/.318521038/.323366508. RMS errors for single-frame segments
.1074004/.103633957/.0720733362 FS vs reference RMS
.134399702/.131487772/.106131982. Identical 512/512 controls exact
at all rates. Actual original Leslie excerpt length 3673, CRC32
c205d697 verified against pinned Batch7DSP blob
a796c6672a7f6fb167e2555109a26f25f4d6e499. Not a full local RackKernel
checkout and not yet a full VST3 reproduction; production source
shows all nodes currently render each global automation segment.

Candidate adds lane projection to existing AutomationBlock. Retain
prepared cursor origins, select only relevant lane IDs for a stage,
rewind selected cursors without a points matrix or re-reading unrelated
queues. Default all-lane behavior unchanged. Local GCC Release and
ASan/UBSan/float-cast-overflow actually passed 369 whole unchanged
Leslie blocks / 188100 exact stereo frames with unrelated ramp,
two independent ramp projections and shared global bypass step.
The original Leslie algorithm is unchanged. Removing the selection
test in advance fails (exit 134, line 39). Prior block, curve and
execute regressions rerun Release PASS: 263168 partition checks,
57600 dense updates, 761234 curve samples, 960 modeled timeline
frames, three epoch revocations. Planner storage grows 43288 to
82952 bytes on local x64, per processor, no heap points matrix.
Exact locally tested blobs AutomationBlock
7c29f12dba67e0cbaefb3a849ad1b7812b7e16a3, PartitionProbe
3c60f98e3cdd36d6ceea43a1dd201ae570a4fe78,
test_automation_projection 38323dc67d09a1358ae63447dc24434e0d8e1b06.

Next integrate stage-wise scheduling into Processor; each stage
sees its own parameter lanes and global host bypass, master mix
applied against original input with correct smoothing, unchanged
DSP must retain original host partitions. Preserve global capture
boundary and final coherent commit. This does not yet fix intrinsic
block dependence of an automated Leslie itself. Added separate
probe_partition.cpp for the full 35-effect/three-rate/four-partition
420-row diagnostic; that source has not compiled or run in the
local excerpt environment. No claim that all 35 are qualified.
No new CI started while parent run 47399237955 is active; current
job 145272871828 completed portable regression step successfully
and actual VST3 compile was in progress at inspection. No EMU
changes. NO-GO, full audit and native timing remain open.

### MDA-01 — stage-local automation rendering and original block preservation

Actual Windows job 145272871828, run 47399237955, product
7d42c5c959727431bb6e8924f3168fb6fcad6d7e: 55/55 portable groups,
nine native public host modes all exit 0. Module SHA256
b7c61ee7a08a7847d1e6f0117bd39d69fa889dea2ef2fcbf09f9154eed9349f5.
Offset 59 full stereo PCM, two-lane/single-lane ramps, malformed
point rollback, 40 partial-group save rejections and recall revocation
passed. Looplex and BeatBox native regression passed. No artifact.
These results cover the earlier whole-rack subdivision, not this change.

Stage-local candidate uses the existing 8192-frame scratch/dry arrays.
The host block owns one graph epoch and one group boundary. Only global
host bypass and scratch capacity determine common chunks; inside each
chunk, serial effects process their own relevant continuous/discrete
lanes, not all other queues. An O(1) lane-index lookup avoids scanning
all 450 active lanes at every stage sample. Inactive controls omitted
from each effect's stage. Master mix gets its own timeline, retaining
the original smoothing and dry samples with a chunk-relative offset.
Global bypass stops all stages and smoothing while parameters still
reach their final queued values. Existing DSP and wet/master routines
are shared with the nonautomated path; no new audio allocations.
No attempt to change the underlying original Leslie or other DSP.
The borrowed queue contract remains immutable for the host call.
Directly automated block-sensitive effects, GUI concurrency and
measured realtime cost are still NOT VERIFIED.

Actual local GCC Release with NDEBUG/strict FP and ASan/UBSan/
float-cast-overflow passed 48 serial-rack scenes at 44.1/48/96 kHz,
63/128/512/8193 frames, both orders, bypass/no bypass, master timeline,
unused lane final delivery, flush and duplicate-stage rejection:
106752 exact stereo frames against direct independent stage order.
The test uses the actual verified Leslie-only excerpt and modeled
gain/master (no JUCE smoothing in the portable oracle); this is not
a full native processor execution. Mutant forcing sample-sized
calls fails at line 68, exit 134. Four prior automation test groups
rerun PASS (761234 affine checks, 263168 partition frames, 57600
dense updates, 960 timeline frames, 188100 exact Leslie frames).
New planner size 86552 bytes on local GCC x64. Exact tested blobs:
AutomationBlock 13f3b72204f0ba2adce48ae8465a068addbf243a,
AutomationStages 6040e0b4cdfbd6113166349e1e3c990405b7b352,
test_automation_stages 5a64cf2b7d24b2fad9dcf393aa864ea963d17291.

Processor uses the new candidate; native isolation test compares
a separate actual Leslie-only VST3 against Leslie + downstream
Overdrive with affine gain ramp and unused Leslie lane automation,
49152 stereo frames at three rates, exact expected saved config.
Previous nine public tests retained. Trigger one consolidated Windows
check; current integration not yet compiled/run. No full audit,
native realtime or DAW approval. EMU unchanged.

### MDA-02 — explicit constant host endpoints and rejected writer-gate experiment

A concrete edge case in the stage executor: its old final write mask
only included lanes whose sample-local value differed from the entry
snapshot. A nonempty constant host queue therefore performed no final
write, even if that parameter had been changed independently after
the entry snapshot. The processed audio and persisted final value
could then disagree. Development policy: an explicitly supplied
nonempty host queue is authoritative at its successful final commit;
empty and absent queues preserve independently accepted edits.
This is a chosen ordering rule for overlapping edits, not a new
parameter ID or wire format. Both executor helpers now report every
nonempty queue. Parameter::setTagged returns the actual previous-value
difference from the successful CAS to suppress redundant notifications.

Local GCC Release and ASan/UBSan/float-cast-overflow PASS: 20 cases
cover both executors, 0/1/63/128/8193 frames, bypass, unused lanes,
constant queues, and explicitly absent/empty lanes. Modeled edits
between entry and commit must preserve unrelated lanes and publish
explicit endpoints. Restoring both previous executors with the new
test fails at line 32 (exit 134). Prior five groups rerun Release:
761234 affine checks, 263168 partition frames/57600 dense updates,
960 timeline frames, 188100 exact Leslie frames, 106752 exact
modeled serial-rack frames. Exact tested blobs AutomationBlock
75e8c0ab306ab7e6818756e57b725786f9955948, AutomationRender
ec33a9ee8a543a38aea9d220cd8b65cd80b27321, AutomationStages
1e071d488ecbff2f34ce583e32a57c67aa3c7c89, final-values regression
9c6902a673e4b152d8dbb8ca011fd57114e7353e. Actual Processor change
not compiled locally; no native test of this correction yet.

Rejected alternative: locally prototyped a short exclusive try-only
parameter-publication gate (no allocation, no callback in gate),
prevalidating all 450 words before first store. GCC Release and
ASan/UBSan verified 903 malformed/stale-generation rejections and
coherent accepted snapshots during 20k host groups, 20k independent
GUI attempts and 40k saves. But Release accepted only 1 of 20000
GUI attempts and 13 of 40000 saves (19979 host groups accepted);
sanitizer run accepted 164 GUI attempts and 58 saves. Deliberately
saturated contention is not representative DAW load, but it exposes
unacceptable starvation and a void JUCE setValue path could silently
discard accepted controller intent. Do NOT integrate this gate.
Local diagnostic files were /tmp/mda-publication, not part of product.
Existing bounded per-lane CAS can still fail after prior lanes changed,
and direct GUI/host-controller writes are not fully serialized. Full
MDA-02 concurrency qualification therefore remains open; this scoped
correction does not claim atomic multi-writer publication.

Windows stage-local candidate run 47403551150, job 145288081847
still compiling at last check; portable step completed, raw log and
native evidence not yet available. No further CI launched.
EMU untouched; full audit and realtime qualification open.

### MDA-02 — save snapshots under independent parameter edits

Verified native parent c17cea0ca5ed70b8b956ea199f917a9b14e914a0,
Windows run 47403551150 job 145288081847: 57/57 portable groups
and all ten public host modes passed. Module SHA256
14a487d9010bd04cfdba15c3a7f9c520ac9eca8bc62b21c814292aa2e30ec33a.
Actual automation isolation 49152 stereo frames at 44.1/48/96 kHz
passed; recording, recall and earlier automation modes passed.
This does not cover subsequent endpoint or snapshot changes.

The exclusive try-only gate was rejected previously. Instead mark
independent parameter writes using a lock-free multiwriter active
count and completion counter. No exclusive acquisition or new
writer rejection. The snapshot verifies that no writer is active
and no write completed during the copy, in addition to the existing
whole-host-group sequence check. Save into staging first; failed
copy leaves the previously captured values unchanged. All actual
Parameter::seed and setTagged paths bracket mutations. Three SC
atomic RMWs per write attempt, no new lock or allocation. Snapshot
can reject while edits are in flight; this is intentionally a scoped
coherence correction, not a fully atomic multiwriter parameter bank.
The old bounded CAS failure after earlier committed lanes and
same-epoch graph additions are still open. Full native realtime cost,
save/host retry behavior, processor compile and native regression
of this change NOT VERIFIED.

Actual GCC Release, ASan/UBSan and TSan each passed 700 forced
snapshot conflicts (overlapping writers, complete edits between
reads and host-group gaps), 40000 completed independent concurrent
writer operations and 2000 capture attempts with unchanged output
on rejection. Release 35/1965 accepted/rejected, sanitizer 237/1763,
TSan 0/2000; final stable snapshot correct in every run. Stress
attempts intentionally saturated; no DAW save-success rate claim.
Removing the completion check fails at line 36 (exit 134).
Exact local tested blobs ParameterWriteActivity
976016b6d9b21853b76f391a8b6acbae7c314307, regression
ce5e0b3c54d780ee8f97fcf82ebb494d1584e05b; HostParameterGroup
cb5bcbf7ca9a7ec4db4202d5ad1e324185bf5306 matched. The test
uses modeled atomic words, not actual JUCE Parameter instances.
No new Windows CI launched. EMU unchanged; NO-GO, full audit open.

### MDA-02 — single-publication parameter bank experiment

A replacement for the existing per-lane CAS path was implemented and
actually tested locally, without replacing the production Parameter
objects yet. Eight fixed slots store immutable 450-value snapshots
plus project epoch. A writer pins the current snapshot, claims an
unused slot, stages the complete new bank, and publishes with one
CAS on a non-reused revision/slot token. Independent setters and
complete host groups share the same mechanism, rebasing on a newer
snapshot on bounded retry. Recall changes epoch atomically with
the complete bank. Old-generation commits are rejected. Readers
pin and validate the full publication token before copying. Slot
reclamation uses atomic reference counts. No locks, dynamic allocation
or external callbacks in bank operations. Fixed x64 local storage
14472 bytes. Conflicts publish nothing, including exhausted retries.

Actual GCC Release, ASan/UBSan and TSan each ran 20000 saturated host
groups (449 lanes), 20000 independent GUI writes to lane 449,
20000 snapshot attempts, and 200 concurrent project recalls with
400 explicit stale-write checks. Every snapshot accepted and coherent;
all GUI attempts accepted in these runs, latest accepted host and GUI
values retained. Host accepted counts 18936, 19846 and 18944,
respectively; remainder explicit conflicts, not partial commits.
Malformed and zero-retry inputs preserve previous state. Replacing
single-group publication by individual lane commits fails the
concurrent snapshot oracle (line 38, exit 134).

Additional local diagnostic: 1000 groups at nominal 1 ms intervals
and independent setter at about 120 Hz, four configurations
(2/449 active lanes, 8/32 attempts). All 4000 host operations and
481 GUI operations accepted. Measured local group p99/max us:
8 attempts 2 lanes 1.262/183.926, 449 lanes 15.513/131.086;
32 attempts 2 lanes 1.212/48.062, 449 lanes 1.743/75.353.
These are wall-clock measurements of the bank alone, not full
plugin realtime qualification. No guarantee of bounded scheduling
or zero conflict under arbitrary competing writers.

Exact local source blobs ParameterBank
7fd8966d5d9b0d5d980841fda1e5398503ab8273, regression
e9ba8362c6d3cb6df159357a11f2940e39251f6d, diagnostic
ea3eeb0490431d618ecc2e1a726adae86ef303c8. Reproduce in MDA-RetroRack:
    g++ -std=c++20 -O2 -DNDEBUG -Wall -Wextra -Werror -pthread tests/test_parameter_bank.cpp -o bank && ./bank
    g++ -std=c++20 -O1 -g -pthread -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie tests/test_parameter_bank.cpp -o bank-san && ./bank-san
    g++ -std=c++20 -O1 -g -pthread -fsanitize=thread -no-pie tests/test_parameter_bank.cpp -o bank-tsan && ./bank-tsan
    g++ -std=c++20 -O2 -DNDEBUG -pthread tests/probe_parameter_bank.cpp -o bank-probe && ./bank-probe

Do not claim production fix: JUCE's void setValue and float getValue
interfaces must have explicit contention semantics; same-epoch graph
add/remove, coherent audio entry snapshot, joint graph/parameter recall,
notifications and group commit failure after audio rendering require
integration and tests. Current parameter path remains unchanged.
No CI triggered, EMU unchanged, NO-GO/full audit open.

### MDA-02 — retained immutable views and public controller endpoint regression

The prototype bank now provides a move-only RAII read view and a
single-lane bounded read. No full parameter-array copy is needed for
a scalar read. The bank must outlive all views; production should
not retain them across callbacks. A held old revision is immutable.
All-slots-pinned conflicts are explicit, not partial writes. Local
actual GCC Release, ASan/UBSan and TSan each passed 7200 retained
revision checks, 600 deterministic slot-exhaustion conflicts (group,
scalar, recall), recovery after one released pin and 20000 writer
publications while a reader retained an earlier complete snapshot.
Invalid/zero-attempt scalar reads preserve caller output. Mutation
omitting view release fails at line 39, exit 134. Exact tested blobs
ParameterBank 38613caada63382f4e5eb4dc64593f13eb94e488 and view
regression 00db675503a7a1f7976985f621650bbbb910fd01.
Existing bank Release regression rerun: 18682/20000 host operations
accepted, 20000/20000 GUI writes, 20000/20000 coherent snapshots,
200 concurrent recalls and 400 stale checks passed. The difference
between accepted and attempted groups remains a contention limitation.
No full production integration: the pinned JUCE controller Param
setNormalized calls a void setValueNotifyingHost path while stopped;
the component's setValue interface cannot report bounded conflicts.
Do not replace an accepted user edit by a silently rejected write.
The new view API likewise reports failure explicitly; JUCE getValue
has no such result. These semantic boundaries still need a solution.

Add actual public VST3 automation-endpoints test to qualify already
integrated constant endpoint and independent-write snapshot fixes.
Preflight verifies the connected IEditController actually updates
component state and stereo audio. During a subsequent host group,
reenter from its second queue retrieval and set both output gains.
Explicit constant queue must win over the reentrant edit, empty
queue must preserve the separate controller edit. Reject mid-group
getState, check full serialized config and stereo output, including
the next ordinary block. 60 groups (half zero-frame flush) at
44.1/48/96 kHz, expected 11520 stereo frames. Native test not
compiled or executed locally. This is a deterministic stopped
controller reentry fixture, not true simultaneous native thread
coverage. Trigger one consolidated Windows development run for the
accumulated endpoint, independent-write and prototype regressions;
retain all ten earlier public host modes. No release artifact seal.
Production bank integration and full audit/realtime remain open.

### MDA-02 — atomic parameter bank production integration candidate

Verified actual Windows parent 37de471cae40fa3e8eed3b5d677bd3a2cbd2c47d:
run 47410720248 job 145313185313, 61/61 portable regression groups and
11/11 public modes PASS. Module SHA256
b603cd66710a54637bd9a8de20f672cbd28da51d9cc54fb497f30fcedf189314.
60 reentrant controller edit groups and 11520 stereo frames passed.
The preceding production path used individually tagged words;
those Windows results do NOT qualify this replacement.

The actual Processor now uses the previously tested immutable bank
for scalar edits, whole host groups, defaults, project recall, save
and block-entry parameter snapshots. A complete host group publishes
its validated endpoints with one CAS BEFORE any DSP processing,
after all lane/point and stage-range preflight. Conflicts return a
failure before prepare/render; no partially published group and no
DSP advancement from a rejected publication. During DSP the entry
values and sample-local curves remain private. Explicit later scalar
edits win after the publication point; no second endpoint write.
Recall atomically replaces all parameter values and generation, and
graph publication retains the existing graph lifecycle. Ordinary
audio uses a complete bank; bounded snapshot conflict retains the
already-applied DSP values instead of reading a torn array. New
project master/bypass fallback comes from its staged graph.
The existing host-group save barrier remains. No state wire format
or IDs changed. No dynamic allocation/lock introduced in the bank.

Pinned JUCE SDK EditController::setParamNormalized ignores the
bool result of Param::setNormalized. Added explicit override for
MDA public stopped-controller writes, accepting only normalized
finite values and propagating bank result before changing the
controller cache. During playback retain stock queue ownership.
Controller setComponentState copies one coherent bank into UI cache
without writing it back. Existing actual editor edits return their
control to the accepted value on explicit failure. JUCE scalar
getValue still has no failure channel: bounded view failure returns
its last successfully read value for presentation only, not DSP or
serialization. Generic void setValue remains a compatibility path;
no claim all hypothetical JUCE calls can report conflicts.

Actual local GCC Release and ASan/UBSan/float-cast-overflow PASS:
20 prepublication scenes (0/1/63/128/8193 frames, bypass, constant
endpoint, independent edit, pinned-all-slot failure), 8385 modeled
rendered frames, no prepare/render on conflict, revoked recall
and exact changed masks. Negative omitting publication fails line
55, exit 134. Bank and view tests rerun Release; bank TSan passed.
Prior curve/block/render/endpoint/group/projection/stages tests
rerun Release; 761234 affine checks, 263168 partition frames,
57600 dense updates, 960 modeled timeline frames, 188100 exact
Leslie frames, 106752 exact modeled stage frames. Local Leslie
excerpt as previously verified, not native JUCE. Exact locally
tested blobs:
ParameterBank c04f622947e944e65d466e2aee7925f7d2ec652b,
AutomationCurve ee1e43ae998c60dfd3741d55cbb883980b7e7c09,
AutomationBlock 527ee77969d8b939cbec299edaae72a948141481,
AutomationStages 6242bb9c454209512da9f067287c2e2c4e093f38,
HostParameterGroup 1485c08b361916e681227dccbb7a3c877cd3b302,
prepublication test 037fe4bde17b744b483aad8515ea803947feb80a.

Native actual Processor and wrapper not compiled locally. Added
automation-publication host mode with 60 later controller edits
reentered during the second read of a validated ramp point; private
timeline PCM, later edit wins, save barrier and invalid controller
write rollback, 15360 expected stereo frames. Previous 11 modes
retained. Start one consolidated Windows qualification run.
Remaining limitations: genuinely invalid later reads of a supposedly
immutable queue can occur after publication, so malformed mutable
host input does not have DSP rollback; notifications can race later
controller edits and may be skipped on a bounded read conflict.
Same-epoch graph additions can still race automation to previously
unused lanes; joint graph/parameter publication and true native
concurrency/performance require additional tests. Existing JUCE
callback lock remains. No final/full audit or DAW claim. EMU unchanged.

### MDA-04 — VocInput configuration pitch history candidate

Actual Windows parent e28979abe1a07b0e95e43d08be392b60c5f82987:
run 47413775990 job 145323981576, 62/62 portable regressions and
12/12 native public modes PASS. Module SHA256
172392fcb22fc4481d64f76eee64805e59e1cb3e5a8d9370271731ff3a8c28ab.
60 postpublication controller edits, 15360 stereo frames and invalid
controller rollback passed. These results qualify the parent, not
the following uncompiled native candidate.

Original VocInput keeps its last fixed-pitch oscillator step when
entering tracked mode; saving only current five controls loses that
configuration history. Preserve normalized last fixed pitch (or -1
for untouched/no fixed history), not live oscillator phase, detector
or tracked frequency. Reuse original fixed-pitch calculation at
target rate. Pending fixed-mode control changes are accounted for.
No change to the original DSP arithmetic during ordinary playback.

A versioned MDR4 configuration (same row size, VocInput's previously
unused serialized lane 5 stores the seed, never a host parameter)
is emitted only for racks containing VocInput. Existing MDR1/2/3
remain readable, and racks without VocInput retain existing bytes.
MDR2/3 envelopes may contain MDR4 config; existing PCM record sizes
and encoding unchanged, no extra PCM copy. Added seed validation,
staged restore and quiescent rate rebuild. The actual DSP owner
publishes the applied controls and history into atomic mirror only
on control changes. Save captures seed and parameter bank using
existing mailbox including parameter-only requests; idle copy
requires unchanged audio epoch. This retains the existing 250 ms
stopped-active fallback behavior when VocInput needs a snapshot.
Legacy projects cannot recover history they never stored.

Actual local GCC Release strict FP and ASan/UBSan/float-cast-overflow
passed 135 historical configuration sequences (all 9 rate pairs,
5 pitch values, 3 modes), 69120 bit-exact stereo cold-start frames,
invalid seed rejection and untouched defaults. Negative forcing
zero pitch in restore failed line 35 exit 134. Local original
VocInput-only excerpt extent 2424 chars and rolling base31 hash
4246603735 matched pinned Batch8DSP.hpp blob
d98502ccbf53e9dfb4f2ba41ddffae9f694d6d70. This is not a full
RackKernel or JUCE build. Exact tested helper and test blobs
76a9a20c2902c3b1e7a4bb3e6a13987fe40919d4 and
b6386c4c486c951ffdbfd6eb55fbfa5cb2305eb2.
Native public test added for historical fixed pitch, cold recall,
rate change and invalid seed rollback (6 scenes, 6144 expected
stereo frames). Actual integration, nested MDR4+PCM tests, realtime
and full audit NOT VERIFIED. No final or DAW claim. EMU unchanged.

### MDA-04 — seeded configuration validation and mixed-record regression

Re-ran exact VocInputSeed helper regression and sanitizer executable:
135 pitch histories and 69120 bit-exact cold-start stereo frames PASS.
Added independent wire writer and bitwise CRC oracle to exercise the
actual configuration-layout parser across all 24 permutations of two
VocInput rows, BeatBox and Looplex, including bank 31. Local GCC Release
and ASan/UBSan executed 528 accepted configurations and 2641 explicit
rejections, including wrong fixed-mode seed, invalid floating-point
seeds with repaired CRC, truncation and seeded config with no VocInput.
Old MDR1 structural compatibility and unchanged output masks on rejection
verified. Negative disabling seed validation fails at line 55 (134).
Local test uses the exact layout/CRC excerpt of ProjectPcmRecords.hpp
cb306b14ee888d006c0669e9e6b3a3f3ab4af387 with original LE word helpers
and exact VocInputSeed, NOT the entire PCM encoder or RackKernel.
Test blob 7d5970ba417828cc010a02cba0541dc7482d11e7.

Extend the existing full mixed PCM regression from 12 to 24 round
trips (12 with VocInput history in MDR4), retaining actual frozen/live
BeatBox and Looplex sample comparisons, legacy MDR2 compatibility,
both row orders, corrupted seed with both CRCs repaired, output
rollback, and explicit empty parameter-only mailbox cancellation
and single service. Full mixed regression added to source, NOT RUN
locally because only the VocInput and layout sources are available
in the current local fixture. No new workflow trigger; the prior
Windows candidate is still running. Consolidate this additional
regression with the next necessary native build.
No DSP or wire format change in this continuation. Full audit and
realtime qualification remain open; EMU unchanged.

### MDA-05 — native callback timing diagnostics and verified VocInput result

Actual Windows product cd5ccc4b2d271ffe49a0b00040bfbd19a9cc5e92:
run 47454629344 job 145464852766, 63/63 portable regressions and
13/13 public host modes passed. Module SHA256
f2b647c74f7161b3be6d4ba5b8f67e865c8f6df61e34dbe8e7edde117a507589.
VocInput six historical pitch cases, cold/rate recall, 6144 stereo
frames and invalid seed rollback passed. The subsequently added mixed
MDR4/PCM tests were not in that build.

Prior MDA-05 actual Linux VST3 audit found twelve Delay modules at
96k/64 frames missed 5/500 elapsed and 4/500 thread CPU deadlines.
Checked-write changes and automation restructuring have intervened.
Rather than assume remaining scans require a DSP rewrite, measure the
actual current VST3 first. Added native callback-timing diagnostic:
empty and four-effect controls, 12 Delay, 12 Combo, 12 Leslie and
12 TalkBox; all three rates and 64/128/512 frames, with extra dense
per-module automation at 96k/64 and 128 frames. 64 warmup calls and
500 measured per profile; 64 profiles, 32000 measured callbacks.
Deterministic stereo tone stimulus, actual ProcessData and queues,
input/queue preparation and output checks outside timed region.
Record timer floor, p50/p95/p99/max wall duration, deadline and
miss count, peak and finite/full output checks. Do not equate finite
output with absence of effect fault or full original-sound fidelity.
The host test requires successful measurement and valid output,
but elapsed misses are reported, not concealed by a flaky CI gate.
A successful diagnostic invocation is NOT a realtime PASS.
Unpaced shared-runner wall time includes scheduling; no thread CPU,
allocation, lock trace, paced audio, native ASIO or DAW claim.

Local exact CallbackTiming helper and test compiled and executed
GCC Release with NDEBUG and ASan/UBSan: nearest-rank quantiles,
500-sample distribution, exact deadline equality, invalid sample
and budget, singleton and unchanged rejected output PASS.
Negative counting equal deadline as a miss failed line 14, exit134.
Tested blobs 4d98c1731bf4d3bad9fa3633f8b93890d3f5665f and
5a209db7d05c543e788ab560ca8963432956bc71. Actual native timing
fixture NOT compiled locally (no current checkout/Wine; git DNS
resolution failed). No production DSP changes in this step.
One consolidated public Windows build includes pending seeded
mixed PCM regression, new timing helper and native timing mode.
Native measurements and full audit NOT VERIFIED. EMU unchanged.

### MDA-05 — remove repeated full-buffer scans in measured hot paths

Actual Windows a40072df242b0bc19433bda1a7863b57d3f6cb67, run
47458228593 job 145476991603: 65/65 portable groups, 14/14 public
mode invocations, including timing diagnostic (NOT realtime PASS).
Module SHA256 b93e87751a7d7542f47c3b213140150486a302bf4edc8ca1033b57b64a47a0e3.
Mixed project 24 round trips/216 rejections passed. 32000 measured
callbacks, 3022 wall-clock deadline misses. At 96k/64 frames (666.667 us)
12 Delay without automation 0/500 misses, p99 28.6 us, with ramps
0/500 p99 127.1 us. 12 Combo with ramps 500/500 misses p99 5487.6 us;
12 Leslie 500/500 p99 886.6 us; 12 TalkBox 500/500 p99 19065.2 us.
At 128 frames same three dense cases 500/500 each; remaining misses
21 TalkBox unautomated 64, one Delay automated 128. No ASIO claim.
Large finite cumulative outputs (Leslie12 up to 836.7155 FS, Delay12
197.3481 FS) remain a separate gain/fidelity/safety issue. No limiter
or gain law changed here. TalkBox12 default silent output not
sufficient to qualify its audio fidelity.

Candidate replaces production Combo, Leslie and TalkBox array scans
with finite checked writes, maintaining original initialized-buffer
invariant. Original Batch7/Batch8 references unchanged. New derived
routines copy pinned original processReplacing text and insert guards
at four Combo write sites, Leslie write and address conversion/read,
TalkBox carrier/windowed input writes and complete LPC frame validation
only at LPC calls. Scalar state checks retained before/after processing.
TalkBox LPC arithmetic remains inherited original; a nonfinite LPC
frame latches fault before further rendering; no transactional DSP
prefix rollback claimed. Processor already discards scratch and
latches failed effect, no new allocation/lock. No change to original
valid-sample arithmetic, parameters, project state or latency.
Leslie read bounds and pre-cast finite check protect derived address;
previous reference behavior for invalid address is not a fidelity goal.

Added portable exact PCM and final-buffer oracle against unchanged
references, 3 rates, 4 block sizes (including single sample), 3
configurations, 400 blocks each per effect (43200 total expected),
plus nonfinite write and frame tests, invalid address/cursor/order.
This candidate and test are NOT locally compiled/executed (current
container cannot resolve GitHub for full source checkout); native
Windows check will compile and run exact product+reference sources.
No local PASS or performance improvement claimed until results.
Existing callback timing mode rerun for comparative evidence; trigger
one combined Windows run. Dense automation setter costs, remaining
JUCE callback lock, output gain/fidelity and full audit remain open.
EMU unchanged.

### MDA-05 — checked-write compile correction and original cascade gain

Windows 2fff538 run 47460762381 job 145485454291 failed in portable
compilation, missing explicit <initializer_list> in the new
self-contained RackCheckedBuffers.hpp. No portable/native execution
or timing result from that run. Add the required include and
explicit <type_traits> to regression. No DSP arithmetic change.
Actual local exact corrected header and test hashes verified:
b6eacdfe0a0a897f68f5ba967275090835ea52df,
40536bbbba83eb868816856c739097331cfc0841.
Reconstructed exact original base class excerpts checked against
pinned Batch7/Batch8 contents (extent, base31 uint32 checksum):
Combo 6044/263418630, Leslie 3673/890224242, TalkBox
3892/2483810154. Local GCC Release NDEBUG strict FP with Werror and
ASan/UBSan/float-cast-overflow each passed 43200 bit-identical
reference blocks (14400/effect), final buffer comparisons, invalid
write/frame/index/order checks. Negative disabling checked store
fails at line 71, exit 134. Base headers contain only the exact
relevant classes locally; full RackKernel/Windows VST3 still unrun
for this candidate. Retry consolidated native build after actual
compile and test evidence. Need comparative timings before PASS.

Original gain diagnosis: separately compiled original Delay and
Leslie reproduce the extreme unautomated 12-stage peaks from prior
actual VST3, all 18 rate/block combinations near matching. Largest
original peaks 197.348145 FS Delay, 836.715515 FS Leslie; detailed
stage counts and verified source identity in
docs/ORIGINAL-CASCADE-GAIN.md. Actual local Release and sanitizer
probe outputs identical. Peak-only comparison, not full fidelity.
No added limiter or gain normalization; headroom policy remains
open, no safe-listening claim. Native timing, JUCE callback lock,
MDA-06 and full audit remain open. EMU unchanged.

### MDA-05 — local paired dense-automation timing

Rechecked recovered local exact corrected sources b6eacdfe0a0a897f68f5ba967275090835ea52df
and 40536bbbba83eb868816856c739097331cfc0841; Release and sanitizer binaries
each reran 43200 exact reference blocks with buffer and fault comparisons.
Native corrected candidate cc200380 run 47461716902 still in progress at
start of continuation. The preceding run's compile error was an omitted
initializer_list include; fix already committed before this continuation.

New paired local diagnostic compares the original processing plus full
buffer scans against the corrected checked-write implementation with
identical per-sample parameter ramps at 96 kHz, one and twelve serial
instances, 64 and 128 samples. The originalScan baseline models the
old expensive array checks, not all old VST3 scalar/wrapper work.
64 warmups and 500 measured calls per profile, alternating execution
order. TalkBox dry control .7 to avoid a silent cascade. All outputs
equal numerically sample-for-sample, 649728 stereo frames including
warmups across 12 profiles; no output normalization. Actual GCC
Release NDEBUG strict FP with Werror on local Linux; timing is wall
time, no ASIO or native qualification. Source verified by blob
fcc531f5afff336805ace31a772ffd71853d9ff1. Reproduce in MDA-RetroRack:
g++ -std=c++20 -O2 -DNDEBUG -ffp-contract=off -fno-fast-math -Wall -Wextra -Werror tests/probe_checked_buffer_timing.cpp -o timing && ./timing

| DSP / count / frames | p99 old/new us | max old/new us | misses old/new |
|---|---:|---:|---:|
| Combo 1 64 |68.391/4.297|122.050/23.986|0/0|
| Combo 1 128 |137.843/8.463|207.496/49.704|0/0|
| Combo 12 64 |694.124/74.009|1027.836/114.800|8/0|
| Combo 12 128 |1291.545/128.119|1551.809/190.471|3/0|
| Leslie 1 64 |34.481/18.157|103.633/37.144|0/0|
| Leslie 1 128 |60.720/16.264|177.092/76.052|0/0|
| Leslie 12 64 |164.393/92.297|171.443/178.403|0/0|
| Leslie 12 128 |315.815/171.032|428.182/268.876|0/0|
| TalkBox 1 64 |264.940/116.012|507.929/142.861|0/0|
| TalkBox 1 128 |421.382/129.531|539.686/161.578|0/0|
| TalkBox 12 64 |3313.278/1522.966|7137.599/2612.294|500/23|
| TalkBox 12 128 |5999.882/1556.957|7469.448/2089.418|500/42|

The 12-TalkBox LPC frame cost is still a real bottleneck; do not
infer a complete fix from the reduction. Need actual Windows
comparison and realistic per-effect workloads before altering LPC
arithmetic. No new build, no production DSP or state changes here.
Original gain/fidelity, JUCE callback lock, ASIO and full audit open.

### MDA-05 — native timing improvement, unresolved reference failure and LPC research

Actual cc200380 Windows run 47461716902 job 145488642414: module compiled,
14/14 public host mode invocations returned zero, but only 65/66 portable
regression groups passed. test_checked_buffer_effects failed at line 49
(exact PCM comparison) without identifying the effect or sample. Overall
workflow FAILED; no sealed artifact and no release qualification. Diagnostic
commit b6c009e adds first mismatch effect/rate/scene/block/sample and
hex float/bit patterns, retaining exact comparison and flushing completed
effect reports. Not yet executed on Windows.

64 profiles / 32000 actual VST3 callback timings: elapsed deadline misses
3022 -> 42. At 96k/64 frames, automated 12 Combo p99 5487.6 -> 238.1 us,
12 Leslie 886.6 -> 244.9 us, both 0/500 misses; 12 TalkBox p99
19065.2 -> 1053.6 us, still 21/500 misses (another 21 unautomated).
The TalkBox native default profile is silent; not adequate for full LPC
sound or worst-case performance. Native ASIO NOT RUN.

Standalone complete LPC frame research 7ab35e6: original lpc and
lpc_durbin methods extracted from Batch8DSP.hpp (blob
d98502ccbf53e9dfb4f2ba41ddffae9f694d6d70). Only correlation traversal
changed; each lag accumulates the same terms in the same order, independent
of other lags. The local equivalent source (without copyright comment)
was compiled and run with GCC 14.2 Release, ASan/UBSan, and Clang Release:
each 6000 bit-identical full LPC frames, 5760000 active output samples,
4320000 nonzero, including zero/near-zero, impulse, DC, noise and tones.
A deliberate 0.99 correlation scaling mutation fails n=130/o=0/scene=1
with exit 1. Unpaced GCC Release full-frame p99 (1000 paired calls/order,
1567 samples) old/new 96.168/65.099 us (9), 362.842/156.639 us (28),
247.688/175.991 us (47). Maxima fluctuate with local scheduling.
Autocorrelation-only probe independently rerun: 1275000 bit-identical
values; mean speedups 3.19/5.07/7.96 on this run. Not full DSP,
native MSVC or host callback evidence. No production LPC change yet,
no relaxation of failed exact PCM gate, no new CI requested in this
continuation. Gain/headroom, JUCE callback lock, ASIO and full audit open.
EMU unchanged.

### MDA-05 — Leslie MSVC scalar math distinction

Native run 47464709986 (85e2e5b, job 145498536424) compiled and
executed all scoped diagnostics. Combo, TalkBox and faults passed;
unmodified direct Leslie exact PCM still FAILED. First state differences
were trigonometric modulation words (not cursor/ring position).
Disabling MSVC intrinsics alone did not remove the difference.
With both original and checked routine using the same out-of-line
scalar sin/cos calls, 14400 blocks and 5068800 output words are bit
identical. Unmodified reference differs in 6515 words, max absolute
9.68575e-7, relative RMS 1.39518e-8. This supports call-site math
rounding rather than an altered DSP equation; not a claim that the
unmodified native binary is bit-identical. Full TalkBox LPC 6000 frames
5760000 words passed Windows, 4320000 nonzero.

Candidate makes Leslie scalar calls explicit in production, using the
same arithmetic, not changing gain/filter/motor coefficients. An exact
matched-math reference remains mandatory; separately compare untouched
original with quantitative gates of 16 float eps times max(1,peak)
and 4 float eps relative RMS, per scene and aggregate, with negative
controls. These are explicit conservative engineering thresholds for
this single-effect finite fixture, not a proven general error bound.
The previous strict direct comparator remains callable as
leslie-original and is not reported as a PASS. This is a deliberate
change to qualification interpretation, not a hidden relaxation.
Current candidate has not yet been executed. Native VST3 timing,
non-silent TalkBox workloads, gain/headroom, ASIO and full audit open.
No EMU changes.

### MDA-05 — scoped DSP gate passed; consolidated native qualification

Windows run 47465013111 at 368f1523eab68c3e97ef9b979c12cbe6aafe50a6:
Combo, Leslie matched scalar and TalkBox each 14400 exact reference
blocks and final buffers; faults pass; 6000 complete LPC frames
5760000 output words bit-identical; separate untouched Leslie original
comparison passes numerical gate (5068800 words, 6515 bit differences,
max 9.68575e-7, relative RMS 1.39518e-8, worst scene 3.8967e-8).
This is sufficient to stop the scoped numerical investigation; no further
micro-optimization unless whole-plugin measurements identify a practical
problem. The strict unmodified original bit-comparison is not PASS.
Now run the full Windows VST3 and portable suite, including both
non-silent TalkBox workloads. No change to gain policy, no release seal,
no EMU changes. Native ASIO, editor, full original comparison and
headroom policy still open. Historical probe excluded from default build.

### Whole-rack public host regression candidate

Added all-effects host mode: 35 named FX at 3 rates, 72 irregular
callbacks per sequence with asymmetric audio and periodic silence, actual
public state round-trip and repeat render, independent dry bypass PCM,
finite output and measured per-effect sample peak. This is a fixed
configuration integration fixture, not original DSP fidelity or a safety
limit. Silence is reported, not automatically claimed functional.
Not executed on this commit. Existing Windows run 47465319330 is still
building its prior pinned source; no new native run requested here to
avoid cancelling it. Original effect equations unchanged. No output
limiter added.

### Consolidated Windows result and remaining practical gates

Run 47465319330 at 5efe57a486694eeaf8e108291253211327e4a352,
job 145500546556, native module SHA-256
85bcc52c81ed2c1898432140588b49a1ec1125801980ea528165ea9511b573a7:
68/68 portable suites, 14/14 public host modes passed. 86 timing profiles,
43000 callbacks, 80 elapsed deadline misses, all in 12 active TalkBox
cascades at 96k/64 or 128 (21+21+38); all original silent TalkBox
profiles, single active TalkBox, four-effect rack and other tested chains
had zero misses. Not physical ASIO. No blanket requirement that twelve
maximum-quality vocoders fit 64 samples on arbitrary hardware; report
actual limit, not a realtime PASS. Original gain issue remains: 836.7155
FS Leslie, 197.3481 FS Delay, 18.20108 FS live TalkBox. No arbitrary
limiter; decide user-visible output trim/warning and safe monitoring
before release. Added native HWND lifecycle/resize with concurrent
audio, and integrated the previously prepared all-effects test into the
next consolidated run. New tests NOT RUN at commit. No release package.

### Native whole-rack result and output observation candidate

Run 47468142295 at d10f802cd894097537e7ed915eeebf8d69b7a8bf,
job 145509921037, module faf3645522126548d49563b6efa86559b356bd6049c490fe9b850501404a0535:
68/68 portable groups, 16/16 host modes, 105/105 all-effects recall/bypass
cases and 7491960 compared words; native HWND 10 cycles with 1252 full
stereo callbacks. Six silent cases (RePsycho untriggered and TestTone
silence mode) are not active DSP evidence. Updated fixture uses a
triggerable threshold and a sine mode with independently calculated
amplitude, all 105 cases now require nonzero active PCM. Native timing
55/43000 deadline misses, all 12 live TalkBox at 96k/64 or 128.
Single active TalkBox and four-effect chain zero misses. Single-effect
BeatBox peaked 1.2483284 FS; severe cascade peaks still reproduced.
Added read-only output sample peak (post-master/host bypass) and latched
overload/invalid warning in the editor; manual acknowledgement only,
no DSP, parameter ID, state, gain or limiting change. Warning is NOT
hearing protection or a guaranteed true-peak ceiling; actual output
safety policy remains open. Candidate test and native run not executed
at commit. No EMU changes.

### Active effect and output peak qualification

Native run 47469915610 at b0281430252dc67a5ca252bed829ab3a56370b01,
job 145515726562, module 60a4a860cfa0ac07ab96a6ae1962703502f38827d7f5de0061ca0cadcbd77449:
69/69 portable groups, 16/16 host modes, 105/105 active-effect cases
with nonzero output, 7491960 compared words, 10 native GUI cycles
and 1118 concurrent stereo callbacks. OutputPeak unit tests pass
stereo, 0 dBFS boundary, overload, invalid, latch, acknowledgement
and unchanged PCM. No direct visual warning integration assertion.
42/43000 deadline misses, solely 12 live TalkBox at 96k/64.
All tested 128/512 profiles and single live TalkBox passed measured
deadlines; unpaced native host, not ASIO. No new sound change.

### Master Mix recall correction candidate

Source review found that Processor::adopt changed activeMaster on
project epoch replacement but left the SmoothedValue current value
inherited from the previous project. Therefore the next audio callback
can use the old project's mix during a nominally atomic new-project
recall. Candidate resets the smoother only on epoch adoption; activation
replacement records the coherent activation snapshot so an edit after
recall but before activation is not overwritten. Normal live mix edits
retain 5 ms smoothing. New public VST3 mode master-recall checks the
first complete stereo callback for 39 transitions (three rates, both
ordinary and empty queue paths, cold activation), saved mix, and
independent live smoothing trajectory. Prior failure inferred from
source, not yet reproduced on the native binary; new test NOT RUN.
No changes to original effects or parameter/state layout.

### Output policy decision remains open

Original cascades can produce +58.45 dBFS sample peaks. A visual
warning is not protection, and normal floating point DAW headroom
does not guarantee safety at the hardware output. Recommend explicit
rack output trim and, subject to owner approval, an optional output-only
ceiling that never changes samples below its threshold. A forced
limiter alters above-threshold PCM and must not be silently added.
No claim of a hardware sound-pressure limit. Current build not
approved for listening or release. Native ASIO, full independent
original fidelity, complete audit and licensing qualification remain
open.

### Master recall qualified; output trim candidate

Run 47471554644 at 4467cf90e4cdcd1816bea0d5c845fbaccc19acee:
69/69 portable tests, 17/17 native modes, MASTER_RECALL 39 transitions,
4992 stereo frames, live smoothing pass. 105/105 active-effect cases;
10 native editor cycles with 1134 stereo callbacks. 51/43000 deadline
misses. Module ca529715a745a976163f32bcf44894e8185645eb7efe6bcbfe52ed59ebbb3b23.

Output trim candidate: append lane 450, preserve all prior IDs; unity
default and exact identity, 0 mute, interior -80 to 0 dB. Distinct
post-master automation stage so trim edits do not split original
effect processing. Host bypass stays dry and unaffected. 5 ms
amplitude smoothing for live edits, reset on new project recall.
MDR1/MDR4 default-unity byte layout unchanged; MDR5/MDR6 append
normalized trim before CRC when non-unity, including PCM envelopes.
New GUI control, original effect arithmetic unchanged. No automatic
limiter implemented; trim is not hearing protection. Candidate
native build and verification NOT RUN at commit. Additional state
compatibility and trim automation tests still needed. No final release.

### Output Trim native qualification and compatibility completion

Run 47473996804 at 6934531c7c4e3d46513cc79466ff1f10f58bd5a2,
job 145529006197, module 65aa51bd5996b5574c06ca0d5b421300ca735813c3b7192d9587e093f8cea33a:
70/70 portable groups, 18/18 native modes, 105/105 active-effect
cases, 10 native GUI cycles / 1158 concurrent stereo callbacks.
OUTPUT_TRIM 30 cases exact unity/mute, attenuation, bypass, rollback;
1000 independent dB gain checks PASS. 21/43000 deadline misses,
only 12 live TalkBox at 96k/64 with automation. Not ASIO.
Added independent actual VST3 offset-59 trim automation/slew/flush
checks and trimmed Looplex, BeatBox and VocInput saved-state and
complete playback checks, preserving original recorded payload
bytes. No product DSP change. Added checks NOT RUN at commit.
No further feature expansion planned. Remaining gates: independent
original fidelity inventory, formal audit, exact-build validator and
DAW/ASIO; authorized package not yet provided. The existing output
trim and overload indication do not constitute a safety ceiling.

### Trim compatibility native result and activation bypass audit

Run 47474821308 at 2f3fa19e36980700700701666b93f921984720e4,
job 145531662917, module bd43ba77f7a5d4f3644d9e1400774b9fed4e8786be88a495e65b6796c103d60d:
70/70 portable suites, 18/18 native modes, 105/105 active-effect cases,
7491960 compared words, 10 HWND cycles/1237 concurrent stereo callbacks.
Trim offsets/flush and recorded/seeded states passed. 83/43000
deadline misses; not native ASIO qualification.

Self-audit source finding: rebuildState initialized new row wet smoother
to 1 irrespective of saved bypass, and retained same-rate Looplex kept
its previous wet setting across stopped edits. Cold activation,
reactivation and rate change can therefore leak wet audio during the
5 ms ramp even when the saved module is bypassed. Reset row smoother
to the coherent activation snapshot at the quiescent activation boundary.
Keep normal live bypass smoothing unchanged. New public host regression
40 cases includes ordinary/empty-queue processing, stopped edits,
rate changes and retained recorded Looplex. Existing all-effect global
bypass test did not cover this defect. Source-derived finding; prior
native reproduction and new native checks NOT RUN at commit. Also
extend 105 all-effect integration cases with fresh offline instances
and exact stereo comparison with realtime. No original DSP edits.

### Current original-routine diagnostic prepared

Pinned candidate ab70b763ee004d2a0bb74088fb0eeacfc848fb92, engineering 3ddf6bda8e480c885a75ff7604405646dcbac69f. Native run 47476617290 is still compiling VST3 at the time of this change; its portable step succeeded. Do not cancel or duplicate that run. New explicit target probe_original_rack compares the actual current RackKernel with ten separately extracted pinned original VST2 source-reference headers, 34 effects, three rates, two scenes, 32768 frames per scene and irregular blocks. Original and product input storage isolated, legacy pointer padding, independent max/relative RMS, bit differences, activity, peaks and finite status. A deliberately different sample and NaN must be detected. No arbitrary numerical fidelity threshold or sound-equivalence PASS. Original Looplex comparison remains NOT RUN; the existing public recording oracle is a distinct functional check. Diagnostic not compiled/executed in this continuation: direct GitHub DNS access in local container unavailable, existing native workflow not interrupted. No product DSP change.


Native run 47476617290 at ab70b763ee004d2a0bb74088fb0eeacfc848fb92 completed successfully, job 145537472389, module 1ac8526321404f4a7ccfb9929732d1b5226e1577e8ccb0c860e62b75e51f1690. 70/70 portable, 19/19 public modes, 105/105 realtime/offline equality with 9989280 compared words, 40/40 module bypass lifecycle cases, 10 native GUI cycles/1179 concurrent callbacks. 82/43000 deadline misses (12 active TalkBox only at 96k/64 or 128). Actual native ASIO remains NOT RUN. The intervening commit 5d740e3 adds only an audit diagnostic, its CMake target and documentation; no product code change. Scoped native workflow extended to execute that diagnostic alongside the existing reference checks, avoiding another full JUCE compile. No assertion of original sonic equivalence, complete audit or release readiness.


Run 47477479415 (job 145540275499, 5c1045e1) executed 204 current RackKernel/VST2 extracted-original cases: 186 bit-identical (including three silent TestTone defaults), 12 Dynamics/BeatBox cases with max absolute error 1.1920929e-7 FS, six RezFilter cases max absolute error 0.00295107812 FS / worst relative RMS 0.00138309504 (deliberate lattice stability change). All 204 completed without numerical faults. 31/34 effects exact in all six sampled scenes; this is not exhaustive fidelity. Dynamics negative-ratio modification is not covered by these ordinary compression scenes; its independent law tests remain distinct. The original source Looplex blob was inspected, including actual processing, initialization, controls and idle/MIDI paths. New scoped 18-case original-routine diagnostic uses the exact replacing body except an isolated MSVC-compatible RNG, no legacy event/timer wrapper. Independently compares monitor PCM, recorded 16-bit words and playback including deliberate first-frame restart correction. New diagnostic NOT RUN at commit. Original MIDI/legacy timer behavior excluded, as documented; no product changes. No full audit or release approval.


Run 47477738473 (job 145541097444, commit 4912274) completed the original-routine diagnostic for all 35 effects. 204 RackKernel cases plus 18 Looplex scenes, 147456 exact monitoring words, 294876 compared playback words, 597 differing recorded words, max 1 LSB, maximum playback error 3.05175781e-5 FS. Original first unwritten-frame gap corrected (max 0.189971924 FS); the initial frame difference is intentional, not numerical equivalence. Prior 34-effect results reproduced; extracted-reference comparison is scoped, not full original binary/parameter/automation fidelity. No DSP changes here.

Activation audit: the pinned JUCE setActive uses a scope guard that unconditionally publishes the requested active flag and returns success after void prepareToPlay. Processor explicitly catches preparation failures and leaves prepared=false; the prior wrapper cannot convey them. Candidate checks readyForAudio after prepare, catches bad_alloc in the wrapper activation path, keeps active=false on failure, rejects inactive nonempty audio before remapping/queue publication, retains inactive zero-sample flush, and rejects negative setup block sizes and undefined mode values. Added actual public VST3 18 rejection, six inactive flush and six valid wet render cases. New native tests NOT RUN at commit. Allocation failure propagation is source-derived and remains NOT RUN with actual allocator failure; no test-only fault injection in distributable binary. Stock callback locks and native ASIO still open.


Independent qualification preparation, current candidate 63abd6c: native run 47478144020 (job 145542395716) is still compiling; do not cancel. Verified Tester candidate 0.3.3 at 76cc9a941372345580c33de6785bb944184fec32, own successful native workflow 44775406400, SDK v3.8.1_build_84 exact 3cdf9ca5d1f5b1b21e0a86832aa4abe55607bd96. Inspected actual CMake, report identity paths, launcher/validator wrapper and production workflow fixture checks. Added tests/run_independent_qa.ps1 for exact supplied bundle: fresh Tester build, source and SDK pins, native guard/timing/validator selftests, independent GoodControl and BadNaN controls, full production Tester launcher, actual validator counts and complete report logs, module hash before/after. Warning/inconclusive is not PASS. Script NOT RUN (current container has no pwsh; existing Windows run not interrupted). No plugin arithmetic, resource or interface changes. Independent verification is still NOT RUN on the current exact binary; native ASIO, complete source coverage and owner release decision remain open.


Native run 47478144020 at 63abd6c5a9e14d1617249a4e5ebb4d6b9bfb7a00, job 145542395716, module SHA256 536476a039e42a6196c2b84893b482aa8e84aeeead982218ab61d37dbabf7dfd: 70/70 portable, 20/20 public modes, 105/105 offline/realtime cases, 9989280 compared words, 10 editor cycles/1167 callbacks. ACTIVATION_GUARD 18 rejected operations, six inactive flushes, six correct wet audio cases. Allocation failure injection NOT RUN. Timing 58/43000 deadline misses, ASIO NOT RUN. No artifact was retained in that run, so a new consolidated native build is necessary for independent QA on the exact same module. Integrate the pinned independent Tester/Validator script directly into mda-native.yml after the existing gates; no additional public binary artifact or distribution. Fix PowerShell function stdout contamination (native diagnostic output to host, return structured result only); explicit handling of expected nonzero native exit codes. New integrated execution NOT RUN at commit. No product DSP or source changes. Full audit and release remain open.


GUI review: Output Trim text conversion previously treated unparseable strings as zero dB (JUCE getDoubleValue returns zero), unexpectedly restoring unity from a muted/attenuated state. Replace it with a strict complete-string parser, accept decimal comma/point, optional dB suffix and Mute; reject malformed/nonfinite/out-of-range input and preserve the current slider value. Actual standalone GCC Release and ASan/UBSan tests passed 1000 gain cases, 801 dB text round trips, 11 valid syntax cases, 20 invalid cases. Locally tested expected blobs c70074063eccaf62720cf7dbe0e586b113901028 and cd71f63b424ddd47112b422e4247a515f470c539. Actual GUI integration and Windows regression NOT RUN. Running independent QA 47479117766 at previous candidate 7810279 is not cancelled; only these targeted product/test files changed, no workflow trigger. Its evidence will need to be scoped to that candidate, not claimed for this GUI correction. Also observed by source review: the existing finite 32-slot reservation policy intentionally prevents bank reuse; capacity can be exhausted by sequential deletions even with fewer than 32 active rows. This remains a documented usability limitation, not silently changed at the cost of misrouted host automation. Native actual text editing, user interactions, all fault paths and FULL AUDIT remain open.


Independent Windows run 47479117766 at 7810279171929f8106653639a8c4b661f57a653c, job 145545567150, module 71f01e2dc4d8a7670d87b4e4e9ab83fcf828c995a0ada4e20d749e87adad443f: independent GoodControl and BadNaN controls passed, Steinberg 47/47, 125A Tester 42 PASS / 4 WARNING / 0 FAIL. Three warnings arise from intentionally unsupported 192k setup: 40/50 setup combinations, 15 actual profiles plus five rejected, no processing failures. Validator also records unsupported 32k/192k. Do not silently expand supported rates or relabel independent WARNING as PASS. Remaining warning: 32 EnterCriticalSection attempts in 32-bit process, 0 observed imported heap calls. Actual pinned JUCE wrapper uses blocking callbackLock both normal and automated processing, plus FL-specific lifecycle mutex at process entry. Preserve suspension exclusion with JUCE ScopedTryLock at entry before touching context, queue or buffers; on contention return failure with no accepted automation/audio, remove inner redundant blocking locks, release before outgoing host notifications. FL process guard uses try-lock while lifecycle/control paths retain blocking behavior. Exact CMake transformations checked against actual upstream (17 unique replacements), no remaining inner blocking callback-lock statement. Added six native competing-callback cases at three rates, ordinary and queued contender, owner paused in actual public queue, verify early rejection, unchanged buffers/state, owner and subsequent wet PCM. Native execution, direct FL-host contention and actual suspension contention NOT RUN. The normal host must serialize callbacks; this test deliberately violates that contract to check bounded failure. The previous timing diagnostic had 117/43000 deadline misses; ASIO NOT RUN. GUI text correction from b5b4b59 included in next build. No DSP or sample-rate expansion. QA WARNING remains open; full audit not complete.

## Historical research checkpoints

Early research: all 35 effects had research implementations, while product
integration and host qualification were open. The initial 79,368 scoped
original-routine comparisons are historical evidence. The progression below
records the actual scope of each earlier checkpoint.

[Driven-gain study](research/portable-pilot/REZFILTER-DRIVEN-GAIN.md): identical stationary transfer retains excessive gain near the stability boundary; a verified stationary sinusoidal gain oracle is available. Neither a release policy nor a complete driven-input safety bound has been established. RezFilter remains BLOCKED.

[Conditional resonance projection experiment](research/portable-pilot/REZFILTER-PROJECTION.md): 390870 coefficient-grid cases across three experimental budgets; admitted stationary settings unchanged, others restricted. Arbitrary driven-input counterexample remains; no production budget or safety claim. RezFilter remains BLOCKED.

[Integrated RezFilter research candidate](research/portable-pilot/REZFILTER-INTEGRATION.md): 78 stationary impulse comparisons, 216 partition/timed automation comparisons, sanitizer and negative control executed. All 100 extreme driven automation scenes latch. Full modulated original comparison, recovery and host/realtime qualification outstanding; BLOCKED.

[Fast projection experiment](research/portable-pilot/REZFILTER-PROJECTION-FAST.md): 521160 grid plus 100000 random coefficient cases, local restricted-coefficient microbenchmark 6.29–6.90x faster. Separate integrated fast candidate passes same limited release checks, all 100 extreme driven scenes still latch. NOT realtime or product qualified; BLOCKED.

[Gain fault diagnosis](research/portable-pilot/REZFILTER-GAIN-DIAGNOSIS.md): 600 paired driven automation scenes; all 301 strict latches are finite output budget violations, not numerical faults; analytically valid original 2 FS signal is muted by strict policy. Wider diagnostic policy NOT release-safe. Separate rack gain/overload contract from numerical failure handling. Continue shared rack integration research without auditioning blocked RezFilter. All 35 effects remain in scope.

[First rack pilot](docs/RACK-PILOT.md): six actual pinned kernels connected, 2160 exact serial-chain comparisons (all 720 orders at three rates), reorder/bypass, independent states, buffer and numerical fault probes, sanitizers and traversal negative. Exclusive-owner research only; 29 remaining adapters and full product integration/host/realtime/state/GUI qualification open. Finite overload is not silently limited. No release.

[Configuration recall pilot](docs/RACK-STATE-PILOT.md): versioned in-memory snapshot, transactional validation, fresh instance IDs, original constructor/edited distinction; 48 exact recall blocks and 84 invalid-state rollback blocks. Existing rack regressions rerun, sanitizer and negative control executed. Still six integrated effects, no serialized DAW state/host automation contract or release.

[Adapter extension](docs/RACK-ADAPTERS-02.md): 8 of 35 effects now connected, DeEss and RoundPan added via shared variant dispatch. 192 exact direct-chain and 192 recall blocks, prior rack regressions rerun, sanitizers and stereo negative control executed. Remaining 27 adapters and all host/GUI/realtime release gates open.

[Bandisto and Loudness rack extension](docs/RACK-ADAPTERS-03.md): ten connected research DSP kernels, shared variant extended without changing source routines. 864 exact direct serial and 864 recall comparisons, 40 mixed-chain blocks, rollback/reset checks, sanitizer and detecting negative; previous rack/state and DeEss/RoundPan tests rerun. 25 adapters remain. Research only; production and safety gates unchanged, RezFilter remains BLOCKED.

[SubSynth and Stereo rack extension](docs/RACK-ADAPTERS-04.md): 12 connected research DSP kernels; 720 bit-exact direct and 720 recall blocks, rollback/reset and numerical fault checks, detecting negative and all prior rack regressions in Release and sanitizer modes. 23 adapters remain, no original DSP changes. Dynamics/Splitter unresolved, RezFilter BLOCKED; production gates open.

[Splitter rack extension and Dynamics diagnosis](docs/RACK-ADAPTERS-05.md): 13 connected research DSP kernels. Splitter 648 bit-exact direct and 648 recall blocks; 216 blocks expose resume-versus-setter divergence, detecting negative and prior regressions passed. Dynamics 3,084 analytical-pole sweep scenes, peak 1010.10089 FS with input below unity; Dynamics BLOCKED, RezFilter BLOCKED. 22 adapters remain; original DSP unchanged, production gates open.

[Delay and ThruZero rack extension](docs/RACK-ADAPTERS-06.md): 15 connected research DSP kernels; 1,200 bit-exact direct and 1,200 recall blocks, 918 nonzero tail blocks, per-instance large Delay storage, allocation-failure rollback and no allocations observed during tested render/reset/prepare. Detecting negative and all prior rack regressions passed. 20 adapters remain; original DSP unchanged. Dynamics/RezFilter BLOCKED; all product gates open.

[DubDelay rack extension](docs/RACK-ADAPTERS-07.md): 16 connected research DSP kernels, 14,688 bit-exact direct and 14,688 recall blocks, 925 nonzero tail blocks, new sanitizer/negative passed, all previous rack tests passed in Release. Prior sanitizer suites not rerun this turn. 19 adapters remain, original DSP unchanged; product gates open.

[MultiBand, Ambience, RePsycho and Detune](docs/RACK-ADAPTERS-08.md): 20 connected research adapters including provisional Detune; 13,824 exact direct and 13,824 recall blocks, sanitizer and detecting negative passed. Detune legal control can round to out-of-bounds read index; preflight containment verified, production boundary fix outstanding. Seven prior Release suites passed; DubDelay rerun timed out (NOT PASS). 15 adapters remain, original DSP unchanged; product gates open.

[Detune endpoint correction](docs/RACK-DETUNE-ENDPOINT.md): physical ring endpoint wrapped only for otherwise invalid read index; 768 exact oracle blocks, 18 actual endpoint reads, sanitizer and batch-five Release passed. 20 research adapters connected; product qualification outstanding.

[Tracker and Vocoder rack extension](docs/RACK-ADAPTERS-09.md): 22 connected research adapters. 6,912 exact direct and 6,912 recall blocks, sanitizer and detecting negative passed. Detune positive boundary test updated and passed with endpoint oracle. Seven earlier Release suites passed; DubDelay/batch5 reruns not confirmed. 13 adapters remain; original DSP unchanged; product gates open.

[Combo, Leslie, Shepard and Dither rack extension](docs/RACK-ADAPTERS-10.md): 26 connected research adapters. 23,040 exact direct and 23,040 recall blocks; 1,152 rollback and reset probes; sanitizer and detecting negative passed. Dither defined arithmetic preserved, otherwise undefined int32 conversion faults safely. Prior suites not rerun. Nine remaining; product gates open.

[VocInput, TalkBox and TestTone rack extension](docs/RACK-ADAPTERS-11.md): 29 connected research adapters. 6,912 exact direct and 6,912 recall blocks, 13,248 long-mode generator blocks, new configuration-only pitch seed, sanitizer and detecting negative passed. Prior suites not rerun. Six remain; product gates open.

[Degrade rack extension](docs/RACK-ADAPTERS-12.md): 30 connected research adapters. 11,520 bit-exact original-routine and 11,520 recall blocks, eight fault/latch/reset probes, sanitizer and detecting negative passed. Guard only before undefined int conversion; pinned source unchanged. Previous suites not rerun. Five remaining; product gates open.

- W24 (2026-12-08): 126/126 portable MSVC PASS (including new SA37/38); actual plugin compile C2668 FAIL (MemoryBlock/span overload ambiguity). All subsequent native checks NOT RUN. Named span entry point correction applied; no DSP change. Reuse W24 portable evidence on unchanged inputs; native correction confirmation required. See SELF-AUDIT.

- W25: native build and SA37/38 corrections PASS; 32/32 host, 6/6 GUI, 47/47 validator, 48/48 SDK stream; W24 126/126 portable evidence reused. Tester 43/3/0, strict FAILURE solely 192k warnings. Practical timing 15500/0; extreme TalkBox 42/43000 total. PE inventory recorded. See latest SELF-AUDIT and CODEX-HANDOFF. Independent and physical qualification open.


### W26 (2026-12-08)
Exact candidate 27d2068ae6bbcf7a74c1e7fb01a4d64fe2d857f7; [native run 47974215731](https://github.com/challanger2000/125A-RetroRack/actions/runs/47974215731). SA39 native contention PASS (10 cases, 1280 exact PCM words, zero blocked, 10 GUI notifications); 32/32 public host, 6/6 GUI, Validator 47/0, SDK stream 48/48 PASS. W24 126 portable groups reused with unchanged-input guard. Tester 43/3/0, strict job FAILURE solely known 192k warnings. Practical timing 15500/0; diagnostic 43000/42. Exact module 8db814b6f39153d589aebbb81a514a224773ab9d69ceec74d5b56fabe76fd986. Native correction qualification closed; no further duplicate build. Independent review can proceed on this candidate; full external semantic/attribution scope, physical DAW/ASIO/GUI/listening, clean machine, actual authorized package/licence still unverified. FULL AUDIT not declared complete.
