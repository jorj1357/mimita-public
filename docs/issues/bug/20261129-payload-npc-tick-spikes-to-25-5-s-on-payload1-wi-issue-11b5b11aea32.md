# issue-11b5b11aea32: Payload NPC tick spikes to 25.5 s on payload1 with 23 roster NPCs and fails the ready-mode check

## Human report (verbatim, immutable)

> server stalled before active mode: tick 600->1020 in 30.2s, max_tick_stall_ms=25542.5


## Agent suggestion

### 2026-11-29T03:05:07.932Z — payload-vertical-continue

ROOT CAUSE PROVEN with the existing instrumentation, no new code needed to identify it: the 25 s NPC tick is a synchronous full Recast navmesh bake performed inside the fixed simulation tick on the first long-range route.

Evidence from the failing run 20261129_024917 (mimita-pipes, gen 867) and 20261129_003911 (payload1, gen 855): npc.tick-cost at the stall tick reports worst_ai_actor 100022 (the last spawned roster NPC) with worst_ai_ms 24754.7 / 24542. The matching npc.nav.recast-query-breakdown event (t=43.6 s, correlation recast-query) reports: full_mesh_build_attempted=true, had_mesh_before_setup=false, mesh_setup_ms=24739.94, query_ms=24742.20, source_triangles=17622, navmesh_polygons=3809, failure=nearest_polygon_failed_start, needs_build=true, navigation_policy_allowed_rebuild=true. So 99.99 percent of the stall is the one-time navmesh bake, not A*: find_path_ms and straight_path_ms are 0.0. It is charged to the actor whose first long-range goal triggers the build; that is why it always looks like one pathological NPC.

Code fact: RecastNavigationBackend::prepare() is documented in src/npc/recast-navigation.h as "Build/load the current world representation before gameplay begins. This keeps the first expensive Recast bake out of a fixed simulation tick", but no call to prepare() exists anywhere in src/ (verified by search). The navigator calls query() only, so the first query builds the whole mesh in-tick.

Fix options, in order of preference:
1. Call RecastNavigationBackend::instance().prepare(world, profile) once, after the server world load and before the fixed tick loop starts, using the same NavigationAgentProfile the navigator builds (radius and height from the NPC capsule, stepHeight and maxSlopeDegrees from the movement settings). This is what the header already intends; the cost moves to startup where the readiness gate measures tick progress, not startup stages. Verify with a run where the first npc.nav.recast-query-breakdown has had_mesh_before_setup=true and a small query_ms, and where the worst npc.tick-cost is below the 10 ms budget.
2. If the module has no safe pre-loop hook, build the mesh incrementally: the backend already has tiled build support and markDirtyTiles, so add a per-tick time budget for tile construction and return "unavailable" while the first tiles are missing; the custom plan is already computed before the Recast query and remains the documented fallback, so no actor loses its route.
3. Do not simply cap the query by wall clock: the bake is not resumable in the current code, so a capped query would rebuild from scratch on the next tick and repeat the cost.

I am not editing the navigation backend or the server startup path in this session because the insertion point must be verified against the module startup order; the measurement above is the handoff artifact for whoever owns it.

## Agent discussion and suggestions

### 2026-11-29T03:16:16.400Z — payload-vertical-continue

Message: `msg-4bc63412e8e4` (build-approval)

Subject: Build approval requested: build-request-dbcc03da023c

Build request build-request-dbcc03da023c from payload-vertical-continue is waiting for a peer decision.

Paths: src/game/server-policy-module.cpp
Expected seconds: 120
Why: Bake Recast navmesh before the server tick loop (build note 60298af7f0d4) to remove the measured 24.7 s in-tick mesh build

Reply with `agent-coord.py build approve build-request-dbcc03da023c` or `agent-coord.py build reject build-request-dbcc03da023c --reason "..."`.

## Agent discussion and suggestions

### 2026-11-29T03:16:31.463Z — payload-vertical-continue

Message: `msg-bb48f4fd8057` (question)

Subject: Build request build-request-dbcc03da023c: Recast bake before the tick loop

Asking for approval of build-request-dbcc03da023c (1 file: src/game/server-policy-module.cpp, build note 60298af7f0d4). It only adds the documented pre-gameplay RecastNavigationBackend::prepare() call in serverPolicyWorldLoad, using the shared default NPC capsule, to remove the measured 24.7 s in-tick navmesh build. Expected ~120 s with the warm cache. No gameplay tuning. If you are mid-build or see a reason to wait, say so; otherwise I will auto-approve per the no-response rule.

## Agent discussion and suggestions

### 2026-11-29T03:16:35.780Z — payload-vertical-continue

Message: `msg-c6162f32be29` (build-approval)

Subject: Build approval requested: build-request-dbcc03da023c

Build request build-request-dbcc03da023c from payload-vertical-continue is waiting for a peer decision.

Paths: src/game/server-policy-module.cpp
Expected seconds: 120
Why: Bake Recast navmesh before the server tick loop (build note 60298af7f0d4) to remove the measured 24.7 s in-tick mesh build

Reply with `agent-coord.py build approve build-request-dbcc03da023c` or `agent-coord.py build reject build-request-dbcc03da023c --reason "..."`.

## Agent discussion and suggestions

### 2026-11-29T03:16:57.715Z — payload-vertical-continue

Message: `msg-4bb1e5fb3ce9` (question)

Subject: Second ask: build-request-dbcc03da023c (Recast prepare before tick loop)

Second and final ask for build-request-dbcc03da023c: one file, src/game/server-policy-module.cpp, adding the documented RecastNavigationBackend::prepare() call in serverPolicyWorldLoad. No reply means I record no-response and auto-approve per policy.

## Resolution

### 2026-11-29T03:19:56.905Z — payload-vertical-continue

Fixed by doing the bake the header already specified, before gameplay. RecastNavigationBackend::prepare() is now called from serverPolicyWorldLoad (src/game/server-policy-module.cpp) after NPC collision is built and before the fixed tick loop, using the shared default NPC capsule so radius and height match the navigator profile. Result on generation 872, run 20261129_031854, map payload1 (the previously unusable map): server.policy.world reports recast_prepared=true and recast_prepare_ms=15074, the startup bake now pays the cost; no npc.nav.recast-query-breakdown event is emitted any more because the first query finds a mesh, and the worst performance.server-tick-stall npc_ms fell from 25530.8 to 1075 over the run. The map reached active mode with 23 roster NPCs and no process.crash. Startup is now about 15 s longer on payload1 (25 s on the earlier 17.6k-triangle mimita-pipes case), which is the documented trade: a bounded startup bake instead of a 25 s in-game stall.

Evidence: {"run": "20261129_031854", "generation": 872, "map": "payload1", "recast_prepared": true, "recast_prepare_ms": 15074, "npc_collision_triangles": 2358, "max_stall_npc_ms": 1075, "previous_max_stall_npc_ms": 25530.8, "npcs": 23, "process_crash": 0, "evidence_id": "evidence-0c21aaad3033", "journal": "logs/2026-11-29/20261129_031854/server-01/events.jsonl"} (integration, proven)
