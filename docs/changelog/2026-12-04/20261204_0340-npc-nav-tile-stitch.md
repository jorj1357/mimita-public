# NPC navigation: stitched whole-map Recast routes, partial-route rejection, connectivity canary

- Date: 2026-12-04
- Agent: `npc-nav-tile-stitch`
- Build: game DLL generation **1019**, attempt
  `game-dll-20261204T032851426666Z-452936`, request
  `build-request-15944b12b628`, note `950465c68653` (plus `3c1908a8cbab`).
- Verification runs: **20261204_033354** (`dust2cyberiav4`, Fun Counter
  Strike) and **20261204_033731** (`mimita-pipes`, payload), both pinned to
  generation 1019 and EXE
  `7a2d3a53cbe14c16f733d627dd4732c74e097dcd23a8ea8f9c1db17b83f1635f`.

## Problem

Fun Counter Strike NPCs selected a bombsite but did not reach it, and payload
NPCs did not follow the cart up `mimita-pipes`. Baseline run
`20261204_023526` (generation 1017, `dust2cyberiav4`) showed every successful
Recast route bounded by one tile: 4,108 `npc.nav.result` records with
`success=true`, median `path_length` 8.8 m, maximum 44.6 m (one 32 m tile
diagonal). T spawn to site A returned a 10.6 m route for a 292 m goal.

## Root cause

`buildTileNavData` baked 32 m Recast tiles without a tile border: no
`cfg.borderSize`, no expanded build bounds, and `rcBuildRegions(..., 0, ...)`.
Each tile eroded walkable area at its own edge, so neighbouring tiles never
shared a polygon edge. Detour returned `DT_PARTIAL_RESULT` corridors and
`npc-navigator.cpp` adopted any `success && !points.empty()` corridor as
authoritative, so the custom planner and the climb/drop chain never ran.

## Changes

- `src/npc/recast-navigation.cpp`
  - tile bake uses `borderSize = walkableRadius + 3`, expands the build box by
    `borderSize * cs` in x/z, and passes the border to `rcBuildRegions`;
  - route queries use 1024-polygon buffers and only succeed when the last path
    polygon is the destination polygon; otherwise `partial=true`,
    `failure="partial_route"`, `success=false`;
  - bake records `tile_count`, `linked_tiles`, `connected_components`.
- `src/npc/recast-navigation.h`: `partial`, `reachedDestination`,
  `straightLineDistance`, tile diagnostics.
- `src/npc/npc-navigator.cpp`: a partial corridor is never adopted as
  authoritative.
- `src/npc/npc.cpp`: `npc.nav.result` reports `straight_distance`, `complete`,
  `partial`; new rate-limited `npc.nav.partial-route` bad event.
- `src/network/server-npcs.cpp`: `npc.navmesh.bake-success` tile/component
  counts; one-pair-per-tick `npc.navmesh.connectivity` canary from every
  tagged spawn to every bomb site and payload cart/route level.
- `docs/specs/npc-behavior/npc-behavior.md`: whole-map static navigation and
  route-completeness contract, proof events, acceptance, Decision log.
- `docs/regressions/npc-movement/`: append-only regression record and README
  Entry 12.

## Runtime evidence (generation 1019)

### FunCS `dust2cyberiav4`, run 20261204_033354

- `npc.navmesh.bake-success`: `connected_components=1`, `tile_count=138`,
  `linked_tiles=138`, `navmesh_polys=1734`, `walkable_triangles=3005`.
- `npc.navmesh.connectivity`: T spawn→site A 395.7 m path for 321.0 m straight
  (ratio 1.23, 58 polys); T spawn→B 392.2 m for 331.7 m (1.18); CT spawn→B
  245.9 m for 220.9 m (1.11). All reachable.
- `measure-events.py` persisted report
  `.dev/measurements/20261204_033354-npc-nav.md`: 1,226 `npc.nav.result`
  records, `path_length` mean 153.6 m, p50 149.2 m, p95 374.1 m, max 394.6 m;
  `straight_distance` p50 94.3 m; `polygon_count` p50 26.
- Round 1: T planted the bomb on site A (`objective.plant-start` /
  `objective.planted`), and CT NPC 100021 reached it and completed the defuse
  (`objective.defused`); CT won round 1. Round 2 also recorded a T plant.
- `npc.nav.partial-route` was 100 over ~130 s. Inspection shows these are
  chase/off-level goals (enemy reports and raised props), not the chosen-site
  route; the objective route and the startup canary were complete.

### Payload `mimita-pipes`, run 20261204_033731

- `npc.navmesh.bake-success`: `connected_components=1`, `tile_count=216`,
  `linked_tiles=216`, `navmesh_polys=3432`, `walkable_triangles=10226`.
- `npc.navmesh.connectivity` (20 pairs): attacker spawn→cart 12.7 m reachable;
  attacker spawn→route_16 317.5 m for a 103.6 m straight goal, reachable;
  defender spawn→route_16 192.9 m reachable. Every sampled route level was
  reachable, including the z≈904 route points.
- Cart advanced from z=843.1 to z=882.9 (`payload.cart-trace`,
  `advancing=true`, 3 attackers), reached checkpoint 8 of 20
  (`payload.checkpoint` route_index 8 at t=135.1).
- 251 `npc.rocket-jump` and 20 `npc.drop-step` events between t=11 and t=159;
  `npc.payload-role` assigned 111 roles.

## Limitations

- This is authoritative server-journal evidence, not human visual acceptance.
  No human player interacted with either isolated run.
- The FunCS server and client for run 20261204_033354 exited at t≈148.4 after
  the round-2 plant (PIDs 8888/7032 gone, no crash dump and no Application
  event-log entry found). The round-1 plant/defuse evidence is complete; the
  exit cause is not established and must not be attributed to this change.
- Partial corridors remain for chase/off-level goals; they are rejected and
  followed by climb/drop steps. Objective routes are verified by the startup
  connectivity canary.
- Route-length ratios for short goals can exceed 1.5 when walls force a detour;
  the spawn→site canary is 1.23.

## Proof

- `task-proof-79dd24838b16`: `npc-nav-route-completeness-fcs-v2`, proven on
  run 20261204_033354 (`npc.navmesh.connectivity.reachable=True`).
- `task-proof-7d2f68fc0ecf`: `npc-nav-route-completeness-payload-v2`, proven on
  run 20261204_033731 (`npc.navmesh.bake-success.connected_components=1`).
