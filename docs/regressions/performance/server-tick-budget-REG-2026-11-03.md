# Fixed-tick stalls from NPC containment and per-record journal flushes

Time created: 2026-11-03T19:09:00Z
Time last updated: 2026-11-05T20:10:26Z

Status: ATTEMPTED FIX (2) — fresh run confirms pre-tick build; other tick stalls and full 60 Hz review remain open

Related specification: `docs/specs/performance/performance.md`,
`docs/specs/debug-logging/debug-logging.md`
Related changelog: `docs/changelog/2026-11-05/20261105_201026-networking-tick-stall-investigation.md`

---

## Regression Occurrence 1

### Observed

Time: `2026-11-03T19:09:55Z`

Journal: `logs/2026-11-03/20261103_191001/events.jsonl`

### Expected Behavior

The authoritative server runs at a fixed 60 Hz. A fixed tick may not spend
hundreds of milliseconds on NPC containment or logging.

### Actual Behavior

- 707 `performance.server-tick-stall` events over the run.
- Server tick windows recorded `npc_avg_ms` 112–200 ms and `total_max_ms`
  587 ms.
- The diagnostic safe-point search alone averaged 17.7 ms and reached 55.3 ms.
- Every `Important` record and every checked scenario record called `fflush`
  under the cross-process journal mutex.

### Confirmed Cause

Two compounding costs were present:

1. The NPC body-collider containment path described in
   `npc-template-body-collision-REG.md`.
2. `StructuredLogger::writeEvent()`/`writeEventChecked()` flushed the journal
   on every accepted record, so per-tick diagnostics serialized on disk and on
   the shared mutex.

### Corrected Code

- Removed the NPC template body containment path.
- Removed the per-candidate `npc.final-pose.safe-point.begin/end` diagnostics.
- `StructuredLogger` now writes rows without a per-row flush and flushes at most
  once per 100 ms through `flushEvents()`, called from the existing `tick()`.
- Scenario stop paths flush the journal explicitly.

### Proof

Source and build evidence only at this time. Runtime proof must show
`performance.server-tick-window` p99 ≤ 16.6 ms, zero
`performance.server-tick-stall`, and actual Hz ≈60 over a 60-second NPC run.

---

## Regression Occurrence 2

### Observed

Time: `2026-11-04T15:10:11.819Z`

Run: `logs/2026-11-04/20261104_151006/`

### Expected Behavior

Expensive map collision preparation completes before the first fixed server
tick; fixed-tick work stays within its 16.67 ms budget.

### Actual Behavior

The surviving server journal records 28 `performance.server-tick-stall`
events over 100 ms. At tick 0, total work took 1967.379 ms and NPC work took
1924.435 ms. At `15:10:11.708Z`, `server.npc-collision-world.lazy-built`
reports `build_ms=1856`, `npc_count=1`, and `triangle_count=5463` at
`src/network/server.cpp:1021`. This directly accounts for the dominant initial
stall. The same run also has later NPC and weapon-contact stalls, which are
separate from this map-build cost and remain unresolved here.

### Reproducibility

The surviving reproduction is run `logs/2026-11-04/20261104_151006/`, using
build `2026-11-04T15:08:17.468491Z` (manifest build ID begins `83af`). The
original Nov. 3 journal named by Occurrence 1 is missing. A fresh run of
Fun Counter Strike on `dust2cyberiav4` with NPCs exercises the same collision
world owner; with the fix, it reports the world summary before gameplay and
does not emit the lazy-build event. That fresh run does not reproduce the
remaining later NPC/contact overruns.

### Confirmed Cause

The first NPC simulation tick lazily built the NPC collision world from the
loaded map. The journal's build duration and tick duration establish the
first-tick cause. This does not establish the cause of later stalls or a
server process crash.

### Incorrect Code

Before this fix, `src/network/server.cpp` entered the fixed tick with
`npcWorldCollisionReady=false` and contained this lazy build at the NPC
simulation owner (old `src/network/server.cpp:1005`):

```cpp
if (!npcWorldCollisionReady && !npcs.empty())
{
    const auto npcWorldBuildStart = std::chrono::steady_clock::now();
    buildNpcWorldCollision(npcWorld, world);
    npcWorldCollisionReady = true;
}
```

The old block also measured and logged the build duration as
`server.npc-collision-world.lazy-built`.

