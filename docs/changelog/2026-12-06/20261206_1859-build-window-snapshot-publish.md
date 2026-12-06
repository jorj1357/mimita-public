# Build window and snapshot publish: one batch build that cannot be interrupted

- Task ID: issue-8bfc1ca56222 / build-architecture
- Session ID: ses_db67df601ffeMFtfgrKi0FIpJl
- Owner: client-perf
- Focus: devscripts/agent_coord.py, devscripts/game_build_worker.py,
  docs/specs/dev-loop/agent-coordination.md, the two affected test files
- Summary: Added a declared build window with a guard block and changed the
  game-DLL publish policy to publish the immutable source snapshot and queue
  mid-build saves as `pending_after_generation` for the next batch. A save can
  no longer discard a completed build.
- Status: implemented and unit-tested; the next batch build is the runtime proof
- Date, time, timezone: 2026-12-06T18:59:40Z, ISO 8601
- Branch: current shared checkout
- Base commit: 7a156d0a (working tree has unrelated uncommitted changes)
- Final commit: working tree (uncommitted)

# Pre-existing changes

- The shared tree already had unrelated edits by other agents (client AI lane,
  server NPC lane, perf gate tooling, vehicles, docs, issues). Preserved and
  not claimed here.
- Files not created or modified by this session: everything outside the four
  source/spec files and two test files listed below and this changelog.

# Requested behavior

- User: "all agents need to coordinate together ... ensure that all code edits
  are done and then just do 1 big build with all of the code edits" and "how to
  ensure we have that shared architecture that no one does a build or no one
  interrupts a build is followed every time".
- Context: two consecutive integration builds were discarded at
  `coherence_validation` only because a peer saved a source file while the
  build was compiling (see Validation).

# Decision record (required for every source or config change)

## Change: build window + snapshot publish

- Problem and observed evidence (run/issue link):
  - attempt `game-dll-20261206T180410055904Z-492d1a` compiled the client TUs
    cleanly but failed with `live source changed during build:
    src/engine/whole-game-entry.cpp` after peer saves to `npc-navigator.*`,
    `server-projectiles.cpp`, and `npc-navigation.cpp`;
  - attempt from `npc-server-perf` (`build-request-8a4399417b92`) failed with
    `live source changed during build: src/audio/music-manager.cpp` because this
    session saved mid-build.
  Both attempts wasted ~8 minutes of compile work each.
- Options considered:
  1. Only announce a save freeze and rely on agents to obey - rejected because
     direct saves bypass the coordination DB and the failure is invisible.
  2. Keep failing closed but abort at the first save to save compile time -
     rejected because completed compiles are still discarded.
  3. Declare a build window that blocks guarded writes, and publish the
     immutable source snapshot with the drifted paths queued for the next
     batch - chosen.
- Why this option: the snapshot the compiler used is already coherent; the
  build worker already hashes the live tree. Recording that drift as
  `pending_after_generation` makes a mid-build save harmless and keeps the
  generation identity honest. The window gives a visible one-build window for
  agents without changing the build payload.
- Falsifiable check (event or metric that proves it worked): a build attempt
  with a deliberate mid-build save still publishes a generation, `current.json`
  and `generation.json` list that path in `pending_after_generation`, the next
  batch's `changed_sources` contains it, and the attempt does not fail
  `coherence_validation` for that cause. `guard --paths <saved path>` returns a
  `build_window` block while a window is open and `ok` after `build window end`.
- Rollback: `git checkout -- devscripts/agent_coord.py
  devscripts/game_build_worker.py docs/specs/dev-loop/agent-coordination.md
  devscripts/quality/test_agent_coord.py
  devscripts/quality/test_game_build_snapshot.py`.

# Specification alignment

- Current specification paths: `docs/specs/dev-loop/agent-coordination.md`
  (`R-COORD-BUILD-WINDOW-01`), `docs/specs/dev-loop/agent-build-queue.md`,
  `docs/specs/performance/performance.md` (`R-PERF-CLIENT-240-01`),
  `docs/specs/npc-behavior/npc-brain.md` (`R-NPC-SERVER-60HZ-01`).
- Exact requirements: one build at a time; no build during a halt/freeze; the
  published generation must be traceable to the source it compiled.
- Why the change follows the specification: the window is a named coordination
  state with events; the snapshot is the identity the worker already compiles;
  the drift list keeps the "what is in this generation" claim exact.
