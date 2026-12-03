# Rack adapter — Splitter; Dynamics negative-ratio investigation

Research baseline d5140b57ad9b6a892b7a6ac77be5cd6a6430c461. Engineering main verified unchanged at 85ca96de7ff5adb0a61928a62d27e51513107e5e. Continue previously completed research-scope reading; no shipping gate asserted. Current local RackKernel, RackPilot and Batch3DSP identities independently matched the pinned repository blobs before editing. Original DSP routines unchanged.

Splitter: program-zero configuration only, not a new program bank or preset feature. Its original resume() recomputes pp and can alter ll, whereas incremental setters modify ff/ll without recomputing pp. From the program-zero constructor, pp remains constant under all permitted setters and ll is determined by the final parameters. Reconstruct the original constructor then replay the normalized parameter values rather than invoking resume on the edited parameter set. The shared variant adds the existing Splitter kernel, seven controls, and recursive state finiteness checks. Tests exercise three setter orders and all three frequency/level modes at three sample rates, eight consecutive 256-frame blocks, independent direct routine reference and fresh configuration recall. 648 direct and 648 recalled stereo blocks bit-pattern equal; 81 rejected state probes followed by continuing PCM comparison; 81 reset-versus-recall comparisons. In 216 blocks the separately resumed original routine differed from incremental setters. Negative mutant adding resume after replay in reset/prepare fails with exit 134. This is not a claim about legacy host preset/lifecycle equivalence or all programs.

Dynamics: in the existing original-derived mode-1 transfer g=trim/(1+rat*(env/thr-1)), negative rat places a denominator zero at env=thr*(1-1/rat). The original fallback limiter with lthr=1000 when nominal limiter is disabled does not bound output to unity. Targeted non-audition constant stereo input sweep around this analytical pole (3 rates, 4 negative-ratio settings, 257 levels, 8 x 512 frames). 3,084 cases, no nonfinite output, 2,760 above unity. Peak 1010.10095 FS; even input 0.43320331 FS produced 1010.10089 FS. Numerical finiteness is not adequate output safety. These are extracted routine measurements, not measurements of the independently loaded original binary or real musical material. No listener exposure, no limiter added, no change to Dynamics DSP. Dynamics remains BLOCKED pending a justified gain/domain policy and further qualification; do not audition these fixtures.

Executed local GNU C++ 14.2.0 Debian release and ASan/UBSan/float-cast-overflow tests, all six rack test executables and Dynamics diagnostic completed successfully; matching release/sanitizer logs. A combined sanitizer run timed out during the final build; the first five completed successfully, final Splitter sanitizer rebuilt and separately completed successfully. Detecting negative exited 134 as expected. Actual test exit status verified, not CI.

Reproduce from MDA-RetroRack:
```sh
ulimit -s 32768
FLAGS="-std=c++20 -Wall -Wextra -Werror -fno-fast-math -ffp-contract=off"
for s in test_rack_pilot test_rack_state test_rack_extra test_rack_extra4 test_rack_batch3 test_rack_splitter diagnose_dynamics; do
  g++ $FLAGS -O2 tests/$s.cpp -o test && ./test || exit 1
  g++ $FLAGS -O1 -g -fsanitize=address,undefined,float-cast-overflow -fno-omit-frame-pointer -no-pie tests/$s.cpp -o san && ./san || exit 1
done
```

Negative: after the edited-parameter replay in rebuildExtra(), add a separate statement invoking resume() on the Splitter variant only; compile and run Splitter test and require failure. The temporary mutant used -Wno-misleading-indentation for the inserted same-line statement. Do not retain mutant.

13 of 35 effects connected; 22 remain. RezFilter and Dynamics blocked, Looplex provisional. Full gain policy, other original high-gain cases, original binary reference, preset programs, arbitrary partitioning, realtime/host/state/automation/GUI and release gates remain unqualified. EMU and CI unchanged.
