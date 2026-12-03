# Looplex research kernel

Source pin: pluginguru/mda-effects 66d0536c142af567bb2fe4f547aa61379faaca00, original mdaLooplex.cpp blob 324b856acb4023ef2d2de4da42dffdaa9828156e. MIT. Actual constructor, update, replacing routine, idle, processEvents and display mapping inspected. This is a deliberately adapted single-owner research implementation, NOT a bit-exact port or a plugin.

Keep original input/pan/output/feedback coefficients, interleaved 16-bit recording, quantization and dither model. Replace original timer/idle reallocation with explicit exclusive prepare outside rendering; allocate complete stereo buffer and commit only after successful allocation. Replace inconsistent legacy event serialization (three entries written, two consumed) with typed ordered offset events; sustain toggles, resync and wheel use per-event positions, including block end. Stop first recording at actual recorded length and restart playback at zero, avoiding reading beyond the active loop. Explicit initialization and bounded quantization, finite input accepted up to 16 FS; reject malformed blocks before altering output or state. These are intentional behavior changes; source reference differences remain unqualified. Original normalized duration/reset/record control mapping and MIDI adapter, exact seed behavior, host-sample timing, allocation failure injection, overlap contract, project audio data serialization and worker-to-audio ownership remain unimplemented. No audio-thread allocations in this standalone render function; no real-time deadline evidence. No claim to solve partition dependence of original block-local dither.

Actually executed in local container: GNU C++20 Release -O2 -Wall -Wextra -Werror, plus ASan/UBSan -O1 -g -fno-omit-frame-pointer -no-pie. Twelve record/playback/feedback/reset cases (3 sample rates x 4 block sizes), separate full capacity wrap at 8 kHz, mid-block toggle and resync, invalid event, invalid prepare and invalid parameter checks. Both executables exit 0. Audio comparison is an independent expected-level check within 0.0001 FS, not original routine comparison. Negative test changes right wet contribution to left recorded channel: abort exit 134. Historical 79,368 finite original-routine comparisons unchanged and not rerun here. No new bit-exact original-reference count added.

Reproduce:
```sh
g++ -std=c++20 -Wall -Wextra -Werror -O2 test_looplex.cpp -o test && ./test
g++ -std=c++20 -Wall -Wextra -Werror -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie test_looplex.cpp -o test-san && ./test-san
```

All 35 original FX now have research implementations; Looplex provisional, RezFilter still blocked, TestTone limited coverage. Complete host and safety qualification, integration, GUI and release remain outstanding. No CI or EMU modification.
