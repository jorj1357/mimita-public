// 2026-12-16
# Task

- Task ID: creative-c02-agent3-c09-real3d
- Session ID: work-b1fb98f8a162
- Owner: creative-c02-agent3
- Focus: C09 compositor real 3D replay provider integration, runtime proof, and 4s 1080p60 performance measurement
- Summary: Replaced C09 placeholder replay imagery with a process-isolated real 3D engine frame provider that consumes verified C05 schema-v2 recordings and C06 reconstructed presentation state, evaluates C04 camera position/quaternion/roll/FOV and source-time remapping, serves both interactive/async preview and background export, and fails explicitly when a required provider/frame is unavailable. Fixed provider manifest detection, child teardown/acceptance, validated-event payload truncation, provider split-timing visibility, verifier ffmpeg/full-decode compatibility, and the 4s perf fixture range. On final gen1352 (DLL SHA-256 `d9540af58a07489b04ee6302ba9882f54a683a9e729fc081700073efa7b1262a`): main C09 scenario run `20261216_192435` PASS 67/67 with independent verifier `ok=true`; 4s 1920x1080@60 perf scenario run `20261216_192157` PASS 11/11 with independent verifier `ok=true`, measured `worker_ms=53001.25` vs 93,215.88ms placeholder baseline (1.759x speedup, 43.1% reduction), main-thread poll max 0.141ms. Static/mutation contract test PASS (12/12 mutations detected).
- Status: Runtime-proven C09 real-3D preview/export/perf implementation; human visual acceptance not claimed
- Date, time, timezone: 2026-12-16T19:28:00Z, ISO 8601
- Branch: codex/creative-studio
- Base commit: 8843c8cc251e9f745e3ece76edee9cd68da2a9b5
- Final commit: 8843c8cc251e9f745e3ece76edee9cd68da2a9b5 (shared dirty checkout; no commit created by this session)

# Pre-existing changes

- Shared checkout contained concurrent peer edits by other agents in `src/gui/*`, `src/input/*`, `src/luau/*`, `src/replay/replay-world.*`, `src/vehicles/*`, `src/rl_physics/*`, `scripts/*`, `config/*`, docs, and generated state. This session preserved and did not revert those edits; only the owned files listed below were changed.
- Peer edits observed/coordinated for runtime proof: Agent1/Agent4 provider teardown termination in `src/replay/replay-frame-provider.cpp` (build note `49475a9da0e2`, gen1348), Agent1 C07/C06 host changes, and the existing provider/compositor implementation from earlier C09 work in this session's owned files. Postmortems for shared builds gen1347/1348/1349/1350/1352 were read and recorded in `issue-54de55cb8e5e`.

# Requested behavior

Issue `issue-54de55cb8e5e` (parent `issue-7fa82d2dcce5`): continue the C09 compositor/export work by replacing `drawReplayLayer` placeholder imagery with actual 3D engine rendering from verified C05 schema-v2 recordings and C06 reconstructed state. The provider must evaluate actual map geometry/materials, recorded actors/animations, weapons/projectiles, supported effects, recorded lighting, C06 world overrides, C04 camera position/quaternion/roll/FOV, and C04 source-time remapping; provide frames to interactive C07 preview and background export without blocking the editor frame thread or sharing GL; fail explicitly when a required frame provider is unavailable; be proven with independent image/object/depth/diff evidence, hidden/moved actor and camera/source-time fixture comparisons, mutation tests rejecting placeholder/camera/geometry/time defects, and a measured 4s 1920x1080@60 export breakdown against the 92.3–93.2s placeholder-export baseline.

# Decision record (required for any source or config change)

## Change: process-isolated real 3D replay provider instead of placeholder or in-thread GL rendering
- Problem and observed evidence (run/issue link): gen1334 placeholder run `20261216_080340` exported a valid 4s/1080p60 MP4 in 93.2s but frames contained synthetic gradients/rectangles rather than 3D gameplay; imported legacy replay metadata had zero actors and zero camera. C09 issue `issue-54de55cb8e5e` requires real engine rendering for both preview and export with explicit failure if provider missing.
- Options considered:
  1. Keep `drawReplayLayer` and tune it — rejected because production exports must never contain placeholder imagery and geometry/actors/lighting/camera cannot be synthesized faithfully.
  2. Render using GL/offscreen targets directly in the C09 worker/editor frame thread — rejected because GL/context ownership is main-thread/engine owned and would block the editor frame thread or race the live renderer.
  3. Add a provider interface over verified C05 recordings + C06 `ReplayWorld::describeRecording`/`reconstructPresentation`, spawn checkout `mimita.exe --export-replay <manifest>` as a `CREATE_NO_WINDOW` child that initializes the existing engine map/renderer/offscreen capture for requested frames, writes RGB24 raw + result metadata, and have C09 composite/effect/audio/encode/validate the returned frames — chosen.
