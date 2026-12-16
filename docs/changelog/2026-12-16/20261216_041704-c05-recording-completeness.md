// 2026-12-16
# Task

- Task ID: opencode-creative-platform-agent4-c05
- Session ID: opencode-creative-platform-agent4-c05
- Owner: opencode-creative-platform-agent4
- Focus: C05 replay capture completeness and verification
- Summary: Implemented and runtime-verified presentation-complete replay capture (schema v2 `.replaylog.jsonl`), bounded checkpoints with sidecar persistence, canonical replay lifecycle/verification events, honest inspect verification, and off-main-thread verify/inspect dispatch; all C05 scenarios pass on generation 1316.
- Status: completed
- Date, time, timezone: 2026-12-16T04:17:04Z, ISO 8601
- Branch: codex/creative-studio
- Base commit: b401b4e336ecb7dba6d98b4bb15d53044ccd3bfe
- Final commit: b401b4e336ecb7dba6d98b4bb15d53044ccd3bfe

# Pre-existing changes

- Exact status output: shared checkout contains concurrent peer edits (C01/C02/C03/C04/C10, vehicle AI, harness, docs); this session only owns replay capture files, C05 scenarios, C05 test helper, and C05 docs.
- Files not created or modified by this session: `src/creative/*`, `src/luau/*`, `src/vehicles/*`, `src/ai/*`, `src/engine/whole-game-entry.cpp`, `src/engine/engine-tick-replay.cpp` hooks added by this task only where required, `devscripts/dev-loop.py`, `devscripts/dev_loop/*`, `config/module-targets.json`.

# Requested behavior

Issue `issue-09ac398deea2` (C05 Recording Completeness under `issue-7fa82d2dcce5`): presentation-complete gameplay recording for actors, cameras, weapons, projectiles, tracers, damage numbers, particles, decals, lights, animations/poses, vehicles/ball/world objects, audio/HUD, stable IDs, source ticks, incremental bounded I/O with hash verification, canonical `replay.*` events, shared capture architecture, rejection of mutated/missing sources, and live runtime proof.

# Decision record (required for any source or config change)

## Change: sidecar extension with schema v2 incremental stream instead of editing wide replay headers
- Problem and observed evidence (run/issue link): `replay.h`/`replay-scene.h` exceed 100 affected sources; C05 needed new manifest/coverage/stream-verification capabilities without broad header fanout. Issue `issue-09ac398deea2`.
- Options considered:
  1. Extend `replay.h` and `replay-scene.h` directly - rejected because header fanout >100 sources would force whole-game recompilation and risk shared-tree contention.
  2. Add narrow `src/replay/replay-capture.h/.cpp` sidecar hooks and a schema v2 append-only stream - chosen.
- Why this option: isolates capture ownership, keeps existing recorder/player/export owners intact, and limits compiler fanout.
- Falsifiable check: build generation 1316 links with only replay capture/command TUs recompiled; `replay_recording_*` scenarios record/verify streams with canonical events.
- Rollback: remove `replay-capture.*`, the command registration call, and hooks; existing legacy replay paths remain.

## Change: incremental lossless actor deltas and single-pass streaming verification
- Problem and observed evidence (run/issue link): gen1304 run `20261216_011159` wrote 193 MB for 100 jugger_horde actors and verify blocked >15 s; gen1312 completeness run `20261216_023744` still needed compact per-tick data.
- Options considered:
  1. Keep full actor JSON every tick - rejected because repeated identity strings and pose tables made 100-actor streams ~56 KB/tick and verify too slow.
  2. Emit full actor on first snapshot and lossless `delta:true` changed-field records thereafter, merged by all readers; verify stream in one hash+parse+reconstruct pass - chosen.
- Why this option: preserves exact recorded state/checkpoint tolerances while reducing repeated data; single pass removes duplicate hash/parse work.
- Falsifiable check: completeness run `20261216_040913` records 4675 ticks in 16.55 MB, verify completes in 3280 ms with `checkpoints_checked=9`, `tick_continuity=true`, `bounded_read=true`.
- Rollback: revert delta branch in `processCommit`/`ReconState`/`loadStreamClip`; old full-actor streams remain readable.

