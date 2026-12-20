# Creative RPG continuation: perf scope thread-ownership crash fix and editor-playtest proof

- Session ID: work-de0599c76e6c
- Owner: creative-rpg-cont
- Status: controller crash root-caused and proven fixed on generation 1392; remaining creative RPG slices (authored NPC animation/template modes, script safety, continuous Play/Pause, two-client collaboration, final combined RPG reward/inventory/restart) remain open
- Issue: issue-3d8e64aefe02 (parent issue-565902eed8a7, capability parent issue-7fa82d2dcce5)

# Decision record

## Change: Perf frame scopes belong to one thread and aggregate one stable count

- Problem and observed evidence: `issue-3d8e64aefe02` recorded a client ACCESS_VIOLATION (read at `0xffffffffffffffff` in ntdll) during creator Play Test after two Luau-spawned NPCs. Symbolizing generation-1390/-1391 minidumps resolved the crash stack to `std::_Vector_base<double>::~_Vector_base` called from `perfAggregateScopes` (`src/perf/perf-spike.cpp`) via `Perf::endFrame` and `engineTickRenderFrame`. In run `20261219_060930` the `childInclusiveSum` vector held 157 doubles (1256 bytes) while the sibling `entries` vector held 161 entries (5152 bytes); in run `20261219_150332` the counts were 167 doubles (1336 bytes) versus 170 entries (5440 bytes). The scope count therefore changed while `perfAggregateScopes` ran. The in-process listen-server thread started by `MapEditor::playTest` (`listen-server-sim`, `src/network/server.cpp:2518`) shares `gPerfScopes`/`gPerfScopeCount` without synchronization; once the count grew, `childInclusiveSum[cap.parentIndex] += inclMs` wrote past its heap allocation and corrupted adjacent heap metadata, and the destructor free faulted. The same editor-reopen flow with `counter_terrorist`/`abusiveboy` avatars failed in run `20261219_150512` within the same process shape while an identical run passed, so the crash was not goblin-avatar specific.
- Options considered
  1. Add a mutex around every `PerfScopeGuard` construction/destruction. Rejected: hot-path lock contention on every instrumentation scope and unnecessary serialization when server threads have no frame-scope consumer.
  2. Give every thread its own large thread-local scope array (1024 × ~176-byte entries). Rejected: duplicates ~180 KB per thread and has no consumer for server/worker thread scopes; workers never aggregate or render them.
  3. Bind frame-scope capture to the thread that begins the frame, ignore scope/correlation push-pop from non-owner threads, and snapshot `gPerfScopeCount` once per aggregation/capture. Chosen: smallest change that removes the cross-thread mutation, protects the vector sizing/bounds invariant, and keeps the existing single-thread profiler data path.
  4. Also bound spike-report message appends (`perfBoundedAppend`) found during the same investigation. Kept as secondary memory-safety hardening; gen 1391 carried only this change and still crashed in run `20261219_150332`, proving it was not the root cause. Note: the earlier 8320-byte `PERFORMANCE_SPIKE` field was a 8189-byte report body plus a 131-byte separately appended status suffix, not proof of the msg overflow.
- Why this option: One owner thread for `gPerfScopes` removes the race without changing gameplay behavior or allocating per-thread scope arrays; the count snapshot guarantees vector bounds even under unexpected re-entry. Server-side scopes are diagnostics never consumed by the frame aggregator, so dropping them preserves all presented behavior.
- Falsifiable check: After the fix, a pinned generation-1392 run with an in-process listen server and Luau NPC playtest must complete with no `process.crash` and the same create/playtest/reopen dialogue flow that crashed before. Result: PASS on runs `20261219_152104`, `20261219_152215`, `20261219_152257`, `20261219_152342`, `20261219_152419`, and `20261219_152520` (0 `process.crash`; all assertions pass on 152104, 152215, 152257, 152520; 152342/152419 completed the full dialogue and return flow with only a stale assertion ID before it was corrected).
- Rollback: Remove `gPerfScopeOwnerThreadId`/`perfScopeOwnerForCurrentThread`/`perfBindScopeThreadToCurrent` from `src/perf/perf-spike.cpp` and the `Perf::beginFrame` call in `src/perf/perf.cpp`, and restore live `gPerfScopeCount` reads in `perfAggregateScopes`/`perfCaptureFrame`. Reverting reintroduces the race.

# Specification alignment

- `docs/specs/performance/performance.md`:
  - `R-PERF-SCOPE-THREAD-01` (new): scope capture belongs to the frame owner thread; non-owner scopes ignored; scope count snapshotted for aggregation; good/bad events and decision log recorded.
  - `R-PERF-SPIKE-REPORT-BOUND-01` (new): bounded spike-report append; corrected evidence note about message body vs status suffix.
- `docs/specs/world-projects/world-projects.md` and `docs/evidence/creative-rpg/npc-scope-crash-fix-20261219.md` retain the create/reopen project evidence.

# Implementation

