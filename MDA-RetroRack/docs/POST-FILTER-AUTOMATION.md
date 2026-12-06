# Preserve state units when changing cascaded post-filter poles

The independent 735-scene block and automation sweep found up to 1426.52588 FS
at 48 kHz and 415.538788 FS at 96 kHz in the inherited Degrade adapter, with
absolute input at most 0.5 FS. Finiteness alone missed the fault. Under the
same seed, input and schedule the fixed peaks are 2.46474743 and 1.20051265 FS.
The sweep is offline, synthetic and non-auditioned.

## Cause and correction

In a four-stage cascade with pole `p`, let `g = 1-p`. The original
recurrence injects `g^4` into the first stage and uses an unscaled
connection between the subsequent stages. Stage units are proportional to
`g^3, g^2, g, 1`. A parameter write changes `p` while the stored early
states retain their previous units. The following stage then consumes
an inconsistent state. Degrade has two such cascades and Combo has one per
channel. This does not require a pole outside the stable range.

At a live coefficient change, multiply the early states by
`(g_new/g_old)^3, (g_new/g_old)^2, (g_new/g_old)`. Preserve the last stage
and the original fixed-setting arithmetic. The equal-unit form has four
successive unit-gain single-pole stages. No output clamp or limiter is added.
The historical Combo stereo-comb cursor was unchanged in the earlier pole correction. SA07 now addresses that separate defect: see SELF-AUDIT-V0.1.0.md. The correction restores the intended delayed components and changes the defective historical stereo response; no change to mono or coefficient mapping.
The measured discontinuity correction does not qualify every Combo gain
setting or the post-filter behavior of other effects.

## Detecting comparisons

- `test_degrade_modulation`: Warm left/right DC at 44.1/48/96 kHz, switch
  the post-filter forty times, compare every sample with independently
  derived steady levels. Prior source fails after switching. Corrected
  maximum is 3.125001 FS in the fixture, consistent with its intentional
  maximum output setting.
- `test_combo_modulation`: Warm independent stereo channels, switch
  speaker sixty times at each rate, verify equal-unit internal state
  across transitions and compare the observed PCM bound. The uncorrected
  source fails the normalized state check. The larger seven-profile
  sweep still measures up to 68.96222 FS in Combo. An original-law
  interpretation and musical qualification of that extreme remain open.
- `test_all_kernels`: 735 deterministic cases, 35 effects, three rates,
  seven parameter profiles, block sizes from 1 to 1024. Check finite
  stereo and internal detector result for the entire run. This is not an
  output headroom or a sample-accuracy qualification.

SA08: Combo now also preserves the early and late filter states across audio callbacks; the historical tiny-state heuristic could erase significant remaining energy of the later stages. See the independent impulse/partition regression in SELF-AUDIT-V0.1.0.md. The realtime Processor already scopes denormal handling. No gain or coefficient changes.
