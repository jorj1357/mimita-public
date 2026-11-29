# Handoff: payload NPC stall root cause and remaining payload work

## 1. Read this first

- Previous records: `docs/handoffs/2026-11-29-payload-vertical-traversal-and-crash-handoff.md`
  (crash history and the closure update). This file continues that work.
- Checkout: `C:\mimita-v9`, branch
  `checkpoint/one-checkout-condensation-20261111`. Shared, dirty tree, many
  agents active.
- Latest published generation at handoff: **869**. A build was running
  (4 jobs, ~71% host CPU) and **five `mimita.exe` processes from other agents**
  were alive, so isolated payload runs were slow and failed readiness on speed,
  not on a crash.
- Do not start a second build while one is approved, queued, or building.

## 2. Headline result: the 25 s NPC tick is a Recast bake inside the tick

Measured, not inferred. Runs `20261129_024917` (mimita-pipes, gen 867) and
`20261129_003911` (payload1, gen 855):

- `npc.tick-cost` at the stall tick: `worst_ai_actor 100022`,
  `worst_ai_ms 24754.7` / `24542`. Actor 100022 is the last spawned roster NPC;
  it is billed because it is the first actor whose long-range goal triggers the
  build, not because it is pathological.
- `npc.nav.recast-query-breakdown`: `full_mesh_build_attempted=true`,
  `had_mesh_before_setup=false`, **`mesh_setup_ms=24739.94`**,
  `query_ms=24742.20`, `find_path_ms=0.0`, `source_triangles=17622`,
  `navmesh_polygons=3809`, `failure=nearest_polygon_failed_start`.
- `src/npc/recast-navigation.h` documents
  `RecastNavigationBackend::prepare()` as the pre-gameplay bake that keeps this
  cost out of a fixed tick, and **nothing in `src/` calls `prepare()`**. The
  navigator only calls `query()`, so the first query builds the whole mesh
  in-tick.

Fix options, in order:

1. Call `RecastNavigationBackend::instance().prepare(world, profile)` once after
   the server world load and before the fixed tick loop, with the same
   `NavigationAgentProfile` the navigator builds (`radius`/`height` from the NPC
   capsule, `stepHeight`/`maxSlopeDegrees` from the movement settings). Verify
   that the first `npc.nav.recast-query-breakdown` then reports
   `had_mesh_before_setup=true` and a small `query_ms`.
2. If there is no safe pre-loop hook in the module, build the mesh
   incrementally with a per-tick budget using the existing tiled build
   (`buildTiledNavMesh`, `markDirtyTiles`) and return "unavailable" until the
   first tiles exist. The custom plan is already computed before the Recast
   query and is the documented fallback, so no actor loses its route.
3. Do not cap the query by wall clock only: the bake is not resumable, so a
   capped query repeats the full cost on the next tick.

This is `issue-11b5b11aea32`; the measurement and options are posted there.

## 3. What is already closed (do not reopen)

- `issue-b2e5188f5c90` (payload roster NPC crash): closed/done on gen 867, run
  `20261129_025029` — 23/23 NPCs, 298 s, no crash, 0 below-map respawns,
  248 `npc.ledge-guard` events, `blocked_meters` up to 113.3 m.
- `issue-31a01cd8c970` (ledge-guard invisible): closed/done. The event now
  writes at `Important`; the change is in `src/npc/npc.cpp`.
- `issue-c89d18d3b52b` (cache layout invalidation): open, build owner. New
  evidence appended: dependency-mtime invalidation does fire now
  (`dependency newer than object: src/vehicles/vehicle-system.h`), so check
  whether the g851 `.d` files even listed `npc.h` before writing new code.

## 3b. Update 2026-11-29T03:50Z — generation 874 results (all four items)

- **Recast bake**: fixed. `serverPolicyWorldLoad` now calls
  `RecastNavigationBackend::prepare()` before the tick loop. payload1 run
  `20261129_031854`: `recast_prepared=true`, `recast_prepare_ms=15074`, worst
  in-tick `npc_ms` 1075 versus 25530 before, map reaches active mode.
  `issue-11b5b11aea32` closed.
