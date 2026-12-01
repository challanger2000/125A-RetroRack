# Historical record — superseded V1.0 candidate

The following record describes the pre-acceptance states. For current status and package identity use [CURRENT.md](../CURRENT.md).

# 125A RetroRack — current candidate

Product version: **1.0** (internal 1.0.0). Platform: Windows x64 VST3. Publisher: 125A Systems.

- Owner-selected release candidate: version-only transition from V0.1.20, commit 1911e0b47dbafdc8b16f5f28e2ff5aa61dac4c01.
- Baseline native run: 46711206052, 30/30 core tests, uniform field and other native fixture checks passed.
- Baseline private tests: 47/47 validator, 417/417 exact PCM comparisons, 23 original modules × 3 zoom levels; visual review used substitute font under Wine. Owner accepted the GUI and requested no logo changes.
- Planned private ZIP: `125A-RetroRack-V1.0-Windows-x64.zip` with complete VST3 and bilingual PDF manual.
- Version 1.0 build and private package validation: PASS for the scoped checks below. Independent audit and public release approval: BLOCKED — owner-reproduced host shutdown failure.
- No third-party proprietary assets are uploaded to public CI or repository.
- Earlier development branches and handoff records are historical, not competing current baselines.

## Assembled 1.0 private package — 2026-12-01

- Exact build source: `b2da639f38818abba66ff7ec665b24769b1fcf3c`, native run [46719752944](https://github.com/challanger2000/125A-RetroRack/actions/runs/46719752944), completed successfully, 30/30 core tests, native GUI/packed fixture/lifecycle checks passed.
- Client artifact 15527235262 SHA-256 `3263de9ecbdb90ac645d625cfeadb00d5f56d07a53210787d452349d071e556e`; assembled Windows PE SHA-256 `566e8b2decfa5bf00cad6611e07b3f9484ec1f66ccc6caf8f8bb97aff4c05c47`.
- Private final-version package `125A-RetroRack-V1.0-Windows-x64.zip`, 5,417,736 bytes, SHA-256 `b948bf5e8417a630404397f93f2af518cea0c95d771f71a21596716abd6b5f34`. Exact resource hashes checked, 23 original payloads, seven files including six-page DE/EN manual, ZIP CRC and byte-by-byte archive contents verified. Internal moduleinfo version 1.0.0 throughout. No public proprietary binary upload.
- Actual assembled PE under Wine: 139 original PCM checks per supported rate (44.1/48/96 kHz), all 417/417 exact and equal to V0.1.20 result hashes; 3/3 twelve-module offline chains; Steinberg validator 47/47. All four processes returned zero. Native Windows CI checks use fixtures; real original PCM and validator executed under Wine.
- Version-only build; owner accepted previous GUI and elected unchanged logo. Independent audit, 125A Tester and exact final-version DAW acceptance remain NOT VERIFIED. Redistribution permissions for original components and JUCE license eligibility are not established by this package. Private handoff only, not public release approval. Main and historical branches retained; no branch deletion capability verified. Earlier development records historical.

## Release blocker — 2026-12-01
Owner reports repeated Studio Pro process remaining in Task Manager after DAW close with RetroRack V1.0, only plugin loaded, 2–3 effect modules. Release blocked; preserve the exact baseline package and build. Local Wine VST3 headless probe: empty and 23 single-effect instances closed; a stronger 23 three-effect chain test with the harness's engine DLL reference released before creating the plugin confirmed actual engine/reset DLL unload after each close and normal test-process exit (exit 0). Connected controller/editor probe timed out during editor startup under Wine, not a reproduction of the reported DAW shutdown. Root cause NOT VERIFIED; no speculative product change. Native stuck-process thread stacks / wait-chain evidence needed.

## Shutdown correction candidate
Native 125A Plugin Tester 0.3.3: 45 PASS / 1 FAIL, five editor cycles completed and report Result: PASS after component terminate, but the probe did not exit within 180 seconds. This narrows the failure to final destruction, module unload or COM/process exit. The owner also observed an intra-process thread wait in the DAW. Source inspection identified process-static native JUCE Image tiles introduced with carbon surfaces in V0.1.19. JUCE 8 exit-freeze reports describe the same static image lifetime hazard (https://forum.juce.com/t/static-juce-image-causing-freeze-on-exit/64361). Correction: editor-owned software-backed tiles, unchanged pixel profile and tiling, no framework upgrade, no DSP/state/parameter/version change. Native CI compares preserved exact baseline client and candidate using the independent tester's exact editor probe revision, requiring actual process exit (not internal PASS alone). Native original-payload and owner DAW confirmation still required; root cause remains hypothesis until differential reproduction. V1.0 package remains blocked.
