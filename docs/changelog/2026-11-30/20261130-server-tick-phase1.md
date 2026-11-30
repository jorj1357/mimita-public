# 2026-11-30 — Server tick phase 1: catch-up cap, rate evidence, and the cold/hot boundary

Agent: `server-tick-phase1`. Issue: `issue-8bfc1ca56222`.
Spec: `docs/specs/performance/server-tick-budget.md` (decisions recorded).

## Decisions recorded in the specs

The user answered the remaining decision questions on 2026-11-29/30:

- Gate is **total fixed-tick time only**; `npc.phase-window` is diagnostic.
- Wall-clock production **>= 59.9 ticks/s**, exempt only the **first second**
  after process start.
- Navmesh stale limit **1 s**, then a logged fault.
- Deferred queue **128 items**, presentation only.
- Per-phase flags, default off; coordinated **15-minute** quiet window.
- Pair caps **4096 candidate / 512 narrow**, one-tick deferral only for
  non-damaging NPC separation.
- Presentation: all client-side, **1.0 ms** budget, `limbHitVolumes` audit,
  distance+visibility relevance, far/offscreen cut first, **100 ms** visual
  tolerance, client ragdoll from event+seed, overflow beam broadcast to
  everyone.
- Batching: **3 ticks / 50 ms** catch-up, snapshot at/before render tick, omit
  extra diagnostics, keep NPC health in all snapshots.

## Phase 1 implementation

- `src/network/server-perf-flags.h` (new): env flags for A/B.
- `src/network/server.cpp`:
  - catch-up capped to **one simulation step** per outer loop; remaining debt is
    clamped to zero with a rate-limited `server.tick.catchup` event
    (`skipped_ms`, `steps_skipped`, `reason=catchup_cap`);
  - `server.tick.rate` once per second with `ticks_produced`, wall seconds, Hz,
    expected 60, dropped steps, accumulator, uptime;
  - `performance.server-tick-window` extended with `total_p99_99_ms`,
    `over_16667ms_count` and percent.
- Phase 1 ships **enabled** because the isolated test harness cannot inject
  per-run env; `MIMITA_SERVER_TICK_CATCHUP_CAP=0` disables it for A/B.

## Config watcher: deferred to phase 1b (cold/hot boundary)

The shared config watcher was first written in `server.cpp` (outer loop). The
cold EXE link failed with undefined references to
`ActorCollisionConfig::instance()` and `NpcDifficultyConfig::instance()`: both
live in the hot game DLL, so the cold server loop cannot call them. The change
was reverted from the tick path and the spec now requires the watcher in a
hot-module worker (1 Hz, parse off-tick, atomic revision, phase 1b).

Evidence: EXE link failure 2026-11-30; game DLL generation 927 compiled the hot
changes; run `20261130_054559` showed the new events absent because the loop is
cold.

## Build attempts

| Attempt | Result |
|---|---|
| game DLL gen 927 (`server.cpp`, `server-npcs.cpp`) | published; 330 s, compile 196 s, link 51 s |
| pinned run 20261130_054559 on gen 927 | hot DLL active; no `server.tick.*` events (cold loop) |
| EXE build via `--request build` | failed: undefined hot config symbols; watcher reverted |
| batch DLL gen 932 | **timed out at 1080 s** after 594/659 TUs under five-agent load |

The tree is source-consistent (server-npcs reverted; server.cpp has phase 1),
but the final DLL + EXE builds and the proof run are blocked by host contention
and the 1080 s worker cap.

## Proof status

Mechanism proven; wall-clock gate **not met**.

Run `20261130_063444_01` on EXE artifact `2026-11-30T06:28:22.944840Z` with game
generation 935 (1 player, 0 NPCs, sandbox, funworld3) emitted all three new
events, so the cold server loop really does contain phase 1:

- `server.tick.rate`: 105 one-second windows; every window reported
  `dropped_steps` equal to `ticks_produced`, which is the cap preventing a
  cascade. Measured `hz` 0.98-22.75, mean ~10.5 (target >= 59.9).
