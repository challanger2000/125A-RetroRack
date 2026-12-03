# RezFilter — Schur state realization research candidate

Research only, original source provenance and failure derivation in REZFILTER-STABILITY.md. Original portable kernel and prior containment experiment unchanged. No listening test or release.

For accepted frozen coefficients, the original state matrix has trace T and determinant D. Its transfer denominator is 1-T*z^-1+D*z^-2, and the first two impulse samples are h0=i^2*g, h1=T*h0. Set k2=D, k1=-T/(1+D)=-1+i^2/(1+D), s=sqrt(1-k1^2). The alternative homogeneous matrix is F=[[ -k1, -s ], [ k2*s, -k2*k1 ]], a rotation followed by diag(1,k2). For |k1|<1 and |k2|<1 this has the same characteristic polynomial and operator 2-norm 1. With output first state after update, J=[h0, h0*k1*k2/s] matches the original first two impulse samples and therefore the entire stationary response by the same recurrence. C++ computes J using a cancellation-resistant form. At i=0 state is held. Time-varying coefficients use a fixed normalized state coordinate rather than reapplying the original state-transition matrix. In exact arithmetic no accepted zero-input transition increases this state norm, even under arbitrary switching. This is a different time-varying realization, NOT bit-identical original modulation.

Actual executed local evidence:
- Independent NumPy matrix/eigenvalue implementation: 50 accepted frozen impulse responses (4096 samples each), max absolute error 3.11166295e-14, maximum operator norm 1. C++ double recurrence comparison: same 50 cases, max absolute error 1.44328993e-15. The other ten grid points are outside the accepted stability domain.
- Three sinusoidally modulated coefficient tests, center .5, depth .05, q=.99, 8192 samples, measured relative RMS errors 3.97806863e-6, 3.27134919e-5, 3.38553174e-4. These are limited synthetic examples, not psychoacoustic evidence.
- Previously reproduced .5/1 alternating coefficient trajectory: original peak 2.61270263e9 FS, alternate realization peak .000207533339 FS, same .001 impulse. Candidate final state zero in NumPy. C++ 1,851,330 accepted zero-input random switching transitions did not increase norm beyond 1e-15 tolerance; 196,670 coefficient sets rejected. This does not demonstrate BIBO stability for all time-varying driven input trajectories.
- Known static unstable coefficient rejected. Invalid input and reset tested. Release and ASan/UBSan/float-cast-overflow executables exit 0 with identical logs. Negative control (sign of -c.s*y reversed in temporary copy) aborts, exit 134.

Open gates: no mapping for originally unstable settings, no chosen gain policy, no treatment of forced-input worst-case amplification, original float precision/samplerate comparisons, original full LFO/ENV/trigger paths and musical fixtures outstanding. Direct Coeff fields are research-only and caller must use successful coefficients(); failed construction leaves previous coefficient unchanged; no production state/ownership contract. Coefficient calculation cost not qualified for realtime. Need investigate behavior near stability boundary and transitions including hold and rejected coefficients. Do not equate homogeneous state boundedness with safe audio output. No limiter or clipping introduced. No CI or EMU changes. Historical source-routine counts unchanged. RezFilter remains BLOCKED until all open safety and sonic fidelity gates satisfied.

Reproduce:
```sh
python3 lattice_study.py # NumPy required
g++ -std=c++20 -O2 -Wall -Wextra -Werror -fno-fast-math -ffp-contract=off test_lattice.cpp -o test && ./test
g++ -std=c++20 -O1 -g -fsanitize=address,undefined,float-cast-overflow -fno-omit-frame-pointer -no-pie -fno-fast-math -ffp-contract=off test_lattice.cpp -o test-san && ./test-san
```