- Why this option: keeps one renderer owner (existing engine replay/offscreen path), is process-isolated from editor GL and background export, consumes C06 state and C04 camera/remap evaluation, supports both sync preview PNG generation and async preview/poll plus full export manifests, and turns unavailable/unsupported provider sources into explicit `creative.render.failed` with the provider code.
- Falsifiable check:
  - Main scenario `creative_c09_video_export_v1` run `20261216_192435` on gen1352 PASS 67/67; independent `devscripts/quality/verify_creative_c09.py` report `docs/measurements/2026-12-16-c09-real3d-export.json` `ok=true`.
  - Real-3D fixture PNG metrics/diffs computed independently: baseline `non_black_ratio=1.0`, `distinct_colors=6993`, `mean_luma=226.5`, `hdiff=2.084`, `vdiff=2.676`; camera movement diffs 165.25 and 4.14 RGB mean abs; hide-actor diff 4.487; move-actor diff 0.865; remap-time diff 4.885; exported MP4 mid frame vs real-3D preview diff 5.606 (tolerance 15).
  - Decoded export integrity: MP4 60 frames/320x180/30fps/2000ms/audio 96000 frames with 0 sample sync error (`c09_demo.mp4` SHA-256 `532da803afb76ef371854eb72c6baea92d4d817af4be479ca5487b237c7b8103`); MOV 48 frames/160x90/24fps/2000ms/audio 96000 frames with 0 sync error (`c09_demo.mov` SHA-256 `2bd9cab7b7dfaa2feffe6fc15abc380a9763451451570025d98525edbee3d3ad`).
  - Bad-provider project `c09_verify_bad` produces no render frame/PNG and emits `creative.render.failed` `reason_code=source-invalid`; no placeholder fallback.
  - Mutation/static contract test `python devscripts/quality/test_creative_c09.py` PASS 12 mutations detected.
- Rollback: remove the provider request/dispatch hooks from `src/creative/creative-video.cpp`, `src/replay/replay-export-subprocess.cpp`, `src/replay/replay-export.cpp`, `src/engine/engine-tick-camera.cpp`, `src/engine/engine-tick-render.cpp`, `src/engine/engine-tick-ui.cpp`, and provider files; no replay source recordings are modified in place.

## Change: bounded validated-event payload, split timing visibility, and separate 4s perf fixture
- Problem and observed evidence: gen1348 run `20261216_183813` emitted `creative.render.validated` with `original_bytes=17259`/`truncated=true` because `replay_provider_layers` embedded three full sample frames (actors/body parts), hiding `full_decode`/provider timing fields from scenario and independent verifier; replay-frame events had `reconstruct_ms` but not `init_ms`; perf run `20261216_185525` on gen1350 failed explicitly with `source-time-invalid: requested source time 1991667us maps to tick 119.500020 outside recording range 0..119.000000` because the 4s half-speed remap needed 2s of source but the shared 120-tick fixture ended at tick 119.
- Options considered:
  1. Raise journal truncation threshold or accept truncated validated events — rejected because unbounded logs duplicate large sample payloads and hide contract fields.
  2. Clamp out-of-range remapped source time — rejected because it would silently hide source-time correctness errors.
  3. Keep provider layer summary metadata/timing only (full frames remain in `creative.render.replay_frame`), merge provider-level split timings (`init_ms`, `render_ms`, `readback_ms`, `raw_write_ms`, `frame_loop_ms`) into replay-frame events, and generate a separate 180-tick perf replay fixture while keeping the main 120-tick fixture unchanged — chosen.