- Conflicts or decisions: only the dev-loop may build (existing
  `build_authority.py` token); this change does not add a second builder.

# Exact implementation changes

## File: `devscripts/agent_coord.py`

- Lines/functions/headings: `build_windows` table; `_active_build_window`,
  `build_windows_active`, `_build_window_for_path`, `build_window_begin`,
  `build_window_end`; `_ensure_writable`; `guard`; `status`; `build window`
  subcommand.
- Old content or behavior: `halt`/`freeze` existed; there was no declared build
  window and `guard` knew nothing about an open build.
- New content or behavior: `build window begin` records the window and the
  existing source roots; `guard` and `edit begin` refuse writes under those
  roots while it is open; `build window end` closes it. `status` lists active
  windows; events `coord.build_window.opened/closed` are emitted.
- Reason: make the one-build window visible and enforceable for guarded writes
  without clobbering an unrelated explicit `freeze`.
- Why unrelated behavior is preserved: explicit freeze/halt/lease checks are
  unchanged; a build window is a separate block kind.

## File: `devscripts/game_build_worker.py`

- Lines/functions/headings: new `live_source_drift`; compatibility
  `verify_live_sources`; the `coherence_validation` call site; the published
  `current` payload; the success `progress.finish` and `emit_result`.
- Old content or behavior: a live source change after the snapshot scan failed
  the attempt at `coherence_validation` and deleted the staging DLL.
- New content or behavior: the drift is recorded, the snapshot publishes, and
  `current.json` / `generation.json` carry `published_from_snapshot`,
  `snapshot_lags_live_tree`, and `pending_after_generation` (path + expected and
  actual sha256 + reason). The success payload carries the count and the console
  prints the queued paths.
- Reason: the compiled snapshot is coherent; a save that arrived after the scan
  is not in it and must be queued, not fatal.
- Why unrelated behavior is preserved: `verify_coherent` (snapshot vs compiled
  objects) still fails a genuinely inconsistent build; only live-vs-snapshot
  drift became non-fatal.

## File: `docs/specs/dev-loop/agent-coordination.md`

- New: `R-COORD-BUILD-WINDOW-01` with good/bad events and the one-build/queued
  drift contract; `coord.build_window.opened/closed` in the required events;
  Decision log entry.
- Reason: the behavior must have a durable rule and observable events.

## Files: `devscripts/quality/test_agent_coord.py`, `test_game_build_snapshot.py`

- New tests: build window blocks `guard` and releases; `live_source_drift`
  returns structured changed/missing entries; the `verify_live_sources` wrapper
  keeps its old strings.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `devscripts/agent_coord.py` | no build window | window + guard block | one-build visibility | `git checkout -- devscripts/agent_coord.py` |
| `devscripts/game_build_worker.py` | live drift fails the attempt | snapshot publishes, drift queued | stop discarding builds | `git checkout -- devscripts/game_build_worker.py` |
| `docs/specs/dev-loop/agent-coordination.md` | no rule | `R-COORD-BUILD-WINDOW-01` | durable contract | `git checkout -- docs/specs/dev-loop/agent-coordination.md` |
| `devscripts/quality/test_agent_coord.py` | no window test | window test | prove the guard | `git checkout -- devscripts/quality/test_agent_coord.py` |
| `devscripts/quality/test_game_build_snapshot.py` | no drift test | drift tests | prove structured drift | `git checkout -- devscripts/quality/test_game_build_snapshot.py` |

# Contract / ABI changes

- Contract: new coordination events `coord.build_window.opened/closed`; new
  `build/game/current.json` and `generation.json` fields
  `published_from_snapshot`, `snapshot_lags_live_tree`,
  `pending_after_generation`.
- Version bump: none.
- Compatibility: additive fields; existing readers ignore them. The dev-loop
  still sees `generation` and `status`.
- Reverse: see table.

# State / schema changes

- Domain: coordination SQLite (`build_windows` table) and generation metadata.
- Old schema: no build window; drift failed the build.
- New schema: `build_windows(id,reason,paths,request_id,opened_by,opened_utc,
  closed_utc)`; additive generation fields.
- Migration: `CREATE TABLE IF NOT EXISTS` on the next store open.
- Reverse: see table.

# Deleted paths

- None.

# Diagnostics

- Owner/category: coordination events `coord.build_window.opened/closed`;
  game-build console line `published from snapshot; N live source(s) queued`.