### Corrected Code

`runServer()` now constructs the collision world after map load and before
`netStartup()`:

```cpp
World npcWorld;
buildNpcWorldCollision(npcWorld, world);
```

Exact current call: `src/network/server.cpp:543`. Both lazy-build branches were
removed.

### Proof

Fresh verification used dev-loop run `20261105_200615`, build
`2026-11-05T20:05:47.562559Z` (SHA-256
`9a89b2f24e8f01e6306d5847a4832cbf0b191f9156d21ff527d212003fdf0183`). The
server journal recorded `npc.collision-world.summary` at `20:06:17.542Z`,
before gameplay ticks, and zero `server.npc-collision-world.lazy-built` events.
Four `performance.server-tick-stall` events over 100 ms remained in the sampled
window. The first took 291.880 ms at tick 225 (133.346 ms contact/weapon and
121.292 ms NPC work); three further stalls at ticks 2856, 2857, and 2866 took
117.859, 126.455, and 330.257 ms. These later stalls remain unresolved. This
runtime sample does not prove a full 60 Hz minute or explain a server crash.
During the same run the server used 154.7 MB working set / 140.2 MB private
bytes, clients used 553.3/847.9 MB and 534.3/574.5 MB respectively, and Windows
reported 4531 MB free of 16025 MB. Those measurements do not support memory
pressure in this run and do not rule out pressure in the historical incident or
during a build.

## Occurrence 2026-11-08 — 19-NPC Payload/FunWorld3 navigator stall

Status: CONFIRMED RUNTIME STALL, cause narrowed to the NPC navigator update.

- Scene: Payload on FunWorld3, 19 NPCs, direct `mimita-check` server process.
- `npc.slow-update` for actor 1008: `navigator_ms=7,559.7`, `path_ms=12.1`,
  total update 7,560.9 ms.
- `npc.phase-window`: 62 updates took 7,587.9 ms.
- `npc.server-phase-window`: `ai_ms=7,590.2`, `target_selection_ms=0.096`.
- `performance.server-tick-stall`: `npc_ms=7,690`, total tick 7,700 ms.

This is a new occurrence of the unresolved later-stall group, not the earlier
map-build stall. The cause is inside `NpcNavigator`; the exact sub-stage is not
yet identified. The new NPC target/attack/dash policy is not the measured cost.

Ideal fix: instrument navigator sub-stages, cache/reuse the expensive operation,
bound per-tick work to the 60 Hz budget, and re-run the same 19-NPC scene.

## Occurrence 2026-11-19 — Juggernaut 67-NPC physics and navigation overload

Status: CONFIRMED RUNTIME OVERLOAD; responsible sub-stage narrowed, fix not
validated.

- Scene: Juggernaut on `dust2cyberiav4`, one player, 67 server NPCs.
- Run: `logs/2026-11-19/20261119_012255/`, server journal under
  `server-01/events.jsonl`; runtime server PID 20664, NPC module generation 345.
- The dev-loop status launch label said `npcs=0`, but server tick/window and
  NPC phase events consistently report `npcs=67`. Use the server journal as the
  workload evidence.
- 229 `performance.server-loop-window` records were captured; 183 were below
  59.9 Hz. Median measured `actual_hz` was 45.25; worst was 0.42 Hz. There are
  sustained near-60 Hz intervals, but not a stable 60 Hz result.
- `performance.server-tick-stall` reached 2,489 ms total with 2,187 ms in the
  NPC phase. One-second tick windows reached 2,489 ms maximum total and
  2,188 ms maximum NPC phase, far beyond the 16.667 ms fixed-tick budget.
- NPC phase windows record physics totals up to 632 ms and collision totals up
  to 428 ms. Individual `npc.slow-update` samples attribute 20–82 ms to
  physics/collision. Navigation is a second, intermittent source: samples
  reached 75.8 ms in `navigator_ms`, and phase windows reached 281.5 ms in
  `navigator_ms` and 216.9 ms in path work.
- Movement is occurring: sampled `npc.movement-decision` rows report nonzero
  distances moved. However, the journal also contains repeated stuck/recovery
  episodes, so movement quality still needs review after performance work.