- Why this option: preserves bounded structured logs and the main media-inventory contract (120 ticks/120 scene frames), makes all requested timing splits observable on events and in the validated result, and gives the 4s half-speed performance run a valid source range without weakening source validation.
- Falsifiable check: gen1352 main run `20261216_192435` PASS 67/67 with `export_result_has_provider_timing=true`, `export_provider_layers_recorded=true`, `baseline_split_timings=true`; perf run `20261216_192157` PASS 11/11 with valid last frame `timeline_us=3983333 -> source_time_us=1991667/source_tick=119`, provider layer `frame_count=240`, `total_ticks=180`, and independent `verify_creative_c09_perf.py` `ok=true`.
- Rollback: restore `sample_frames` in provider summary, remove timing merge/fields, restore 120-tick-only fixture path; no persisted user source data affected.

## Change: independent verifier compatibility with bundled minimal ffmpeg
- Problem and observed evidence: bundled `tools/ffmpeg.exe` lacks `rawvideo` muxer, `select` filter, `wrapped_avframe` encoder and `-vsync` option, so verifier raw-frame extraction failed with unknown output format and perf full-decode failed with automatic encoder selection error; `verify_creative_c09.py` also used its temporary directory after leaving the `TemporaryDirectory` context.
- Options considered: (1) weaken verifier to skip decoded-frame checks — rejected because export frame visual integrity should remain independently evidenced; (2) add a new decoder dependency — rejected; (3) use bundled ffmpeg for full-decode/audio with explicit `libx264`/`aac` re-encode to null, keep temp directory alive through all checks, and fall back to an available full-feature ffmpeg for raw frame extraction only when bundled ffmpeg cannot output `rawvideo` — chosen.
- Falsifiable check: main and perf verifier reports `ok=true` after changes; perf report records bundled full-decode exit 0, 240 frames decoded, and system-ffmpeg-extracted frame 120 metrics (`non_black_ratio=0.531`, `distinct_colors=111606`, `mean_abs_horizontal_diff=6.924`).

# Specification alignment

- Current specification paths: `docs/specs/creator-tools/creative-video-compositor-export.md` (R-C09-REAL3D-01, event contract, Decision log), `docs/specs/replay/replay.md`, `docs/specs/creator-tools/video-editor.md`, `docs/specs/creator-tools/creative-platform-architecture.md`.
- Exact requirements: consume verified C05 schema-v2 recording data and C06 reconstructed state; evaluate map geometry/materials, recorded actors/animations/body parts, weapons/projectiles, supported effects, recorded lighting, C06 overrides, C04 camera position/quaternion/roll/FOV, and C04 source-time remapping; provide deterministic frames for C07 preview and background export without blocking editor frame thread or sharing GL; fail explicitly if required provider/frame unavailable; validate full decode/frame count/audio/duration; preserve existing constraints.
- Why the change follows the specification: provider is process-isolated and reuses the existing engine/offscreen renderer and C06 state owner; C09 retains composition/effects/audio/encode/validation ownership; preview and export emit matching camera/remap/source metadata and frames; legacy replay/unsupported provider sources are explicitly rejected.
- Conflicts or decisions: C09 currently renders/consumes recorded actors, effects, inserted markers, camera tracks and source-time remapping; full C06 entity/HUD/weapon/projectile presentation channels remain available in C06 API and are not claimed as rendered in this pass. Gate 2/human visual review is not claimed.

# Exact implementation changes

- `src/replay/replay-frame-provider.h` / `src/replay/replay-frame-provider.cpp` (new in this feature):
  - Added `c09-replay-frame-provider/1` manifest schema and parser; detects manifest requests by `.manifest.json` suffix/schema content (fixing legacy replay misclassification).
  - Spawns checkout `mimita.exe --export-replay <manifest> --output <meta> --width W --height H` with `CREATE_NO_WINDOW`; child loads map/engine, calls `ReplayWorld::describeRecording` and `reconstructPresentation` at requested source times, applies C06/C04 camera state, renders via existing offscreen engine/FBO path, reads back RGB24, writes raw frames and result metadata (`init_ms`, `reconstruct_ms`, `render_ms`, `readback_ms`, `raw_write_ms`, `frame_loop_ms`, frame metadata: map/source hash/actors/effects/camera/visible/hidden counts).
  - Parent monitors child result/raw artifacts, accepts complete validated result + exact raw byte count, records nonzero teardown exit code (`child_exit_code`) and terminates child 250ms after validated artifacts (shared build note `49475a9da0e2`) so engine teardown corruption/hang cannot block preview/export; explicit failure codes include `frame-provider-unavailable`, `frame-provider-timeout`, `frame-provider-crashed`, `frame-provider-truncated`, `source-invalid`, `map-load-failed`, `camera-invalid`, `asset-missing`.
