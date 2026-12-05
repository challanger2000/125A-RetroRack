# Original cascade gain — 2026-12-05

## Scope and evidence

This is a diagnostic, not a safety qualification. The earlier native
VST3 a40072df242b0bc19433bda1a7863b57d3f6cb67 Windows timing run
47458228593, job 145476991603, measured large finite peaks with
twelve identical Delay or Leslie effects in series. Reproduced its
unautomated stimulus (0.1 FS 437 Hz left, 0.08 FS 683 Hz right),
three rates, three block sizes, 64 warmup + 500 measured callbacks,
with separately compiled original reference routines and their
unchanged constructor defaults. Report peak after stages 1/2/4/8/12.
The original reference does NOT pass through the product's wrapper.

Local GCC Release and ASan/UBSan/float-cast-overflow results identical.
Exact reference excerpts verified by extent and rolling uint32 base-31:
OriginalBatch4.hpp 7215b52b029a56bdc816e2c78fdfc1206b49a961 Delay
2251 characters / 959579931; OriginalBatch7.hpp
0fdbd51b13baf5642a82c4502dd13a02b46b1aa1 Leslie
3673 characters / 3072156567. Not a complete original VST2 binary
comparison. Probe blob 346d310397a85d5ac6c3a45a2cb15c13230050fb.

| Original | Hz | Frames | Peak 1 | Peak 2 | Peak 4 | Peak 8 | Peak 12 | Native peak 12 (prior) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Delay |44100|64|0.149824589|0.22255066|0.454785198|1.31941938|2.69223785|2.692238|
| Delay |44100|128|0.150788069|0.231324494|0.598922074|4.8974514|25.7818069|25.78181|
| Delay |44100|512|0.150788069|0.231324494|0.598922074|6.79220772|122.165802|122.1658|
| Delay |48000|64|0.115473002|0.144059941|0.18180728|0.759763122|2.12842441|2.128424|
| Delay |48000|128|0.115473002|0.144059941|0.189342439|2.31763887|16.878458|16.87846|
| Delay |48000|512|0.115473002|0.144059941|0.189342439|3.55111647|139.804565|139.8046|
| Delay |96000|64|0.129654333|0.181757331|0.296210766|1.21440923|2.96522474|2.965225|
| Delay |96000|128|0.129654333|0.181757331|0.340967953|3.26866746|22.7841644|22.78416|
| Delay |96000|512|0.129654333|0.181757331|0.340967953|5.08173418|197.348145|197.3481|
| Leslie |44100|64|0.212136328|0.411300987|1.69114518|33.1038017|735.075806|735.0758|
| Leslie |44100|128|0.211034536|0.416090339|1.71080172|34.0493927|775.317322|775.3173|
| Leslie |44100|512|0.212535232|0.419872433|1.75929093|35.3075523|836.715515|836.7155|
| Leslie |48000|64|0.206953153|0.387164801|1.50883055|26.2467995|516.471863|516.4719|
| Leslie |48000|128|0.205813929|0.393588871|1.55185592|27.5196114|560.319519|560.3195|
| Leslie |48000|512|0.207475096|0.398541063|1.57797217|28.3562679|605.456299|605.4563|
| Leslie |96000|64|0.146052063|0.190356016|0.342343509|1.34101355|6.06826019|6.068177|
| Leslie |96000|128|0.161796048|0.236787394|0.525436163|2.99664831|19.5663719|19.56637|
| Leslie |96000|512|0.163764328|0.244518727|0.601121008|4.12295151|33.0675507|33.06755|

The original Delay excites its shared delay memory with wet*(L+R)
plus feedback from both taps. Original Leslie sums L+R, applies
time-varying filter/modulation and adds a delayed high band to the
direct high band. Their serial gains accumulate; even four Leslie
instances exceed 1 FS in selected cases. Near matching peaks across
compilers are NOT samplewise fidelity evidence, but establish that
these extreme unautomated cascade peaks can arise from the original
DSP without rack-specific gain multiplication or a divergent port.

## Product decision and limits

No blanket limiter, automatic gain normalization or changed effect
law implemented. Such a change would alter the intended original
behavior. Output headroom policy, user-visible warning/trim and
safe listening qualification remain unresolved release questions.
The reported finite values are not safe listening levels. Do not
play these stress fixtures through loudspeakers or headphones.
Native peak measurements alone do not prove absence of faults,
gain behavior for other effects or automation equivalence. Actual
VST3/DAW listening and full original-fidelity gates still open.