The measured first optimization target is the expensive movement physics /
collision work in `NpcSystem::updateOneNpc()`, followed by the measured
navigation/path spikes. Do not reduce authoritative movement, collision,
damage, or physics below 60 Hz. Bound and optimize the expensive operations so
all 67 NPCs can continue advancing each fixed tick. The current live run does
not establish the exact inner operation responsible for the physics/collision
spikes; add sub-stage attribution or inspect the called collision routines
before changing them. Revalidate the identical mode, map, roster, and journal
metrics after any fix.

## Occurrence 2026-11-19 — Juggernaut 67-NPC repeat run

Status: CONFIRMED RUNTIME OVERLOAD; fix not yet validated.

- Scene: Juggernaut on `dust2cyberiav4`, one player and 67 server NPCs.
- Run: `logs/2026-11-19/20261119_014024/`, NPC module generation 345.
- In the last 60 seconds captured, all 32 `performance.server-loop-window`
  samples were below 59.9 Hz; median was 18.674 Hz, minimum 5.972 Hz, and
  maximum 39.722 Hz.
- The worst `performance.server-tick-stall` was 1,605.535 ms total, including
  1,486.612 ms in NPC work. One `npc.slow-update` attributed 93.16 ms to
  physics/collision; another attributed 82.03 ms to navigation. A separate
  global graph plan took 363.214 ms earlier in this same run.
- Movement decisions and animation events show NPCs continued moving, but this
  does not establish that every NPC moved continuously or that movement quality
  was acceptable.

The global graph is a proven occasional navigation spike. The latest sample
also shows recurrent physics/collision outliers and expensive Recast/local
planning, so avoiding the custom graph alone cannot meet the 60 Hz target. New
rate-limited sub-stage diagnostics are awaiting a loaded module generation;
retain the exact mode/map/roster and repeat the one-minute journal measurement.

## Occurrence 2026-12-19 — Set 36 TDM projectile contact/logging burst

Status: CONFIRMED RUNTIME STALL; the projectile-contact/logging burst is
resolved in generation 1401, while sporadic NPC/snapshot/host outliers remain
and are tracked in `issue-1c71e7c4bbfa`.

- Scene: isolated visible TDM, `dust2cyberiav4`, weapon set 36, AI-controlled
  client, nine active NPCs; pinned EXE artifact
  `2026-12-19T19:36:28.782358Z` (SHA-256 `00ee343b...`). Runs
  `20261219_192543` (gen1399), `20261219_194217` (gen1400),
  `20261219_202000` (gen1401), `20261219_205716` (gen1405), and
  `20261219_210354` (gen1406); journals under `logs/2026-12-19/<run>/`.
- Gen1399 still had 28/3563 ticks over 16.667 ms; gen1400 had 41/3569
  including one 124.9 ms tick. `server.projectile.tick-cost` measured 61–70 ms
  of `explosion_ms` for two 15-pellet direct-bullet contact bursts, and the 15
  contact rows were logged 74 ms apart. The server/client `stdout` is an
  unbuffered pipe and each pellet/contact emitted duplicate `printf` lines
  (`[PROJECTILE BULLET IMPACT]`, `[PROJECTILE CLIENT EXPLODE]`,
  `[NET DAMAGE CONFIRMED]`, etc.) in addition to structured logging.
- Fix: removed per-pellet/per-hit console prints from the projectile/damage hot
  paths while retaining structured contact/damage evidence, plus bounded
  reliable retry backoff (max 8/player/tick, 1 s cap, pending ceiling 1024) and
  the resident host-log queue. Gen1401 run `20261219_202000` measured 0
  projectile tick-cost bursts, 1/3631 ticks over 16.667 ms, 0 >100 ms, aggregate
  60.015 Hz, zero reliable degraded events; gen1406 run `20261219_210354`
  measured 9/3564 ticks over 16.667 ms, 0 >100 ms, aggregate 59.918 Hz, with
  remaining >16.667 ms ticks in NPC/snapshot phases (max 47.8 ms) under
  low-memory/shared-host pressure.
- The same pass eliminated pose tick-pair mismatches (104→0) and reported arm
  oscillation (18→0) in gen1406; client median frame average fell from 5.65 ms
  (gen1399) to 4.22 ms, while 40/61 one-second client gates still exceeded
  8.334 ms max due distributed render/preemption spikes. Human visual review
  remains open; do not treat the build or aggregate rate as full 240 FPS or
  animation acceptance.
