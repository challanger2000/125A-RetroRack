# Rack adapters — Tracker and Vocoder

Parent c762b97e8f40f05ab302d60636d4e5d2bdd088ab. Engineering main verified unchanged at 85ca96de7ff5adb0a61928a62d27e51513107e5e. Prior research-scope reading retained. Resumed the actual interrupted local workspace /tmp/mda-rack. Pinned Batch6DSP.hpp local Git blob 5e76ef71a616d7466b428dec0815739e725642a5 matches parent tree. Original DSP routines unchanged; new adapters use the existing single-owner variant dispatch, original defaults, eight controls each and explicit recursive-state finiteness checks. Vocoder is the original audio effect, not an instrument.

Rebuilt current test_rack_batch6.cpp locally in strict GNU C++ Release and ASan/UBSan/float-cast-overflow configurations and executed both successfully. Actual newly captured logs agree: 6,912 bit-pattern exact direct chain blocks and 6,912 exact recall blocks, 108 rollback probes and 108 reset comparisons. Three rates, three block lengths, six scenes, both orders, 64 blocks per case, scheduled controls, bypass and post-roll. A previous local log with 864 comparisons was stale and is not used. Negative executable suppressing Vocoder parameter 7 aborts exit 134 at the direct chain comparison. Earlier Release suites pilot/state/extra/extra4/batch3/splitter/delay have nonempty successful logs; the earlier DubDelay rerun was interrupted, batch5 rerun not confirmed. No claim of full regression coverage. Updated obsolete Detune containment test to require successful continuation across the corrected endpoint; fresh Release tests of both Detune boundary and per-sample oracle completed successfully (768 oracle blocks, 18 endpoint reads). No new full native or independent binary comparison.

Reproduce from MDA-RetroRack:
```sh
ulimit -s 32768
FLAGS="-std=c++20 -Wall -Wextra -Werror -Wno-unused-but-set-variable -fno-fast-math -ffp-contract=off"
g++ $FLAGS -O2 tests/test_rack_batch6.cpp -o test && ./test
g++ $FLAGS -O1 -g -fsanitize=address,undefined,float-cast-overflow -fno-omit-frame-pointer -no-pie tests/test_rack_batch6.cpp -o san && ./san
```

22 of 35 research adapters connected; not a VST3 release or a safety approval. Dynamics/RezFilter blocked, remaining 13 adapters, all host/realtime/GUI/automation/production gates open. No Actions requested, EMU unchanged.