- `src/creative/creative-video.h` / `src/creative/creative-video.cpp`:
  - Removed production placeholder `drawReplayLayer` rendering; replay layers now require provider RGB (`frame-provider-unavailable` if missing) and composite provider frames in place when one provider layer covers all frames (avoids duplicate 1080p raw file).
  - Added C04 camera track resolution (`resolveReplayCameraId`, position/quaternion/roll/FOV) and C04 source-time remap evaluation (`evaluateReplaySourceTime`), provider preview path with PNG/result metadata, async non-blocking preview request/poll API (`requestReplayPreviewFrame`, `pollReplayPreviewFrame`, `creative.preview.queued/ready/polled`), and export provider pass.
  - Added bounded export validation summary without sample-frame payloads, provider split timings on replay-frame events, demo/perf fixture generators (main 120-tick, perf 180-tick `demo_replay_perf.replaylog.jsonl`), hide/move/remap/bad-provider/perf demo commands, media probe schema-v2 validation, portable package verification, and event instrumentation.
- `src/replay/replay-export-subprocess.cpp`: dispatches manifest requests to provider subprocess path; restores normal shutdown/exit path (no `_Exit`).
- `src/replay/replay-export.cpp`: finalizes provider synthetic capture before encode/validation.
- `src/engine/engine-tick-camera.cpp`: applies provider synthetic camera.
- `src/engine/engine-tick-render.cpp`: consumes provider synthetic scene frame and renders synthetic inserted markers/lights.
- `src/engine/engine-tick-ui.cpp`: skips gameplay UI pass during provider capture.
- `devscripts/scenarios/creative_c09_video_export_v1.json`: 67-assertion real-3D preview/export proof including camera/remap/hide/move/bad-provider/async/package/media/effects/decode/audio.
- `devscripts/scenarios/creative_c09_real3d_perf_1080p60_v1.json`: 4s 1920x1080@60 real-3D perf scenario (11 assertions).
- `devscripts/quality/verify_creative_c09.py` and `verify_creative_c09_perf.py`: independent PNG/MP4/MOV/provider-event/performance verifiers; ffmpeg compatibility, full-feature raw-frame fallback, temp-dir lifetime fix, completed-event poll-max handling.
- `devscripts/quality/test_creative_c09.py`: static contract + 12 mutation checks rejecting placeholder/ignored camera/missing geometry/wrong source-time defects.
- `docs/specs/creator-tools/creative-video-compositor-export.md`: R-C09-REAL3D-01 contract, event fields, decision log entry.
- `docs/measurements/2026-12-16-c09-real3d-export.json`, `docs/measurements/2026-12-16-c09-real3d-perf.json`: persisted independent verifier evidence.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `src/replay/replay-frame-provider.h` | absent | provider manifest/request/result contract | process-isolated real 3D frame provider | remove file/uses |
| `src/replay/replay-frame-provider.cpp` | absent | manifest parser, child spawn/artifact acceptance, C05/C06 reconstruction, engine render/readback/timing | real 3D replay frame source | remove file/uses |
| `src/creative/creative-video.h` | placeholder-only preview API | provider types + async preview declarations | C07 non-blocking preview + C09 provider integration | revert header additions |
| `src/creative/creative-video.cpp` | `drawReplayLayer` placeholder | provider-only replay compositing, C04 camera/remap, async preview, export provider pass, fixtures/timings/events | remove placeholder imagery and prove real 3D export | revert sections/hooks |
| `src/replay/replay-export-subprocess.cpp` | replay-only subprocess | manifest dispatch + normal shutdown | provider child process path | revert manifest branch |
| `src/replay/replay-export.cpp` | no provider finalization | provider capture finalize | complete synthetic provider result | revert call |
| `src/engine/engine-tick-camera.cpp` | no provider camera | apply synthetic camera | provider camera correctness | revert call |
| `src/engine/engine-tick-render.cpp` | no provider scene hook | consume synthetic scene + inserted render | render C06 state through existing engine | revert hooks |
| `src/engine/engine-tick-ui.cpp` | always UI | skip UI during provider capture | clean provider frames | revert condition |
| `devscripts/scenarios/creative_c09_video_export_v1.json` | placeholder-era scenario | real-3D 67-assertion scenario | runtime proof | restore prior scenario |
| `devscripts/scenarios/creative_c09_real3d_perf_1080p60_v1.json` | absent | 1080p60 perf scenario | performance proof | remove file |
| `devscripts/quality/verify_creative_c09.py` | placeholder-era verifier | independent PNG/MP4/MOV/provider verifier | independent verification | restore prior script |
| `devscripts/quality/verify_creative_c09_perf.py` | absent | 4s 1080p60 perf verifier | independent performance verification | remove file |
| `devscripts/quality/test_creative_c09.py` | static checks | 12-mutation contract test | mutation rejection proof | restore prior checks |
| `docs/specs/creator-tools/creative-video-compositor-export.md` | placeholder-era spec | real-3D contract/event fields/decision log | durable specification/decision record | revert spec sections |
| `docs/measurements/2026-12-16-c09-real3d-export.json` | absent | persisted main verifier report | durable evidence | remove file |
| `docs/measurements/2026-12-16-c09-real3d-perf.json` | absent | persisted perf verifier report | durable evidence | remove file |
| `docs/changelog/2026-12-16/20261216_1927-c09-real3d-replay-provider-proof.md` | absent | this changelog | session record | remove file |

