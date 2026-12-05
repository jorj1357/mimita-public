# Recast tiled navmesh tiles were never stitched

- Recorded: 2026-12-04T03:27:50Z
- Status: FIXED; RUNTIME PROOF PASSED ON GENERATION 1019
- Runtime proof: runs `20261204_033354` (FunCS dust2) and `20261204_033731`
  (payload mimita-pipes), game DLL generation 1019.
- Related issues: [issue-b18e63894585](../../issues/bug/20261121-elite-npc-objective-navigation-regresses-into-co-issue-b18e63894585.md),
  [issue-04bce0df0d33](../../issues/bug/20261122-fun-counter-strike-npcs-get-stuck-instead-of-rea-issue-04bce0df0d33.md),
  [issue-cb16e118f63c](../../issues/bug/20261122-fun-counter-strike-npcs-get-stuck-instead-of-rea-issue-cb16e118f63c.md)
- Related handoff: [payload recast bake](../../handoffs/2026-11-29-payload-recast-bake-and-remaining-work-handoff.md)
- Spec: `docs/specs/npc-behavior/npc-behavior.md` — Whole-map static
  navigation and route completeness (2026-12-04)

## Report

The user reported that Fun Counter-Strike NPCs do not rush to the bombsite,
and that payload NPCs do not go up to the cart on mimita-pipes.

## Evidence

Live authoritative run `20261204_023526`, game DLL generation 1017, map
`dust2cyberiav4`, mode `funcounterstrike`, journal
`logs/2026-12-04/20261204_023526/server-01/events.jsonl`.

- Objective selection was correct: `team.site-choice` chose site B, T actors
  held `goal=MoveToObjective`, `objective_known=true`,
  `objective_priority=true`, and `npc.rush` reported the chosen site.
- Every successful Recast route was tile-local. Across 4,108 `npc.nav.result`
  records with `success=true`: median `path_length` 8.8 m, maximum 44.6 m.
  One 32 m tile's diagonal is 32*sqrt(2) = 45.25 m.
- T spawn to site A is a 292 m straight goal but returned `success=true`,
  `polygon_count=2`, `path_length=10.6 m`. CT spawn to an objective returned
  33.9 m for a 269 m goal.
- T actors held at x approximately -705 for 120 s with
  `path_state=following_route`, `path_nodes_remaining=1`, and replanned
  `finished` into the same stub. The run also logged 436 `npc.stuck-episode`,
  190 `npc.movement-progress-failed`, and 19 `npc.root.respawned`.
- The prewarm did bake and adopt a mesh (`npc.navmesh.bake-success`,
  `navmesh_polys=1914`); this was a disconnected bake, not a missing bake.

## Cause

`buildTileNavData` in `src/npc/recast-navigation.cpp` did not apply Recast's
tiled-build border: no `cfg.borderSize`, no expansion of the per-tile build
bounds, and `rcBuildRegions(..., 0, ...)`. Each 32 m tile therefore eroded
walkable area at its own edge, so neighbouring tiles never shared a polygon
edge. Detour returned `DT_PARTIAL_RESULT` corridors and
`src/npc/npc-navigator.cpp` accepted any `success && !points.empty()` corridor
as authoritative, so the custom planner and the climb/drop chain never ran.

This also explains the mimita-pipes payload report: the cart route climbs from
z 843 to 904. A whole-map route was never available, and the vertical
climb-step chain only starts from a plan failure that the silently accepted
partial corridor hid.

## Fix

1. `buildTileNavData` uses `borderSize = walkableRadius + 3`, expands the tile
   build box by `borderSize * cs` in x/z, and passes the border to
   `rcBuildRegions`. Contour building strips the pad in this Recast version.
2. `RecastNavigationBackend::query` only reports success when the last path
   polygon is the destination polygon. Otherwise it sets `partial=true`,
   `failure="partial_route"`, and `success=false`.
3. `npc-navigator.cpp` only adopts a Recast corridor when
   `success && !partial`.
4. Diagnostics: `npc.nav.partial-route`, `npc.navmesh.bake-success` tile and
   component counts, and `npc.navmesh.connectivity` at map start.

## Regression lesson

A navigation planner can return "success" and still be useless. Every route
consumer must verify that the route reaches the requested goal polygon, not
only that a corridor exists. A tiled Recast bake is invalid without a tile
border; report tile and component counts so a disconnected bake is visible.

## Proof result

Generation 1019, runs `20261204_033354` (FunCS `dust2cyberiav4`) and
`20261204_033731` (payload `mimita-pipes`).

- `npc.navmesh.bake-success`: `connected_components=1`; 138/138 linked tiles on
  dust2, 216/216 on mimita-pipes.
- dust2 T spawn→site A: 395.7 m route for a 321.0 m straight goal (ratio 1.23,
  58 polys), `reachable=true`. All sampled routes complete; median
  `path_length` 149.2 m (was 8.8 m), max 394.6 m (was 44.6 m).
- dust2 round 1: T planted on site A and an NPC CT completed the defuse.
- mimita-pipes: cart advanced from z=843.1 to z=882.9 and reached checkpoint 8
  of 20; 251 `npc.rocket-jump` and 20 `npc.drop-step` events; attacker
  spawn→route_16 (z≈904) reachable.
- Limit: the FunCS server exited at t≈148.4 after the round-2 plant with no
  dump or event-log entry; the round-1 evidence is complete, the exit cause is
  unresolved and not attributed to this change.

