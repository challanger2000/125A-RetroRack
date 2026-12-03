# RezFilter — numerical root-cause study

Status: BLOCKED, research only. No audible output generated or auditioned. No DSP correction or release approval.

Verified upstream VST2-era source pluginguru/mda-effects 66d0536c142af567bb2fe4f547aa61379faaca00, mdaRezFilter.cpp blob f4069b08f1390426c11f2450373337506910d07a (previously read). Independently inspected full official VST3 implementation steinbergmedia/vst3_public_sdk 586dc5e6c8012c3e4b01c79389375cbe96bdb1da, samples/vst/mda-vst3/source/mdaRezFilterProcessor.cpp blob e7a45e5d4083221e825880667176580aabeae170 and controller b2aa5f57697831514f4e763103f77750ef7a705d. Both original DSP sources use the same recurrence and permit the same excessive coefficient range. This is source-level evidence, not execution of the compiled VST3.

## Derived cause

Let i denote the instantaneous frequency coefficient and q the resonance coefficient. t=q*(2+i+1.1*i^2). The homogeneous state update on (b0,b1) is A=[[a,-i*t],[i*a,1-i-i^2*t]], a=1+i*(t-1). Trace T and determinant D give the second-order strict Jury conditions 1-T+D=i^2, 1+T+D=(2-i)^2+2*i*(1-i)*t, 1-D=i*(2-i-(1-i)*t), all positive. At i=0 the state is held, not asymptotically decaying. With q=.99 the upper frozen-state boundary is i=1.087960246, yet original parameter mapping allows 1.29. The radius at that maximum is 3.067284172. No finite precision problem is needed to explain exponential growth.

## Actual independent numerical probes

- Python standard library calculation of the Jury inequalities versus direct complex eigenvalue calculation agrees on 131199 grid points (excluding numerical marginal cases). At q=.99 and i=1.287 the zero-input state norm from a small initial condition grows to 3.94389059e43 after 100 steps.
- The frozen-state radii at i=.5 and 1 are .967890748 and 0, yet radius of the two-step product A(1) A(.5) is 1.01475. So imposing a fixed maximum coefficient of 1, or imposing only frozen-state pole stability, is not sufficient for arbitrary automation. The double-precision periodic zero-input test reaches norm 276915742 after 4000 steps.
- Compiled float recurrence with original parameter mapping, resonance normalized 1, env/LFO depth effectively zero, a single .001 input impulse and subsequent silence. Normalized frequency controls .658280551 and .875595033 held separately yield low finite peaks; alternating them every sample yields 2.61271347e9 FS in 4000 samples. The static normalized frequency .978774726 causes first nonfinite state on sample 88. This is an extracted arithmetic probe (no block-end state clearing and no host automation adapter), not a full plugin reproduction. The adversarial switching trajectory is within normalized parameter domain; actual future host mapping and ordinary LFO/ENV trajectories must be tested separately.

## Engineering decision and remaining gates

Do not silently replace the original sound with an arbitrary cutoff cap, limiter, or alternative filter. A stable frozen-state coefficient is necessary but not sufficient for arbitrary time variation. A production solution requires explicitly documented constraints or a verified robust state-transition strategy, comparison across the original safe musical operating domain, finite/extreme gain handling and deterministic recovery. No safety threshold or sonic modification selected here. The original implementation remains quarantined. No claim to resolve the three earlier numerical failures. These are new analytical/recurrence probes, not added to historical 79368 finite reference comparisons. No CI or EMU changes.

Reproduce from directory:
```sh
python3 pole_study.py
g++ -std=c++20 -O2 -Wall -Wextra -Werror -fno-fast-math -ffp-contract=off float_probe.cpp -o float_probe
./float_probe
```
Both actual local probes returned exit 0 because the intended numerical fault and counterexamples were detected, NOT because RezFilter passed safety QA.