# Contract / ABI changes

- Additive C++ provider API in `src/replay/replay-frame-provider.h` (`ReplayFrameProvider` manifest/request/frame/result helpers); no replay stream schema change, no network packet change.
- Additive structured events: `creative.render.replay_frame` (map/source/record/actors/effects/camera/visible/hidden/provider/split timings), `creative.render.preview`/`creative.render.validated` provider timing fields, `creative.preview.queued`/`creative.preview.ready`/`creative.preview.polled`, `creative.render.failed` explicit provider codes; `creative.render.validated` no longer embeds sample-frame payloads.
- Additive console commands: `video_c09_demo_remap`, `video_c09_bad_replay_project`, `video_c09_perf_project`, `video_export_preview_async`, `video_export_preview_poll`; existing media probe/package commands extended for schema-v2 replay and provider verification.

# State / schema changes

- Provider manifest schema `c09-replay-frame-provider/1` (source replay path, project state, camera, frames/timeline/source time, output dims/raw path).
- Provider result metadata JSON adds `init_ms`/`reconstruct_ms`/`render_ms`/`readback_ms`/`raw_write_ms`/`frame_loop_ms`, frame metadata and `child_exit_code` when nonzero teardown exit is accepted after complete artifact validation.
- Perf fixture adds `replays/c09-demo/assets/demo_replay_perf.replaylog.jsonl` with 180 ticks (main fixture remains 120 ticks); generated assets under `replays/` are runtime outputs, not tracked source.

# Deleted paths

- None. Placeholder production rendering code was removed from executable paths; legacy replay test fixtures remain only as explicit-rejection fixtures. Shared concurrent peer edits were preserved.

# Diagnostics

- `StructuredLogger` General category events from C09/provider phases: `creative.render.started/progressed/validated/completed/failed`, `creative.render.preview`, `creative.render.replay_frame`, `creative.preview.queued/ready/polled`, `creative.effect.registered`, `creative.render.effect_applied`, `creative.render.parameter_evaluated`, `creative.media.inventory/import_rejected`, `creative.project.package.created/imported/verified`, `video_editor.export.validated/completed/notification.shown/failed`, with explicit provider/reason codes and phase timings.

# Validation

## Build evidence (separate from runtime proof)
- Final proof generation 1352: request `build-request-ebdddc0946fd` (agent `creative-c02-agent3`, path `src/creative/creative-video.cpp`), attempt `game-dll-20261216T190300768350Z-46bacd`, published DLL `build/game/generation-1352/game-g1352.dll`, SHA-256 `d9540af58a07489b04ee6302ba9882f54a683a9e729fc081700073efa7b1262a`. Postmortem `.dev/build-timings/game-dll-20261216T190300768350Z-46bacd.json`: total 358.1s, compile 198.3s, link 58.5s, slowest `src/creative/creative-video.cpp` 192.9s, min free RAM 712.3MB; recorded in `issue-54de55cb8e5e`.
- Prior provider runtime generation 1349: request `build-request-99228d418066`, attempt `game-dll-20261216T184239778297Z-e06fea`, DLL SHA-256 `ed6c04229322d21412b02b9cf8bcc6fca588b886fe20575205c544769e353143`, total 235.9s; recorded postmortem/suggestion in issue. Other shared generations 1347/1348/1350 were peer/shared builds whose postmortems were also read and recorded.

