# TalkBox distributed LPC experiment — 2026-12-05

Base c23adcb0022046650fb47cb09b20cf324e5b772c; Engineering remains 3ddf6bda8e480c885a75ff7604405646dcbac69f, START-HERE blob 91a0e14dd24ff72874bbedf58962e0e8c14c444e unchanged from previous full read. Standalone research, not a production patch.

## Verified native result

Run 47480555607, job 145550201166, product b45760f06fbcb89ba48bcbf9083d74e6586af0c5, module SHA256 9c7184c31c732c21819039a5381f1c2a21fd4d6c95f27763f128b94131470ddd: portable 70/70, public host 21/21, callback ownership six cases PASS, output trim 30 cases PASS. Independent Tester 43 PASS / 3 WARNING / 0 FAIL, official Validator 47/47. All three warnings describe intentionally rejected 192k setup; callback lock warning gone. Strict independent workflow still fails on WARNING; no artifact sealed. Direct native GUI text interaction, FL-specific contention and ASIO remain NOT VERIFIED. 42/43000 deadline misses, all talkbox-live12 96k/64: 21 without automation, 21 with automation. p99 836.4 / 980.5 us, max 850.6 / 995.6 us respectively, budget 666.667 us. Do not extrapolate to all DAWs.

## Research

Reopened current RackCheckedBuffers TalkBox and original Batch8DSP TalkBox. At 96k N=1567, O=48 at max quality. Two overlapping analysis frames use LPC at wrap; all instances may burst together. Simply swapping to four-lag SSE groups or manually unrolling the synthesis loop by four did not consistently improve local full-LPC p99 across orders 9/28/47, despite 6000 exact output frame cases in both experiments. Rejected for production.

The alternative distributes autocorrelation over arrival of analysis samples and synthesis over consumption of the previous frame. For lag j, arrival sample p adds b[p-j]*b[p] with increasing p, which preserves the original per-lag addition order exactly. Durbin and lattice laws unchanged. The included standalone probe uses separately extracted current correlation and shared original-derived model; actual GCC O3 and ASan/UBSan builds returned zero: 6000 exact correlation and synthesis frame cases, 5760000 compared output words, 4320000 nonzero. Orders 0..49, lengths 130/720/783/1567/1600, 24 scenes; separate 160 repetitions of 12 simultaneous active frames with 32 decimated samples per synthetic chunk, 1920 frame pairs additionally exact. Source blob verified against actual local tested file: deec92f3afc74eff2a3f273ebe875b175a4be88d.

Release timing (microseconds, local unpaced Linux):
| Measurement | p50 | p99 | max |
|---|---:|---:|---:|
| old full-frame burst x12 |766.807|1089.293|1511.440|
| largest separate incremental chunk |44.698|226.081|663.310|
| boundary coefficient setup x12 |17.917|61.913|109.375|
| total distributed computation |967.679|1287.834|1713.275|

The incremental method trades higher total work for smaller bursts. The three timed portions are separate, not a real combined callback; their p99 values cannot be added as a measured actual callback p99. No real-time claim from this diagnostic.

Run:
g++ -std=c++20 -O3 -ffp-contract=off -fno-fast-math probe_talkbox_distributed_lpc.cpp -o probe && ./probe
g++ -std=c++20 -O1 -g -ffp-contract=off -fno-fast-math -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie probe_talkbox_distributed_lpc.cpp -o probe_san && ./probe_san

## Integration gates

The two overlapping windows must remain independently phased; preserve initial half-frame zero history. Quality automation changes O at the wrap, so accumulate all potentially needed lags, then select the current order, and freeze synthesis order for that frame. Generate each prior carrier sample before overwriting it. Existing CheckedWrites checkFrame detects nonfinite synthesis for the whole frame at wrap; lazily synthesizing can postpone detection. Must preserve numerical fault and recovery semantics or explicitly reject this architecture. Need original whole-process stereo PCM oracle, changing quality, rates, blocks, reset, dual-window scheduling, numerical fault negative tests, mixed-instance load and actual native paired timing. The diagnostic uses a shared synthesis routine for both sides, not an independent synthesis oracle. No production modification, no workflow trigger, no release claim.
