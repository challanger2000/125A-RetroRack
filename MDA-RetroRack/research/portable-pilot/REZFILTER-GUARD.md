# RezFilter — isolated fault-containment experiment

Research only, NOT an approved stabilization, product safety policy, or release. Read REZFILTER-STABILITY.md for the pinned original source, derivation and measured counterexamples. Keep Batch8DSP.hpp unchanged and quarantined.

The candidate Core.step preserves the legacy float recurrence and coefficients. It checks normalized coefficient/input validity, evaluates the factorized frozen-state Jury conditions before changing state, and accepts only finite state/output within an explicitly supplied test budget. The first fault latches a typed reason, clears state and returns zero; all subsequent calls return zero until an explicit reset. No clipping, gain reduction, replacement filter or coefficient remapping. This is containment, not stabilization of the original recurrence. The arbitrary experimental budgets are not product defaults or proof of hearing safety. Abrupt zeroing may click and a valid loud original signal may fault; the GUI, feedback, recovery and host integration are NOT implemented. Do not audition this candidate.

Executed local GNU C++20 Release and ASan/UBSan/float-cast-overflow tests:
- 160 fixed-coefficient cases, 1,310,720 bit-identical single-channel samples; 45 smoothly modulated cases, 368,640 bit-identical single-channel samples. No faults, with low-level synthetic input only. These are isolated recurrence probes, not added to the historical stereo routine comparison count.
- Known static unstable coefficient rejected before any output; known alternating individually stable coefficients faulted at sample index 943, previous max output 0.494407 FS. Test-only budget input 1, state 4, output .5 FS; these thresholds are not justified for the product.
- Latch remains active on subsequent valid input, explicit reset matches fresh instance for 128 samples. Invalid input, policy, and internal-state budget tested.
- 1000 seeded arbitrary-switching trajectories, 2,048,000 output checks; all 1000 latched early (4922 samples total accepted before latch, the rest zero). This demonstrates containment only, not usable behavior or stability. No claim that these trajectories represent musical modulation.
- Both executables exit 0, identical captured output. Negative control removing only output-budget check aborts (exit 134), detecting the switched-state failure.

Reproduce from this directory:
```sh
g++ -std=c++20 -O2 -Wall -Wextra -Werror -fno-fast-math -ffp-contract=off test_guard.cpp -o test && ./test
g++ -std=c++20 -O1 -g -fsanitize=address,undefined,float-cast-overflow -fno-omit-frame-pointer -no-pie -ffp-contract=off -fno-fast-math test_guard.cpp -o test-san && ./test-san
```
The negative removes the line checking c1 against budget.output in a separate test-only copy. Original source and baseline unchanged.

Remaining: derive musically usable stable operating policy and evaluate gain/fault/transition behavior against original full effects, including previously failed batch-eight cases. No automatic decision about a product gain ceiling, muting/recovery policy or feature removal. No full filter/LFO integration, block partition or real-time measurements. RezFilter remains BLOCKED; Looplex qualification and all rack/GUI/host gates unchanged. No Actions or EMU modification.
