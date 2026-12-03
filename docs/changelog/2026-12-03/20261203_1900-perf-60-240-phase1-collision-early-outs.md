# 2026-12-03 19:00 — perf-60-240: Phase 1 collision early-outs (built, measured, contended host)

Agent: `perf-60-240`. Issue: `issue-8bfc1ca56222`.
Lane: server 60 Hz (Phase 1) and client 240 FPS (Phase 2). Phase 2 not started.

## What changed

`src/physics/movement/physics-collision-glb-main.cpp`,
`src/physics/movement/physics-collision-glb-safety.cpp/.h` (built as DLL
generation 985, hot-reloaded into the live pair):

1. **Skip the duplicate emergency stuck check.** When the phase-3
   depenetration pass ends with zero contacts at the same root position, no
   candidate triangle penetrates the root capsule by more than `SURFACE_SLOP`
   (0.01 m). `STUCK_THRESHOLD` is 0.05 m, so the stuck test cannot fire; the
   old code re-ran a full candidate gather + contact scan that could only
   return an empty set and reset `stuckFrames`. That duplicate is now skipped.
2. **Stop rebuilding the full model skeleton twice more.** `updateModelWorldTransforms()`
   walks every pose node (parent chains up to 64 deep) and every body part. The
   phase-3 call already did this at the current root; floor recovery and the
   stuck check now skip their rebuild when the root position is bit-identical
   (the root only changes when a collision stage adds a correction).
3. **No allocation per actor per tick** for the body-sample count; a reused
   thread-local scratch buffer replaces the value-returning overload.
4. **Bounded proof event** `collision.early-out-window` (1 Hz, one row per
   process): solve counts, skipped stages, and per-second substage cost.

No substep cap, no contact dropped, no collision fidelity cut. The skipped work
is provably equivalent on the skipped path.

## Evidence (build DLL gen 985, run `20261203_181925`, map `dust2cyberiav4`, horde, 99 NPCs)

Same journal, before/after the hot reload; host contended (two checkout pairs,
~600 MB free RAM), so these are relative, not gate, numbers.

| Metric | before (gen 983) | after (gen 985) |
|---|---:|---:|
| collision per actor-update p50 | 95.2 µs | 88.8 µs (−6.8 %) |
| collision ms/s p50 | 164.1 | 166.3 |
| server tick `total_avg_ms` p50 | 57.2 | 48.6 |
| `npc_avg_ms` p50 | 54.5 | 45.8 |

Skip rate after the change (one `collision.early-out-window` row):
`solves 4509/s, depenetration_clean 4461 (99.0 %), stuck_check_skipped 4450
(98.7 %), floor_transform_rebuild_skipped 4455`.

Substage outliers (`npc.collision.substage-sample`) show **sweep_slide owns the
collision cost** (10.13-13.58 ms of a 10.27-13.85 ms solve); depenetration,
floor recovery and the emergency check are ~0.01 ms. So the next >=20 % cut must
come from `doGLBSweepSlide` / `gatherGLBTriangles`, not from the stages removed
here. That is why this change lands at ~7 % on collision.

Verdict: kept. It is a strict work reduction, no regression, and it removes an
allocation from a hot loop; it does not meet the 20 % bar on its own.

## Second change set (in tree, NOT built)

A build (`build-request-7bc153e2130f`, gen 986 attempt
`game-dll-20261203T183444091090Z-ffecfc`) timed out at the worker stage after
1082 s with `compiled=0`; the source changes are still in the working tree:

- the 1 Hz `collision.early-out-window` substage sums above (sweep/depen/floor/
  emergency ms + per-solve µs), so the next cut has direct attribution;
- `src/npc/npc-nav-graph.cpp`: enforce the 6 ms A* budget every 64 expansions
  instead of 512 (512 unchecked expansions produced the measured 10-16 ms
  overshoot), and inside ring node flattening + both nearest-node scans (those
  ran unbounded before the first clock check).

Friction recorded in `issue-896af62a1aec` (worker timeout under four live
checkout game processes, `policy=below_normal`).

## Phase 1 step 1 (EXE attribution) — blocked on a human

`src/network/server.cpp` already carries `players_ms`/`ice_ms`/`other_ms`
(commit `1ab088e5`) but the running EXE `2026-12-02T11:50:21.385428Z` predates
that commit, so the ~7.7 ms non-NPC share is still unattributed. An EXE build
needs a human seal (`--request build`); an agent cannot seal it.
`build-request-c5e9f9b72fc7` was auto-approved and then released so the build
slot could carry DLL work.

## Not done / next

Phase 2 (client 240 FPS) not started: no base-frame or draw-path work, so the
per-frame allocation and remote-actor batching targets are untouched. See
`docs/handoffs/2026-12-03-perf-60-240-phase1-handoff.md`.

## Spec/doc TODOs noticed

- `docs/specs/performance/server-tick-budget.md` line ~90 "Current state (facts)"
  still quotes generation 893 / 99 NPCs; it should be re-stamped with the 2026-12-03
  generation-985 numbers when a quiet-host run exists.
