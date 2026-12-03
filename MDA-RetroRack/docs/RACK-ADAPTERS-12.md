# Rack adapter — Degrade

Parent da727f466dfdcae208ba3c69e6741af639ec6a46; engineering main verified unchanged at 85ca96de7ff5adb0a61928a62d27e51513107e5e. Local parent RackKernel and RackPilot matched Git blobs 2f82a792bf54cc175e3d5643f3390f93d904ce6a and 9b74b36377c30436dcfce16b816ebb83edd0a19e. Reconstructed full original Batch4DSP.hpp and matched Git blob 404477a25552b686710577d9d9a7c83641b8f40b. Prior research reading coverage retained; no shipping gate asserted.

The original Degrade quantizer converts a float to int32. Extreme finite input can make the product unrepresentable, so the derived adapter checks the representable float range before that conversion. It records a conversion fault and returns before the invalid cast; rack containment zeros the entire output block and latches until reset. Defined original arithmetic, channel histories, defaults and block-end clearing are otherwise preserved. Pinned original source remains unchanged. This is a containment mechanism for undefined conversion, not a new output limiter or production gain policy.

Actual local release and ASan/UBSan/float-cast-overflow executables: 11,520 bit-pattern-exact direct blocks against the unmodified pinned extracted routine and 11,520 configuration recall blocks; 3 rates, 3 block sizes, 5 settings, 256 blocks per case with periodic bypass and silence. Eight signed extreme input cases across both channels: numerical fault, full zero output, latch and reset verified. Negative removal of conversion guard reproduces out-of-range conversion with UBSan exit 1. Previous suites not rerun this continuation. No native binary reference or full realtime/host/state audit.

Reproduce from MDA-RetroRack:
```sh
FLAGS="-std=c++20 -Wall -Wextra -Werror -Wno-unused-but-set-variable -Wno-dangling-else -Wno-sequence-point -fno-fast-math -ffp-contract=off"
g++ $FLAGS -O2 tests/test_rack_degrade.cpp -o test && ./test
g++ $FLAGS -O1 -g -fsanitize=address,undefined,float-cast-overflow -fno-sanitize-recover=all -fno-omit-frame-pointer -no-pie tests/test_rack_degrade.cpp -o san && ./san
```
Negative: remove the quantizerInput representability check in a temporary copy, run with UBSan and no recovery; expect an invalid cast failure, not a successful render. Never ship this mutant.

30 of 35 research adapters connected. BeatBox, SpecMeter, Looplex, Dynamics, RezFilter outstanding. Dynamics and RezFilter remain blocked. Product gates open. No CI requested, no EMU changes.