## Runtime evidence (visible isolated generation-1352 runs)
- Main C09 scenario `creative_c09_video_export_v1`, run `20261216_192435`: PASS 67/67, `execution_complete=true`; result `logs/2026-12-16/20261216_192435/scenario-results/creative_c09_video_export_v1-scenario-creative_c09_video_export_v1-fb1ea455.json`; client journal `logs/2026-12-16/20261216_192435/client-01/events.jsonl`.
- Independent main verifier: `python devscripts/quality/verify_creative_c09.py --events logs/2026-12-16/20261216_192435/client-01/events.jsonl --out docs/measurements/2026-12-16-c09-real3d-export.json` exit 0/`ok=true`; all 8 checks pass (`mp4`, `mov`, `preview_png`, `package`, `real3d_visual`, `real3d_provider_events` with 34 checks all ok, `avi_absent`, `missing_absent`). Provider event journal contains 13 `creative.render.replay_frame` events; 11,873 journal events inspected.
- Real-3D fixture PNG metrics on gen1352: baseline 320x180 `non_black_pixels=57600`, `distinct_colors=6993`, `mean_luma=226.50`, `hdiff=2.084`, `vdiff=2.676`; camera 0ms FOV 72/roll 0, camera 1500ms FOV 82.5/roll 4.5; hide actor hidden=`npc_1` visible=`player`; move player `[1.95,-60.25,3.2]` vs baseline `[-0.55,-60.25,2.3]`; remap timeline 1s -> source 500000us/tick 30 with actor pose `[-1.0,-60.5,2.3]`; bad provider no frame/PNG and explicit `source-invalid`.
- Independent decoded export checks: MP4 (320x180@30, 60 frames, 2000ms, 96,000 audio frames, full decode exit 0, audio sync error 0 samples); MOV (160x90@24, 48 frames, 2000ms, 96,000 audio frames, full decode exit 0, sync error 0 samples); decoded MP4 mid frame vs real-3D preview mean abs diff 5.606 (tolerance 15); package roundtrip/verify passed.
- Perf scenario `creative_c09_real3d_perf_1080p60_v1`, run `20261216_192157`: PASS 11/11, `execution_complete=true`; result `logs/2026-12-16/20261216_192157/scenario-results/creative_c09_real3d_perf_1080p60_v1-scenario-creative_c09_real3d_perf_1080p60_v1-517cd1fc.json`; client journal `logs/2026-12-16/20261216_192157/client-01/events.jsonl`.
- Independent perf verifier: `python devscripts/quality/verify_creative_c09_perf.py --mp4 replays/exports/c09-perf/c09_real3d_1080p60.mp4 --events logs/2026-12-16/20261216_192157/client-01/events.jsonl --out docs/measurements/2026-12-16-c09-real3d-perf.json` exit 0/`ok=true`; video check and events check both `ok=true`.
- Static/mutation: `python devscripts/quality/test_creative_c09.py` → `PASS: C09 real 3D provider/compositor/export static contract (648163 bytes, 12 mutations detected)`.

# Measured evidence

- 4s 1920x1080@60 real-3D export output: `replays/exports/c09-perf/c09_real3d_1080p60.mp4`, 3,424,915 bytes, SHA-256 `9e212c3da41d298bb22a24d663ab1a3427a112bfead0083c7ca772e5c8e73904`; decoded 240 frames at 1920x1080@60, container duration 4000.0ms, audio 48kHz stereo 192,000 samples (4000.0ms), audio sync error 0 samples; decoded frame 120 `non_black_ratio=0.531`, `distinct_colors_sampled=111606`, `mean_luma=53.09`, `mean_abs_horizontal_diff=6.924`.
- Perf breakdown (`creative.render.validated`, gen1352 run `20261216_192157`): `worker_ms=53001.25`; `provider_ms=8677.59` (`provider_init_ms`/layer init 2263.04, `provider_reconstruct_ms=2079.62`, `provider_render_ms=2062.12`, `provider_readback_ms=627.31`, `provider_raw_write_ms=1514.50`, `frame_loop_ms=4203.92`); `composite_ms=28627.89`; `audio_mix_ms=145.68`; `encode_ms=5709.93`; `validate_ms=1663.52`; `main_thread_poll_max_ms=0.141`.
- Comparison: recorded placeholder baseline `worker_ms=93215.88` (4s 1080p60, docs/evidence run `20261216_080340`), real-3D result 1.759x faster (43.14% reduction). Provider layer `replay_main` rendered 240/240 frames, outcome `rendered`, source hash `eb1db7af3b83819654a1d28dbdacbc6be6bf9f57cb69eaf93b48627c8e4c8f4a`, `total_ticks=180`, half-speed source-time checks at timeline 0/2000000/3983333 -> source 0/1000000/1991667 (ticks 0/60/119).
- Preview latency on gen1352 (3–5s per sync preview under idle host): `preview1000` 320x180 `non_black_pixels=57600`, `distinct_colors=6993`, `mean_luma=226.5`; exported MP4 vs preview independent diff 5.57.

