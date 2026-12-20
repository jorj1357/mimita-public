# Creative RPG NPC playtest crash: perf scope thread ownership fix and proof — 2026-12-19

- Issue: `issue-3d8e64aefe02` (parent `issue-565902eed8a7`)
- Agent/session: `creative-rpg-cont` / `work-de0599c76e6c`
- Rules: `R-PERF-SCOPE-THREAD-01`, `R-PERF-SPIKE-REPORT-BOUND-01`
  (`docs/specs/performance/performance.md`)

## Root cause (proven from minidumps and source)

1. Editor Play Test (`MapEditor::playTest`, `src/mapeditor/map-editor.cpp`)
   starts an in-process listen server via `MimitaNet::startListenServer`
   (`src/network/server.cpp:2518`, thread name `listen-server-sim`). The
   client process therefore has two threads that reach `PerfScopeGuard`
   code: the main game/render thread and the listen-server simulation thread.
2. `gPerfScopes`, `gPerfScopeCount`, `gPerfScopeStack`, `gPerfScopeStackDepth`
   and the correlation stacks were plain globals without synchronization.
   While the main thread was inside `perfAggregateScopes` (after sizing
   `std::vector<double> childInclusiveSum(gPerfScopeCount, 0.0)`), the listen
   server thread incremented `gPerfScopeCount`. The fill loop then saw the
   larger count and validated `cap.parentIndex < gPerfScopeCount` against the
   new value, writing `childInclusiveSum[cap.parentIndex] += inclMs` past the
   allocated buffer and corrupting the adjacent heap block header. The
   destructor's `free` then faulted in `ntdll.dll` (`RtlFreeHeap` path,
   `ACCESS_VIOLATION`, read at `0xffffffffffffffff`).
3. Minidump proof on the crashing stack frame (`game-*.dll+0x223238` =
   return after `operator delete` inside `std::_Vector_base<double>::~_Vector_base`
   called from `perfAggregateScopes`):
   - Run `20261219_060930` (gen 1390, client PID 908): the
     `childInclusiveSum` vector fields were
     `begin=0x24e47091ad0, end=cap=0x24e47091fb8` (1256 bytes = 157 doubles),
     while the `std::vector<Entry>` fields were
     `begin=0x24e46bbd3e0, end=cap=0x24e46bbe800` (5152 bytes = 161 × 32-byte
     entries). The scope count grew from 157 to 161 during the function.
   - Run `20261219_150332` (gen 1391, client PID 27224): child vector
     `begin=0x26841d53870, end=cap=0x26841d53da8` (1336 bytes = 167 doubles);
     entries `begin=0x2683b1c3400, end=cap=0x2683b1c4940` (5440 bytes = 170 ×
     32-byte entries). Same count growth 167 → 170 and same crash stack in
     `perfAggregateScopes` → `Perf::endFrame` → `engineTickRenderFrame` →
     `renderWholeGame` → module export.
4. This is not goblin-avatar specific: the same playtest/editor-reopen flow
   with `role="counter_terrorist"` (avatar `abusiveboy`) also failed in run
   `20261219_150512` (client PID 6268 gone before `luau_fire interact`, no
   `process.crash` event retained) while an identical reopen run
   `20261219_150658` passed. Original run `20261219_061221` had the same
   abrupt-exit shape; both are the same class of heap corruption under the
   shared process listen-server thread.
5. Secondary hardening: `perfWriteSpikeReport` used `char msg[8192]` with
   unchecked `pos += snprintf(...)`; it is bounded now by
   `perfBoundedAppend`. Note: the 8320-byte `fields.message` values in earlier
   journals are the 8189-byte report body plus a separately appended 131-byte
   status suffix and did not by themselves prove an overflow; the overflow was
   latent for larger scope counts. This fix was already in gen 1391, and gen
   1391 still crashed in run 20261219_150332, confirming the scope-count race
   was the actual crash cause.

## Fix

- `src/perf/perf-spike.cpp`:
  - `perfScopeOwnerForCurrentThread()` / `perfBindScopeThreadToCurrent()`:
    frame scope ownership is bound to the main frame thread; `PerfScopeGuard`,
    `perfSetCorrelation` and `perfClearCorrelation` ignore non-owner threads.
  - `perfAggregateScopes` and `perfWriteSpikeReport` snapshot
    `const int scopeCount = gPerfScopeCount;` once and use it for vector
    sizes, bounds checks and loops.
  - `perfBoundedAppend` bounds all spike-report appends to `msg[8192]`.
- `src/perf/perf.cpp`: `Perf::beginFrame()` calls
  `perfBindScopeThreadToCurrent()`.
