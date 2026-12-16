# C08 runtime evidence — generation 1332

Build identity: generation 1332, DLL
`build/game/generation-1332/game-g1332.dll`, sha256
`a3df3c7f2a3de7f0ae2336d1b39de55734ab5f6240cd2ca6fa083db70d4eb344`,
published 2026-12-16T07:02:51.605Z. Offline `creative_c08`: 66 checks,
2 mutations detected, PASS.

## Visible demo

- Scenario: `devscripts/scenarios/creative_c08_demo_v1.json`
- Run: `20261216_072713` (isolated visible RPG Grasslands, generation 1332)
- Verdict: PASS 56/56
- Result: `logs/2026-12-16/20261216_072713/scenario-results/creative_c08_demo_v1-scenario-creative_c08_demo_v1-35f21ffd.json`
- Client journal: `logs/2026-12-16/20261216_072713/client-01/events.jsonl`
- Server journal: `logs/2026-12-16/20261216_072713/server-01/events.jsonl`
- Proof: `evidence-d4d922244fe2` (`result=proven`)
- Metrics extracted to `docs/evidence/creative-c08/c08-runtime-metrics-20261216_072713.json`

Measured highlights: WAV tone_a 48000 frames/1s stereo 0.5,
content_hash `8bd721ab...`; tone_b 24000 frames/0.5s 0.25; waveform 64/32
buckets peak/rms 0.5; static mix peak/rms 0.25 hash `8e41d493...`; volume 0.4
peak/rms 0.2 hash `c091ecd6...`; fade RMS `0.20412414532063883`; automation
min 0.2/max 0.9999832/peak 0.24999579787254333; trim 24000 frames peak
0.1499958038330078; two-clip mix peak 0.25/RMS 0.22730207507802858/hash
`8b3c52a3...`; sync 750000us @24fps sample 36000/frame 18/source 24000,
@60fps frame 45, error 0; miniaudio transport gain 0.34/source_us 350000,
seek source_us 450000; annotation BPM 120/1 beat_count 3 lyric_count 2 hash
`72d4c6f0...`; reused annotation equal hash/counts; corrupt WAV/overlap/
unauthorized/BPM 10000 negatives rejected; C01 render and manual WAV exports
full_decode true, 48000 frames/1000ms/0 clipped/2 clips, sha256
`a5eccde6...` equal, render audio_samples 96000; no process.crash.

## Separate-process reload

- Scenario: `devscripts/scenarios/creative_c08_reload_v1.json`
- Run: `20261216_072815` (isolated visible RPG Grasslands, generation 1332)
- Verdict: PASS 13/13
- Result: `logs/2026-12-16/20261216_072815/scenario-results/creative_c08_reload_v1-scenario-creative_c08_reload_v1-f9050270.json`
- Client journal: `logs/2026-12-16/20261216_072815/client-01/events.jsonl`
- Server journal: `logs/2026-12-16/20261216_072815/server-01/events.jsonl`
- Proof: `evidence-01619f126f7e` (`result=proven`)
- Metrics extracted to `docs/evidence/creative-c08/c08-runtime-metrics-20261216_072815.json`

Reload opened c08_demo revision 18 (`18aa2bb9...`) and c08_reuse revision 3
(`a19de796...`) with zero missing assets, reproduced final mix hash
`8b3c52a3...` and export sha256 `a5eccde6...` with full_decode/samples_match,
reproduced sync 36000/18/24000, and incremented reused annotation ann1 to
version 2 with unchanged content hash `72d4c6f0...`.

## C01/C04 regression checks on gen1332

- C01 `creative_kernel_console_v1` run `20261216_073424` PASS 25/25.
- C04 `creative_c04_reload_v1` run `20261216_073631` PASS 6/6.
- C04 `creative_c04_lua_v1` run `20261216_073722` PASS 23/23.
- C04 `creative_c04_demo_v1` run `20261216_071310` passed 39/41; the only
  failures were the shared global C02 `functions validate` assertions
  (C06 `replay.world.status` empty emittedEvents), not C04/C08 behavior.

## Shared non-C08 blocker observed

Global C02 `functions validate` fails on gen1332 because C06 capability
`replay.world.status` registers an empty `emittedEvents` list
(`src/replay/replay-world.cpp`). This is filed in `issue-55a96d192b8b`; it is
not an audio capability failure. C08-specific C02 audio describe/list/call
assertions pass. The C08 demo avoids the shared global assertion so the
C08-owned contract remains verifiable without masking the C06 defect.

## Performance note

Demo waveform generation measured 1-3ms; mix 5-19ms for 1s 48k stereo;
standalone export 38/45ms; render export 48000 frames/1000ms. One reload export
under a concurrent shared build/CPU-saturated window measured 9505ms; recorded
as an environment outlier, not a code budget result. The 19ms mix sample also
occurred under shared-build CPU pressure and is recorded for follow-up
measurement rather than hidden.


## Human-facing UI continuation (generation 1342)

The visible Lua editor audio controls continuation is proven separately in
`docs/evidence/creative-c08/c08-ui-runtime-evidence.md`: scenario
`video_editor_audio_controls_v1` run `20261216_173458` PASS 62/62 on gen1342
(DLL sha256 `4b9b689dbbb4669f655f1de9711685f47b26b652f18df29896273f94e8be8353`),
proof `evidence-2767789af967` proven, metrics persisted at
`docs/evidence/creative-c08/c08-ui-runtime-metrics-20261216_173458.md`, plus
offline `test_creative_c08_ui.py` 15/15 mutations. C07 static/mutation suite is
15/15; C08 UI runtime controls and shared C01/C04 ops are independent of the
unrelated C09 provider issue observed on gen1342.