- Input: window paths/reason/agent; drift path and hashes.
- Decision: a live change after the snapshot scan is queued, not fatal.
- Output: bounded JSON in the coordination events and generation metadata.
- Failure or rejection reason: a genuinely incoherent snapshot (compiled
  objects vs snapshot) still fails `coherence_validation`.
- Rate limiting: per build attempt.

# Validation

- Focused skill paths and results: `docs/specs/dev-loop/agent-coordination.md`,
  `docs/specs/dev-loop/agent-build-queue.md`,
  `docs/specs/performance/performance.md` consulted.
- Tests and exact commands:
  - `python -m py_compile devscripts/agent_coord.py
    devscripts/game_build_worker.py devscripts/quality/test_agent_coord.py
    devscripts/quality/test_game_build_snapshot.py` -> exit 0.
  - `python devscripts/quality/test_game_build_snapshot.py` -> 31 tests OK.
  - `python devscripts/quality/test_agent_coord.py
    AgentCoordTests.test_build_window_freezes_and_blocks_guard` -> OK.
  - Full `test_agent_coord.py` -> 58 tests, 1 failure:
    `test_build_auto_approves_under_idle_host_pressure` expects
    `resource_pressure_idle` while `build_policy` intentionally treats pressure
    as advisory and returns `no_peers`. This is a pre-existing stale test
    (the policy comment says pressure is advisory); it is not caused by this
    change and was not edited.
- Build status: no whole-game DLL build required. These are Python tooling
  changes; the next batch build uses the new worker immediately.
- Runtime or hot-reload evidence: first real snapshot-publish proof at
  2026-12-06T20:56Z. Attempt `game-dll-20261206T205432322240Z-1cd4fc`
  published generation 1081 and did **not** fail on
  `src/network/server-gamemode.cpp`, which changed after the snapshot was
  taken: `build/game/current.json` `pending_after_generation` names that path
  with the expected/actual hashes. Follow-up request
  `build-request-9d2f526235b0` ships the queued roster change. This is the
  intended Layer 2 behavior: the completed build was not discarded.
- Output files: none generated for this change.

# Measured evidence

- Before: two attempts failed on live-source drift (one peer-caused, one caused
  by this session), each discarding a completed compile.
- After: unit-level tests pass. First real snapshot-publish proof at
  2026-12-06T20:56Z: generation 1081 published while
  `src/network/server-gamemode.cpp` was queued in `pending_after_generation`
  instead of failing coherence; the follow-up build ships it.
- Timestamps: code written 2026-12-06T18:30-18:59Z.
- Tick/frame/network measurements: not applicable.

# Regression review

- Regression entry appended: no.
- Why this is or is not a confirmed regression: no confirmed regression. A
  genuinely inconsistent snapshot still fails; only live-vs-snapshot drift is
  queued.
- Related regression paths: none.

# Human acceptance

- Visual review: not applicable.
- Gameplay review: not applicable.
- Multiplayer review: not applicable.
- Still unverified: the follow-up build pickup (request
  `build-request-9d2f526235b0`) and the 240 FPS acceptance itself. The first
  mid-build-save publish is verified by generation 1081. The full
  `test_agent_coord.py` suite has one pre-existing failure unrelated to this
  change (documented above).

# Agent handoff context

- Owner: client-perf (next activation or a human).
- Focus: use `build window begin/end` around the next batch; verify
  `pending_after_generation` when a save lands; keep `perf-goal-gate.py` as the
  acceptance checker (owned by infra-evidence) instead of adding a second.
- Files to check: `devscripts/agent_coord.py` (`build_window_*`, `guard`),
  `devscripts/game_build_worker.py` (`live_source_drift`, publish metadata).
- What another agent should not redo: do not add a second build authority or a
  second acceptance gate; do not fail a build only because a live save arrived
  after the snapshot scan.
- Next exact step: declare a build window, seal one batch build, and inspect
  `build/game/current.json` for `pending_after_generation`.
- Hot-reload gap: none; the Python tooling is read at process start.

# How to reverse

- `git checkout --` the five files in the table.
- No DLL generation was produced by this change.

# Related feature record

- `docs/specs/dev-loop/agent-coordination.md`;
  `docs/specs/dev-loop/agent-build-queue.md`;
  `docs/specs/performance/performance.md`; `issue-8bfc1ca56222`.