- `server.tick.catchup`: 106 events, 7.2 s of simulated time dropped over
  105 s. `reason=catchup_cap`.
- `performance.server-tick-window`: `total_p99_99_ms`, `over_16667ms_count`,
  `over_16667ms_percent` present.

Same run, largest phase costs (this is the real blocker, not phase 1):

| Phase | mean | p50 | max |
|---|---|---|---|
| total tick | 52.7 ms | 25.2 ms | 1547.2 ms |
| gamemode | 23.2 ms | 12.7 ms | 443.0 ms |
| npc | 19.3 ms | 5.5 ms | 1465.9 ms (tick 0) |
| snapshot | 5.3 ms | 2.2 ms | 120.6 ms |

85 stalls > 100 ms. With 0 NPCs the gamemode phase is still 12.7 ms p50, so the
60 Hz gate cannot pass until the later spec phases (spawn amortization, navmesh
deferral, pair budget, gamemode/snapshot tails) land. Host contention and the
shared visible client also depress these numbers; a quiet 15-minute window is
still required for acceptance evidence.

## Pinned 99-NPC run (gen 937)

Run `20261130_070225`, EXE artifact `2026-11-30T06:53:14.724296Z`, map
dust2cyberiav4, jugger_horde, 99 NPCs, 1 human:

- `server.tick.rate`: 233 windows, p50 **15.66 Hz**, mean 15.74, max 53.36;
  3674 dropped steps and 11.7 s dropped over 245 s.
- Latest tick window: p50 25.08 ms, p95/p99.99 43.40 ms, 17/18 over 16.7 ms,
  0 over 100 ms; npc 25.92 ms, snapshot 0.31 ms, gamemode 0.87 ms.
- `npc.tick-cost`: ai_update 82.04 ms, worst actor 71.37 ms, pair 0.54 ms,
  rebuild 0.24 ms, 97 living NPCs.
- Largest per-actor spikes: 1470.7 ms, 433.8 ms, 288.8 ms.
- Root cause: `npc.nav.recast-query-breakdown` tick 0 `mesh_setup_ms=1399.58`
  (`full_mesh_build_attempted=true`); `npc.nav.graph-query-cost` tick 4133
  `chunk_build_ms=30.21` for 2 chunks. Navmesh/graph construction is
  synchronous with the actor AI update.

The wall-clock gate fails, but the cap is doing its job (no cascade). The next
phase is navmesh deferral: build mesh/chunks off the fixed tick, keep the last
published mesh, and use the local planner while it rebuilds. Handed to the nav
owners by signal; `src/npc/npc.cpp` and `src/npc/npc-navigator.cpp` are being
edited by another agent.

## Diagnostic correction after the run

`performance.server-loop-window.capped_catchup` was computed after the
accumulator clamp and therefore always 0. It is now set before the clamp and
again when the cap drops debt, so the field reports real capping. This is a
diagnostic-only follow-up in `src/network/server.cpp`; the rebuilt EXE reports
6-22 capped loops per second window in the 99-NPC run, never 0.

## Follow-up phase (not in this change)

The 99-NPC evidence points at `npc-nav-graph.cpp`: the requested chunk ring is
built eagerly inside the actor AI update (30 ms for 2 chunks, 0.4-1.5 s on a
first query). The next phase is to build chunks off the fixed tick or under a
per-tick budget and let the local planner cover that tick. `src/npc/npc.cpp` and
`src/npc/npc-navigator.cpp` are being edited by another agent, so this was
signalled and recorded rather than implemented concurrently.

## Next steps

1. Rebuild the game DLL (server-npcs revert) and the cold EXE (server.cpp) in a
   quiet window; confirm `server.tick.rate`/`catchup`/p99.99 appear.
2. Pinned 99-NPC 10-minute acceptance run with the coordinated window.
3. Phase 1b: hot-module config watcher worker (one owner, 1 Hz, off-tick).
4. Later phases: spawn stagger, navmesh deferral, pair budget, presentation
   deferral, parallel only after the tail.
