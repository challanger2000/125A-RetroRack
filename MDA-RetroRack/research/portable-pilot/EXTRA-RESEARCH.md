# Second portable pilot: direct source adaptation

Four additional original mda FX: DeEss, RoundPan, Bandisto, Loudness. Pin pluginguru/mda-effects 66d0536c142af567bb2fe4f547aa61379faaca00. OriginalExtra.hpp independently extracted from the four exact upstream .cpp blobs; setters, replacing bodies and Loudness table/resume preserved (comment/whitespace removal only). Constructors reproduce actual source defaults with explicit zero history for DeEss and Bandisto (omitted by upstream). DeEss constructor calls setParameter(0,.5), superseding initial .15 value. Its stereo output is originally dual mono. RoundPan constructor uses 5/rate; its original phase wrap is block-end dependent. Loudness uses original cross-channel term z1 in the right cut path. These behaviors are preserved and not assumed to be errors in the new adapter.

Instead of rewriting these algorithms, generate_extra.py mechanically creates ExtraDSP.hpp with only safe post-increment pointers, const input, separate namespace. ExtraAdapter wraps each single-owner kernel, validates normalized controls and block shape. Tested on valid rates/finite nonoverlapping PCM or same-channel exact in-place. Constructor receives valid rate/defaults from caller, not production admission. Reset/prepare use fresh instance plus retained touched parameters; not qualified against host lifecycle or original reset semantics. No VST2 SDK.

GNU 14.2.0 Debian C++20 Release -O2 -Wall -Wextra -Werror -fno-fast-math -ffp-contract=off: 7,776/7,776 identical stereo PCM comparisons against separately executed extracted originals, 8,192 frames each, 44.1/48/96 kHz, six block sizes (1/16/63/128/512/8192), four synthetic fixtures, untouched constructor defaults, four one-parameter values and eight seeded joint vectors per configuration. Invalid parameter/nonfinite value, invalid rate, malformed block, zero-frame and in-place exact-PCM checks within every case. ASan/UBSan same result CSV (exit 0). Detecting negative: invert DeEss right output in a test-only generated header; 1,512/1,512 DeEss cases mismatch, exit 1, maximum delta 5.09632, other three unchanged. Reran original six-effect executable; 11,664/11,664 results unchanged. Total 19,440 unique positive source-routine comparisons across ten FX. This measures exact arithmetic in the tested scenarios, not independent full-plugin or full real-time qualification.

**Safety open:** highest measured original Loudness peak 723.118 FS (original output control permits +60 dB). DeEss 2.54816 FS, Bandisto 2.8907 FS. Do not audition extreme fixtures. No limiter silently added; distinguish intentional gain from instability and establish safe audition/headroom and automation policy before release. Fixed input partition used per A/B comparison; partition independence, absolute gain, live automation, denormal/DC policies, complete presets, nonfinite/extreme recovery, real audio and host lifecycle still need tests. RoundPan phase wrap and Bandisto DC bias are original behavior, not independently accepted product behavior. Original VST3 implementation vs VST2-era differences need reconciliation before reference freeze.

Build locally (from this directory):
```sh
python3 generate_extra.py
g++ -std=c++20 -O2 -Wall -Wextra -Werror -fno-fast-math -ffp-contract=off compare_extra.cpp -o compare_extra
./compare_extra
```

All files are research only. No Windows plugin build or CI triggered. 25 other FX and JUCE rack not implemented.
