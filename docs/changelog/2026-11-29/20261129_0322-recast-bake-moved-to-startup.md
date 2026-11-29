# Recast bake moved out of the fixed tick: payload1 reaches active mode

# Task

- Task ID: work-<current coordination session>
- Session ID: session-24ffa586252b
- Owner: payload-vertical-continue
- Focus: remove the 25 s payload NPC tick (issue-11b5b11aea32)
- Summary: added the missing pre-gameplay Recast `prepare()` call in
  `serverPolicyWorldLoad`, proved the bake moved to startup, proved payload1 now
  reaches active mode with no NPC tick spike, and closed the issue. Recorded a
  new below-map signature on payload1.
- Status: STALL_FIXED_AND_PROVEN
- Date, time, timezone: 2026-11-29T03:22Z

# Pre-existing changes

- Shared dirty checkout owned by many agents. This session edited only
  `src/game/server-policy-module.cpp` (the pre-gameplay bake) and the earlier
  ledge-guard line in `src/npc/npc.cpp` (previous session).
- Files created: this changelog. Coordination: build note 60298af7f0d4, request
  build-request-dbcc03da023c, evidence-0c21aaad3033.

# Exact implementation changes

## File: `src/game/server-policy-module.cpp`

- Function: `serverPolicyWorldLoad`.
- Old content: after `buildNpcWorldCollision(npcWorld, world)` the function went
  straight to publishing the world result. `RecastNavigationBackend::prepare()`
  had no caller anywhere in `src/`, so the first long-range NPC query built the
  whole navmesh inside the fixed tick (measured `mesh_setup_ms` 24739.94).
- New content: a guarded block constructs the default `Npc` capsule, builds the
  same `NavigationAgentProfile` the navigator builds (radius, height from the
  capsule; step 0.25; slope from `NpcNavigation::kWalkableSlopeDot`) and calls
  `RecastNavigationBackend::instance().prepare(npcWorld, profile)` once, before
  the tick loop. Two fields `recast_prepare_ms` and `recast_prepared` were added
  to the existing `server.policy.world` event.
- Reason: the header already documents `prepare()` as the pre-gameplay bake; the
  only defect was that nothing called it.

# Specification alignment

- AGENTS.md gates 0/0b/6: build request auto-approved after two documented asks
  with no response, build note queued before the save, single build at a time,
  runtime proof recorded separately from build evidence.
- No gameplay tuning changed; navigation quality is unchanged (same capsule and
  slope default), only where the bake executes.

# Validation

- Build: generation 872, snapshot `223df6` contains the change.
- Pinned run `20261129_031854`: gen 872, `payload1`, payload, `tdm-validation`,
  23 roster NPCs.
  - `server.policy.world`: `recast_prepared=true`, `recast_prepare_ms=15074`.
  - No `npc.nav.recast-query-breakdown` in-tick event at all (previously
    `mesh_setup_ms` 24739.94).
  - Worst `performance.server-tick-stall` `npc_ms` **1075** versus **25530.8**
    before; no `npc.tick-cost` above 200 ms.
  - Reached active mode for the first time on this map; 23 NPCs, no
    `process.crash`.
  - `npc.below-map.respawned` 46 in ~25 s with origins only ~4 units below
    `map_floor_z` 1113.4 — a different signature from the mimita-pipes 245-unit
    falls, posted to `issue-1d1b9c62ac08`.
- Proof: `evidence-0c21aaad3033`; `issue-11b5b11aea32` closed/done.

# Issues

- `issue-11b5b11aea32`: closed/done.
- `issue-1d1b9c62ac08`: new payload1 floor-threshold signature posted.
- `issue-c89d18d3b52b`: open, build owner.

# Next steps

1. Resolve the payload1 below-map threshold mismatch (likely a floor/tolerance
   problem, not a fall) so the payload acceptance map has zero false respawns.
2. Assess the mimita-pipes 245-unit fall separately (capsule tunnelling vs
   defender spawn 55 units above floor).
3. Exercise `npc.rocket-jump` with a tall-rise scenario and a rocket loadout.
4. Then extend the vertical planner with goal-directed climb targets and actor
   bounce.