- `src/perf/perf-spike.cpp`: owner-thread binding (`perfScopeOwnerForCurrentThread`, `perfBindScopeThreadToCurrent`), non-owner rejection in `PerfScopeGuard`/`perfSetCorrelation`/`perfClearCorrelation`, local `scopeCount` snapshot in `perfAggregateScopes` and `perfWriteSpikeReport`, and bounded append helper `perfBoundedAppend`.
- `src/perf/perf.cpp`: `Perf::beginFrame()` calls `perfBindScopeThreadToCurrent()`.
- `src/perf/perf-frame.cpp`: `currentScopeSelfMs()` and `perfCaptureFrame()` snapshot `gPerfScopeCount` once.
- `devscripts/scenarios/rpg_creator_goblin_crash_repro_v1.json`: exact crash script/command sequence from `.dev/agent-command-20261219_060930-client-01.jsonl`; pinned to generation 1392.
- `devscripts/scenarios/rpg_creator_restart_reopen_goblin_v1.json`: fresh-process saved-project reopen/dialogue scenario pinned to 1392.
- `devscripts/scenarios/rpg_creator_restart_reopen_v1.json`: pinned to 1392 and corrected stale `A-EDITOR` assertion to `creator.project.action.applied` with `editor_active=true`.
- `devscripts/scenarios/rpg_creator_slice5_npc_dialogue_v1.json`: pinned to 1392 for the next dialogue proof run.
- `docs/evidence/creative-rpg/npc-scope-crash-fix-20261219.md` plus `measure-20261219_152104.md`, `measure-20261219_152215.md`, `measure-20261219_152520.md`: persisted proof and measurement extracts.

# Evidence

Build evidence (separate from runtime proof):
- `build-request-3065ec394d1a` published generation 1391, DLL sha256 `2de1e93835cc2e4dc0426648c0c29c78e0fae875c50f8b3777738fac606a3109` (spike append bound only; crash still occurred in run 150332).
- `build-request-ed32c9858078` published generation 1392, DLL sha256 `908a3bc759df4021c3bb71d83f63b2b4f9b3235dccfaa1feaf56bce1ef8ba2b0`. Postmortem `.dev/build-timings/game-dll-20261219T151848430640Z-41a1f7.json`: total 74.937 s, compile 20.359 s, link 18.437 s, object scan 5.063 s, publish 1.656 s, 3 changed sources, 4 compiled / 783 skipped, budget 120 s under by 45 s. Suggestions: host CPU peak 100%, min free RAM 2727.9 MB; schedule builds away from concurrent runs. `why` present from build note.

Runtime evidence on generation 1392 (all isolated visible runs via root dev-loop; loaded generation/hash verified in scenario results; journals retained):
- `20261219_152104`: `rpg_creator_goblin_crash_repro_v1` PASS 12/12; spawn ×2 goblin actors 100/101, activate ×2, announce ×2, return, `process.crash` 0, 14 NPC animation event kinds, 0 warn/error.
- `20261219_152215` and `20261219_152257`: `rpg_creator_restart_reopen_goblin_v1` PASS 9/9 each; fresh-process reopen, persisted script, spawn ×2, activate ×2, announce ×2, returned, crash 0.
- `20261219_152520`: `rpg_creator_restart_reopen_v1` PASS 8/8; fresh-process reopen of `rpg_slice5_probe`, spawn ×2 `abusiveboy`/`counter_terrorist`, activate ×2, announce ×2, returned, crash 0. Runs `152342`/`152419` already completed the same flow and dialogue/return with only the stale assertion failing before it was corrected.
- Proof records: `evidence-9e88c90e0df8` (152104), `evidence-9a835ffe38ff` (152215), `evidence-a68dc56565b1` (152520), all `result=proven`. Proof tasks `task-proof-f6c3f45c3114` and `task-proof-13f0b8d866f2` verified `proven`; tasks `goblin-npc-crash-investigation` and `fresh-process-reopen-abrupt-exit` marked done.

# Remaining work and unresolved gaps

- `issue-3d8e64aefe02` acceptance is proven on generation 1392 for the editor-playtest crash family and fresh-process reopen dialogue (including goblin and human-avatar NPC roles), but human visual/Gate 2 acceptance is not claimed.
- Still open from the continuation handoff: authored NPC idle animation clip and template update/mode policy; script safety (malformed reload line/column, last-valid preservation, memory quota, infinite-loop quarantine); continuous Play/Pause authoring and pause-preserving chat/file transfer; two-client collaboration; RPG reward/profile/inventory persistence; final combined RPG workflow. Existing proof tasks for earlier slices remain as recorded in the handoff; do not treat this changelog as completing them.
- Secondary note: the `perfWriteSpikeReport` bound fix is in generation 1392 and measured `PERFORMANCE_SPIKE` report bodies stay ≤ 8191 bytes before the suffix; no separate spike-report overflow proof run was needed beyond the gen-1392 scenario journals.