## Change: checkpoint sidecar persistence and honest inspect verification
- Problem and observed evidence (run/issue link): gen1314 mutations run `20261216_035025` accepted `actor_id_change` with `checkpoints_checked=0` because `loadCheckpoints` only read the verifier's current run journal; journal path is empty in game-DLL bridge (`MIMITA_EVENTS_FILE` fallback added too).
- Options considered:
  1. Derive original run journal path from record_id timestamp - rejected because record_id timestamp differs from run directory id (`rpl-20261216_034833` vs run `20261216_034821`) and cannot work for copied fixtures.
  2. Persist bounded checkpoint records in `<recording>.checkpoints.jsonl` alongside the stream, copy sidecar with mutation fixtures, and fall back to it when the current journal has no matching record_id - chosen.
- Why this option: arbitrary `replay.verify <path>` and mutated fixtures compare checkpoints independently of the current execution journal; also honest inspect sets `tick_verified=true` only after actual `compareCheckpoint`.
- Falsifiable check: mutations run `20261216_041313` rejects `actor_id_change` with `checkpoint_mismatch:actor_missing:RL TEST: replay_recording_vehic@tick=0`; inspect emits `tick_found=true`, `checkpoint_recorded=true`, `checkpoint_verified=true`, `tick_verified=true`.
- Rollback: remove sidecar write/copy/fallback; current-journal fallback remains.

## Change: store unsupported coverage entries before continue
- Problem and observed evidence (run/issue link): gen1312 completeness `20261216_023744` failed with `category_missing:captions` although hash/ticks/checkpoints matched; `coverageObject` hit `continue` before `out[category] = std::move(entry)` for captions/voice_chat.
- Options considered:
  1. Relax verifier to ignore missing unsupported categories - rejected because explicit unsupported reporting is required by R-REPLAY-CAPTURE-01.
  2. Assign `out[category]` before the unsupported-branch continue - chosen.
- Why this option: preserves strict coverage verification and explicit unsupported status/reason/plan.
- Falsifiable check: completeness run `20261216_040913` has coverage `captions`/`voice_chat` status `unsupported`, `categories_unsupported=["captions","voice_chat"]`, and verify completes with `checkpoints_checked=9`.
- Rollback: remove the pre-continue assignment.

## Change: off-main-thread verify/inspect dispatch via host Jobs
- Problem and observed evidence (run/issue link): gen1314 vehicle run `20261216_034821` froze client main thread >17.5 s in `NtCreateFile/CreateFileA` during synchronous `replay.verify_latest`; stall-stack pointed at recording file open.
- Options considered:
  1. Keep synchronous verify on frame thread - rejected because OS file-open stalls violate main-thread responsiveness and command deadlines.
  2. Enqueue verify/inspect work through existing `mimita::game::runDetached` host Job capability behind a serialization mutex; scenarios wait for completion events - chosen.
- Why this option: reuses host lifetime-leased worker without new generation threads, keeps frame thread responsive, and preserves all verification events/fields.
- Falsifiable check: vehicle run `20261216_041108` logs `terminal.command.completed` for `replay.verify_latest` at 04:11:31.162, `replay.verify.completed` at 04:11:34.089 (417 ms worker duration), no stall watchdog during verify; inspect completes at 04:11:36.762 with checkpoint verified.
- Rollback: call `ReplayCapture::verifyPath`/`inspectPath` directly in command handlers.

# Specification alignment

- Current specification paths: `docs/specs/replay/replay.md` (R-REPLAY-CAPTURE-01), `docs/specs/creator-tools/video-editor.md`.
- Exact requirements: stable IDs, source ticks, explicit category coverage/unsupported reasons+plans, incremental bounded stream I/O with SHA-256 footer, checkpoint reconstruction comparison, rejection of missing/corrupt/mutated sources, canonical `replay.*` events, no unverified substitution.
- Why the change follows the specification: schema v2 stream/events implementation in `src/replay/replay-capture.cpp`, command handlers in `replay-recording-commands.cpp`, and scenarios/assertions map directly to R-REPLAY-CAPTURE-01; unsupported categories remain explicit; playback/export end-to-end acceptance is documented as C09/C07-owned and not claimed here.
- Conflicts or decisions: none open for C05 first slice; unsupported presentation categories documented with reconstruction plans.

