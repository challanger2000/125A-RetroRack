# 125A MDA RetroRack

A JUCE Windows x64 VST3 rack for the 35 original mda effects
with the 125A rack workflow. Add, reorder, bypass and remove effects in a
scrollable rack. Hosts see separate MDA component and parameter IDs.
Version 1.0.0 derives from the owner-tested W32 candidate, with stable VST3 class IDs, automation IDs and state formats. See [CURRENT.md](CURRENT.md) for exact evidence and approval status, [user guide](docs/USER-GUIDE.md) for installation and use, and [documentation index](docs/README.md) for historical development evidence.

## Supported audio configuration

Windows x64 VST3, stereo, 32-bit float. Supported project-rate range:
44.1–96 kHz; tested at 44.1, 48, 88.2 and 96 kHz. **176.4/192 kHz
are not supported.** See [user information](docs/USER-GUIDE.md).
The three independent Tester warnings about 192 kHz are documented
product-scope limitations, not processing failures. No other warning is waived.

## Build

Use the exact JUCE checkout `dabd5ad13cd869cba41046947fffc8e5ce5cd662`. The
authoritative 125A-Branding checkout is
`20c4d9d2a3b37e6a8d17e693ed76d9351203c288`. An authorized local checkout
lets CMake stage the verified master logo in the VST3 resource directory.

```powershell
cmake -S MDA-RetroRack -B build/mda -G "Visual Studio 17 2022" -A x64 `
  -DMDA_BUILD_PLUGIN=ON "-DMDA_JUCE_SOURCE=C:/deps/JUCE" `
  "-DMDA_BRANDING_SOURCE=C:/deps/125A-Branding"
cmake --build build/mda --config Release --target MdaRetroRack_VST3
cmake --build build/mda --config Release
ctest --test-dir build/mda -C Release --output-on-failure
```

For a portable DSP run omit `MDA_BUILD_PLUGIN`. Use
`MDA_LOCAL_HOST_FIXTURE=ON` only for a local Linux ABI check. The fixture
is not a distributed target. See [third-party notices](docs/THIRD-PARTY-NOTICES.md)
and the [current self-audit](docs/SELF-AUDIT-V0.1.0.md) for evidence and open
requirements. No EMU assets, original engine, or fixed-size EMU transport
are needed by MDA RetroRack.