# Regression review

- Runtime-discovered and resolved regressions during this work: provider manifest misclassification (`source_corrupt_json`) fixed by manifest suffix/content detection; provider child teardown hang/0xC0000374 fixed via normal shutdown plus validated-artifact acceptance/parent termination; sync preview 15s timeout under disk/build contention addressed by child termination and rerun under idle host; `creative.render.validated` 17KB truncation fixed by removing sample frames from summary; verifier temp-dir/ffmpeg compatibility fixed in verifier scripts; perf source-time range failure fixed with separate 180-tick fixture.
- Regression evidence: main scenario PASS 67/67 on final gen1352 run `20261216_192435`; perf scenario PASS 11/11 run `20261216_192157`; mutation tests reject placeholder/camera/geometry/source-time defects (12 detected). No separate regression file appended because defects were introduced/fixed within this feature delivery; issue `issue-54de55cb8e5e` records all evidence and postmortems.

# Human acceptance

- Visual/human review: not claimed; visible isolated scenarios and journals were executed and inspected, but no explicit human visual acceptance session was performed.
- Multiplayer/deployment/production review: not claimed. C05 schema-v2 recording sources were not modified; provider fixtures are generated test artifacts.

# Agent handoff context

- Owner: `creative-c02-agent3` (C09 provider/compositor/export). Peer owners: Agent1 C07/C06 host/Lua controls; Agent4 C06 presentation/state; peer build authority via root dev-loop.
- Key files to inspect: `src/replay/replay-frame-provider.*`, `src/creative/creative-video.*`, `src/replay/replay-export-subprocess.cpp`, `src/replay/replay-export.cpp`, `src/engine/engine-tick-{camera,render,ui}.cpp`, `devscripts/scenarios/creative_c09_*`, `devscripts/quality/verify_creative_c09*.py`, `docs/specs/creator-tools/creative-video-compositor-export.md`.
- What not to redo: provider manifest detection/acceptance, C04 camera/remap consumption, C06 reconstructed provider render/readback, bounded validated event summary, dedicated perf fixture, main/perf runtime proof on gen1352.
- Next exact steps: human visual acceptance/Gate 2 review of exported footage if desired; consider splitting `src/creative/creative-video.cpp` to reduce 147–193s compile time under build pressure; full C06 entity/HUD/weapon/projectile rendering remains available but not claimed in this pass.

# Automatic evidence

- Expanded git status showed shared dirty checkout with peer changes; this session's owned changes are the provider/compositor/engine-hook files, C09 scenarios/verifiers/tests, spec, measurements and this changelog.
- Build identity: `build/game/generation-1352/game-g1352.dll` SHA-256 `d9540af58a07489b04ee6302ba9882f54a683a9e729fc081700073efa7b1262a` (attempt `game-dll-20261216T190300768350Z-46bacd`); generation 1349 SHA-256 `ed6c04229322d21412b02b9cf8bcc6fca588b886fe20575205c544769e353143` (attempt `game-dll-20261216T184239778297Z-e06fea`).
- Runtime journals/reports: `logs/2026-12-16/20261216_192435/client-01/events.jsonl`, `logs/2026-12-16/20261216_192157/client-01/events.jsonl`, `docs/measurements/2026-12-16-c09-real3d-export.json`, `docs/measurements/2026-12-16-c09-real3d-perf.json`.
- Postmortems: `.dev/build-timings/game-dll-20261216T190300768350Z-46bacd.json` (gen1352), `.dev/build-timings/game-dll-20261216T184239778297Z-e06fea.json` (gen1349), `.dev/build-timings/game-dll-20261216T182633402721Z-c150aa.json` (gen1348), `.dev/build-timings/game-dll-20261216T184746090347Z-e96ad4.json` (gen1350).