# Exact implementation changes

## File: `src/replay/replay-capture.h` / `src/replay/replay-capture.cpp`
- Manifest/coverage/stable IDs, schema v2 `.replaylog.jsonl` writer/reader, footer index/hash, bounded checkpoints + sidecar, lossless actor deltas, single-pass verify, honest inspect fields, canonical replay events, `MIMITA_EVENTS_FILE` fallback, coverage unsupported entry fix, checkpoint source-path fallback.

## File: `src/replay/replay-recording-commands.cpp`
- `record_start`/`record_stop` and async-queued `replay.verify_latest`, `replay.verify`, `replay.inspect_latest`, `replay.inspect` via host `runDetached` with serialized I/O mutex.

## File: replay hooks (`replay-recorder*.cpp`, `replay-io-save.cpp`, `replay-player*.cpp`, `replay-export*.cpp`, `terminal/replay-commands.cpp`, `engine-tick-replay.cpp`, `weapon-rocket-launcher.cpp`, `dynamic-light.h`, `world-project-sha256.*`)
- Capture wiring, validation/rejection, playback/export lifecycle events, extension-channel capture.

## File: `devscripts/scenarios/replay_recording_{completeness,vehicle,mutations}_v1.json` + `devscripts/quality/test_replay_capture.py`
- Runtime assertions for lifecycle fields, coverage, checkpoints, verify timing/fields, honest inspect, and mutation rejection; awaited async completion events; offline regression self-test (`sha256+coverage_unsupported_matrix+async_dispatch_source`).

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `src/replay/replay-capture.h/.cpp` | no schema-v2 capture/verifier | presentation capture, stream, checkpoints, verification | C05 core | remove file/revert hooks |
| `src/replay/replay-recording-commands.cpp` | no record/verify/inspect commands | commands + async dispatch | C05 console surface | revert file |
| `devscripts/scenarios/replay_recording_*.json` | absent | 3 runtime scenarios | C05 proof | remove files |
| `devscripts/quality/test_replay_capture.py` | absent | mutation/evidence/offline self-test helper | C05 regression | remove file |
| `docs/specs/replay/replay.md` | no R-REPLAY-CAPTURE-01 | spec rule/decision log | durable contract | git checkout spec |

# Contract / ABI changes

- Contract: canonical replay events `replay.record.started/stopped/checkpoint`, `replay.verify.completed/failed`, `replay.inspect.sampled`, `replay.source.rejected`, playback/export lifecycle hooks; schema v2 stream with delta actors + checkpoint sidecar. No new public ABI version bump; additive events/fields.

# State / schema changes

- Domain: replay source format schema v2 (`.replaylog.jsonl`) plus `<recording>.checkpoints.jsonl` sidecar; legacy JSON enriched with schema v2 manifest/coverage. Migration: legacy JSON remains readable.

# Deleted paths

- None from this session.

# Diagnostics

- Owner/category: Replay/General canonical `StructuredLogger` events with bounded checkpoint cadence (first tick, 1 s, every 10 s, at most 32), footer perf/coverage, verify failure reasons and inspect checkpoint failure reason; no per-tick unbounded journal events.

# Validation

- Focused skill paths and results: `R-REPLAY-CAPTURE-01` runtime scenarios on generation 1316:
  - `replay_recording_completeness_v1` run `20261216_040913` gen1316: PASS 40/40; 4675 ticks, 16,552,652 bytes, 9 checkpoints, verify 3280.4 ms, no verify/rejection failures; inspect tick 600 verified.
  - `replay_recording_vehicle_v1` run `20261216_041108` gen1316: PASS 29/29; 705 ticks, 2,538,521 bytes, 3 checkpoints, verify 416.6 ms; async command returned promptly and client stayed responsive; inspect tick 60 verified.
  - `replay_recording_mutations_v1` run `20261216_041313` gen1316: PASS 6/6; 4 verify failures + 4 source rejections with reasons `source_hash_mismatch`, `category_missing:damage_numbers`, `checkpoint_mismatch:actor_missing:RL TEST: replay_recording_vehic@tick=0`, `source_missing`; no verify.completed.