- **Void-drop guard**: added (ledge guard rejects a drop with no landing within
  40 units). generation 874. It did **not** eliminate payload1 falls
  (46/25 s -> 45/122 s after also moving the attacker spawn onto the cart
  platform), so the remaining falls are not the exempted-drop path.
- **Below-map falls**: payload1 stays fall-prone (floating platforms, packed
  spawns, gap dashes; rockets make it worse, 73/110 s). mimita-pipes on 874
  logged 2 respawns in 177 s. Treat payload1 as a scenario map needing wider
  platforms/grounded spawns; keep mimita-pipes as the gameplay acceptance map.
- **Climb steps**: implemented in `npc-navigator.cpp` (`findClimbStep`), bounded
  by the existing plan token and only after a failed plan with a goal above
  jump+dash reach. Proven on run `20261129_034306`: 3 `npc.climb-step` events,
  rises 55-60 units against a 6.3-unit reach, steps 21 units up each time
  (844.9 -> 865.9 toward 904). Proof task `task-proof-0292c0f19435`.
- **Rocket jump**: exercised and proven. With a temporary rocket-launcher-only
  weapon set (payload `weapon_set_id` 3, reverted to 29 afterwards), payload1
  run `20261129_034642` logged `npc.rocket-jump` for actor 100010 at
  tick 3124 with `hp=100`, `weapon=rocket_launcher`. Proof task
  `task-proof-bd2e7c790114`.
- **Actor bounce**: implemented and proven. The navigator takes the
  `NpcSystem` (`update(..., const NpcSystem* system)`); when no world surface is
  reachable it targets a living same-team actor head above a standing jump, and
  the flat-top actor support carries the actor. Generation 880, run
  `20261129_044533` (payload1): 3 `npc.climb-step` events with
  `actor_bounce=true`, rises 262-295 toward z 1437-1442 goals
  (`task-proof-e2ae2347d76c`).

## 4. Remaining work, in order
1. **Recast bake placement** (section 2). This is the only thing blocking
   reliable `payload1` and `mimita-pipes` acceptance runs on a loaded machine.
2. **Below-map falls** (`issue-1d1b9c62ac08`): gen 855 had 7 falls in 460 s;
   gen 867 had 0 in 298 s. A longer or repeated sample is still needed. One
   fall trajectory is documented in the issue: NPC 100011 descended about 283
   world units in 3.7 s after spawn, past a `npc.root.pushout` at z=848, with the
   authored defender spawn about 55 units above that floor. Check capsule-sweep
   tunnelling and whether the spawn should be grounded.
3. **`npc.rocket-jump`** is still unexercised (0 occurrences in every run).
   Prerequisites: a rise greater than jump + 2.5 m dash reach, a rocket-family
   weapon with ammo, at least 45 HP, cooldown ready. Needs a purpose-built
   tall-rise scenario with a rocket loadout; nothing in the payload roster
   currently produces it.
4. **Vertical planner extension**: goal-directed intermediate climb targets and
   actor bounce are still not implemented. Do not start before item 1, because
   it adds per-tick cost to the same NPC simulation.

## 5. Practical notes for the next agent

- Isolated payload runs fail readiness for three different reasons today:
  a 25 s Recast bake, ordinary host contention with several agents' runtimes
  (server ticking at ~3 Hz), and the known client join defect. Before blaming a
  change, check `run.json`, the **server** journal, and `npc.tick-cost`.
- `npc.tick-cost` already names `worst_ai_actor`/`worst_ai_ms`; use it first.
- `npc.ledge-guard` is `Important` now and rate-limited to 1/s per process.
- `npc.movement-metric` remains gated to `fun_cs_rush*`; payload evidence must
  not rely on it.
- Preserve the quarantined object caches
  (`build/game/objects/b10e3a31b3ae8637.bak-*`) and
  `.dev/measurements/20261129_*.json`.
- Stop your own test runs with `--stop-test-run <run>`; do not kill other
  agents' `mimita.exe` processes.
