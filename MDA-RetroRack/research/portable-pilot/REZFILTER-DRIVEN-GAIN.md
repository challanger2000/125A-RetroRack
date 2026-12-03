# RezFilter — driven response and stationary gain oracle

Research only, baseline 8b9e59e3e6ab51fac068ce196ef0758627b72120. Verified local copy of RezFilterLattice.hpp matches git blob f2695fe2a9a5a9d75a56b0cfc533baf8b4cbcab4. No filter change, no audible output, no new limiter. See prior REZFILTER-STABILITY.md and REZFILTER-LATTICE.md.

For fixed accepted coefficients let D=(1-i)*(1+i*(t-1)), T=1+D-i^2, t=q*(2+i+1.1*i^2). The transfer H(z)=g*i^2/(1-T*z^-1+D*z^-2) has DC gain g. The Nyquist gain is g*i^2/((2-i)^2+2*i*(1-i)*t). As the upper stability boundary is approached from below at q=.99, this denominator tends to zero while the numerator stays positive. Thus even a realization with identical stationary transfer and zero-input non-expansion cannot provide a uniform output bound for driven input on the entire open stable domain.

Actual GNU 14.2.0 C++20 Release experiment: q=.99, g=.5, alternating +/- .001 FS input, 2,000,000 samples per case. Original double recurrence and existing Schur candidate compared. At distance 1e-5 below the critical coefficient 1.08796024574, both outputs exceed 4.6643 FS (original and candidate differ at most 7.31e-11 FS); the theoretical Nyquist gain 4664.30824507 matches. This is a fixed synthetic Nyquist signal, not typical music or a claim that digital FS determines physical SPL. No listening. The test PASS confirms the failure of unqualified safety assumptions, not filter safety.

Stationary gain oracle: let c=cos(w). Squared magnitude of the rotated denominator is ((1+D)c-T)^2+(1-D)^2*(1-c^2), a quadratic in c with coefficient 4D. Its minimum on [-1,1] is at one endpoint or, for D>0, the interior vertex T*(1+D)/(4D). Use exact factorized endpoint magnitudes and cancellation-resistant interior evaluation. peak_response.hpp returns the maximum stationary sinusoidal gain relative to DC gain g, plus its cosine frequency. Excludes i=0 (state hold) and rejected pole domains. It is not a peak bound for arbitrary inputs, nor a time-varying stability certificate.

Grid: q=.99*j/100 (j=0..100), i=k/1000 (k=1..1290), 130290 combinations. 117721 accepted stationary-stable points, 12569 rejected. At accepted points compare the closed-form peak with an independently evaluated complex transfer response at the maximizing frequency and check 33 evenly spaced frequencies do not exceed it. Maximum relative discrepancy 3.04311242871e-10. Additional analytic special cases and near-boundary checks passed. Disabling the interior extremum in a test-only mutant causes abort exit 134. Both Release and ASan/UBSan/float-cast-overflow executables ran exit 0 with byte-identical logs. The recorded ratio distributions are descriptive, not selected product thresholds.

Next design requirement: restrict only the mathematically excessive gain/unstable parameter region or provide an explicit, independently qualified transition policy; no threshold selected. Need assess intended musical resonance, arbitrary driven modulation, real audio and rack gain staging. A stationary sinusoidal gain bound alone cannot guarantee safe transients. Do not equate any fixed FS ceiling with safe hearing. RezFilter remains BLOCKED; original and Schur research kernels unchanged. No CI, no EMU changes. Historical source-routine counts unchanged.

Reproduce from directory:
```sh
FLAGS="-std=c++20 -Wall -Wextra -Werror -fno-fast-math -ffp-contract=off"
for s in driven_gain test_peak; do
  g++ $FLAGS -O2 "$s.cpp" -o "$s" && "./$s"
  g++ $FLAGS -O1 -g -fsanitize=address,undefined,float-cast-overflow -fno-omit-frame-pointer -no-pie "$s.cpp" -o "$s-san" && "./$s-san"
done
```