- Tests and exact commands:
  - `python devscripts/quality/test_replay_capture.py verify-journal --journal logs/2026-12-16/20261216_040913/client-01/events.jsonl --min-ticks 3600 ...` -> PASS.
  - `python devscripts/quality/test_replay_capture.py verify-journal --journal logs/2026-12-16/20261216_041108/client-01/events.jsonl --min-ticks 300 ...` -> PASS.
  - `python devscripts/quality/test_replay_capture.py verify-mutation-journal --journal logs/2026-12-16/20261216_041313/client-01/events.jsonl` -> PASS.
  - `python devscripts/quality/test_replay_capture.py self-test` -> PASS (`sha256+coverage_unsupported_matrix+async_dispatch_source`).
- Build status: generation 1316 published; DLL `build\game\generation-1316\game-g1316.dll` sha256 `d8a61a9c6b3d7755f441f91f79fbd3d59d1f6b4282c05347f33be2a82917045a`; changed paths include `src/replay/replay-capture.cpp`, `src/replay/replay-recording-commands.cpp`, `src/luau/luau-runtime.cpp`.
- Runtime or hot-reload evidence: isolated visible runs pinned to gen1316 above; main-thread stall watchdog only saw startup menu stalls, not during async verify/inspect; terminal commands completed before worker replay events.
- Output files: `replays/recordings/20261216_040932-rpl-20261216_040932-30832-1.replaylog.jsonl` (+ `.checkpoints.jsonl`), `replays/recordings/20261216_041117-rpl-20261216_041117-28572-1.replaylog.jsonl` (+ sidecar), `replays/capture-tests/*` fixtures.

# Measured evidence

- Before values: gen1304 run `20261216_011159` 193 MB / ~70 s jugger_horde stream, verify blocked >15 s, no replay events in journal; gen1314 vehicle run `20261216_034821` main-thread CreateFileA stall >17.5 s; gen1314 mutations run `20261216_035025` 3/4 rejections (actor_id_change accepted, checkpoints_checked=0).
- After values: gen1316 completeness 16.55 MB / 4675 ticks, verify 3280.4 ms, checkpoints_checked=9; vehicle 2.54 MB / 705 ticks, verify 416.6 ms, checkpoints_checked=3; mutations 4/4 rejected. All C05 assertions pass (40/40, 29/29, 6/6).
- Timestamps: 2026-12-16T04:09–04:14Z.
- Tick/frame/network measurements: completeness 60 Hz source stream; vehicle 705 ticks; no verify-induced frame watchdog stalls.

# Regression review

- Regression entry appended: no (new C05 capability + fixed defects within same feature; no existing confirmed regression file added).

# Human acceptance

- Visual review: not claimed.
- Gameplay review: not claimed beyond automated visible scenario runs and journal evidence.
- Multiplayer review: not claimed.
- Still unverified: end-to-end playback/export video lifecycle ownership C07/C09; unsupported full skeletal rig / ragdoll joint physics / captions / voice chat; product Gate1/Gate2 acceptance.

# Agent handoff context

- Owner: opencode-creative-platform-agent4 (C05), coordinator opencode-creative-platform-agent1.
- Files to check: `src/replay/replay-capture.cpp`, `src/replay/replay-recording-commands.cpp`, C05 scenarios/test helper, spec decision log.
- What another agent should not redo: C05 capture/verification implementation and gen1316 runtime proofs.
- Next exact step: coordinator updates capability ledger/parent and unlocks C06/C07 dependent work per verified prerequisites.

# Automatic evidence

- Branch/base/final: codex/creative-studio b401b4e336e / b401b4e336e (shared dirty tree; no commits created by this session).
- Git status: shared checkout contains concurrent peer edits; C05 files listed above.
- Build identity: generation 1316, build-request-78a6916f33e2 / attempt game-dll-20261216T040047920310Z-4df7ca; DLL sha256 d8a61a9c6b3d7755f441f91f79fbd3d59d1f6b4282c05347f33be2a82917045a.