- `src/perf/perf-frame.cpp`: `currentScopeSelfMs()` and `perfCaptureFrame()`
  snapshot the scope count.
- `devscripts/scenarios/rpg_creator_restart_reopen_v1.json`: corrected the
  stale `A-EDITOR` assertion (fresh open emits `creator.project.action.applied`
  with `editor_active=true`, not `map-editor.create.applied`).

## Build evidence (separate from runtime proof)

- `build-request-3065ec394d1a` → generation 1391, DLL
  `build/game/generation-1391/game-g1391.dll`, sha256
  `2de1e93835cc2e4dc0426648c0c29c78e0fae875c50f8b3777738fac606a3109`
  (`R-PERF-SPIKE-REPORT-BOUND-01` only; crashed in run 150332).
- `build-request-ed32c9858078` → generation 1392, published,
  DLL `build/game/generation-1392/game-g1392.dll`, sha256
  `908a3bc759df4021c3bb71d83f63b2b4f9b3235dccfaa1feaf56bce1ef8ba2b0`.
  Postmortem `.dev/build-timings/game-dll-20261219T151848430640Z-41a1f7.json`:
  total 74.937 s, compile 20.359 s, link 18.437 s, object_scan 5.063 s,
  publish 1.656 s, 3 changed sources, 4 compiled / 783 skipped, budget 120 s
  (under by 45 s). Largest measured pressure: host CPU peak 100.0%, minimum
  free memory 2727.9 MB; suggestion: move concurrent builds/tests off the
  critical path. `why` attached.

## Runtime proof (pinned generation 1392, SHA above)

All runs used the root dev-loop isolated visible run path; generation 1392
was loaded and hash-verified in scenario results; client and server journals
retained.

| Run | Scenario | Result | Key journal evidence |
|---|---|---|---|
| `20261219_152104` | `rpg_creator_goblin_crash_repro_v1` (create + playtest, 2 goblin NPCs) | PASS 12/12 | `luau.actor.spawn` ×2 (actors 100/101, avatar `goblin`, role `goblin`), `luau.interaction.activate` ×2, `vehicle.ui.announce` ×2, `map-editor.returned` ×1, `process.crash` 0; 14 NPC animation event kinds; 0 warn/error events |
| `20261219_152215` | `rpg_creator_restart_reopen_goblin_v1` (fresh process open saved `rpg_goblin_probe`) | PASS 9/9 | `creator.project.action.applied` action edit, playtest started, spawn ×2, activate ×2, announce ×2, returned, crash 0 |
| `20261219_152257` | `rpg_creator_restart_reopen_goblin_v1` (second fresh-process reopen) | PASS 9/9 | same full flow; crash 0 |
| `20261219_152342` | `rpg_creator_restart_reopen_v1` (fresh process open saved `rpg_slice5_probe`, counter_terrorist) | functional flow complete; only stale `A-EDITOR` assertion failed | spawn ×2 (`abusiveboy`), activate ×2, announce ×2, returned, crash 0; scenario assertion fixed |
| `20261219_152419` | `rpg_creator_restart_reopen_v1` (second reopen before assertion fix) | functional flow complete; same stale `A-EDITOR` only | spawn ×2, activate ×2, announce ×2, returned, crash 0 |
| `20261219_152520` | `rpg_creator_restart_reopen_v1` (after assertion fix) | PASS 8/8 | fresh-process open, persisted script, spawn ×2 (`abusiveboy`), activate ×2, announce ×2, returned, crash 0 |

Pre-fix comparison: generation 1391 runs `20261219_150332` (goblin reopen)
crashed with the same minidump stack and `20261219_150512` (counter reopen)
abruptly lost the client; generation 1390 run `20261219_060930` crashed
with the same signature. Post-fix generation 1392 had 6/6 runs without
`process.crash` and 4/4 editor-reopen runs completed dialogue + return.

Persisted measurement extracts (from `measure-events.py`) and journal
identities are in:
- `docs/evidence/creative-rpg/measure-20261219_152104.md`
- `docs/evidence/creative-rpg/measure-20261219_152215.md`
- `docs/evidence/creative-rpg/measure-20261219_152520.md`

## Limits / not claimed

- This proves the editor Play Test scope-race crash and fresh-process reopen
  dialogue flow on generation 1392; it does not claim human visual acceptance,
  authored NPC animation clips/template modes, script safety, pause/collab,
  or final combined RPG reward/inventory acceptance.
- The run `20261219_150512` and `20261219_061221` abrupt exits have no retained
  minidump in those run dirs; the shared root-cause classification is based on
  the reproduced per-thread scope-count mismatch in the same editor-playtest
  path (runs 060930 and 150332) and the now-clean reopen proof.
