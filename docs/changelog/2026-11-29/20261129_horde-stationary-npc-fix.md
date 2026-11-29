# 2026-11-29 — Juggernaut Horde stationary NPCs: route production and progress guarantee

Issue: `issue-73dd62d8fcae` (Juggernaut Horde NPCs sitting still / spawn volley / jitter
report). Agent: `horde-npc-stationary-fix`. User requirement: every alive active NPC must
keep progressing toward its goal and engage valid targets; never keep performance by
freezing movement; 100 NPC workload.

## Baseline evidence (no code change)

Live Horde run `20261129_170954_01` (map `dust2cyberiav4`, 67 roster NPCs, generation 884,
0 human players): 7 of 8 important-sampled fighters had 129/129 zero-movement
`npc.movement-decision` samples, one for 65 s; 656 `npc.nav.compare` all
`nearest_polygon_failed_both`; 997 `npc.nav-plan-failed` with `path_nodes=0`; 157
`npc.nav.budget-exhausted`; 15 620 `collision.speed_collapse` records in about 10 minutes.

## First cause

1. `buildTiledNavMesh` indexed Detour tiles on the vertical recast axis. Detour addresses
   tiles in the horizontal (x,z) plane, so every tile landed in grid row `y=0` and
   `findNearestPoly` failed for every query. Recast could never return an authoritative
   route, and the 12.5 m local planner cannot bridge a 100-200 m goal.
2. Route planning was capped at four plans per second for the whole process, so a 67-100
   NPC roster could not all receive routes.
3. When no route existed, or the ledge guard rejected every probe direction, the navigator
   returned a zero heading. Zero input also disables `NpcNavigation::isStuck`, so the
   recovery path never ran and the authoritative capsule stayed still indefinitely.
4. Every NPC acquired its first target on the same tick and self-launched a rocket through
   the shared traversal owner, producing a synchronized spawn volley.

## Changes

- `src/npc/recast-navigation.cpp`: tile rows now use the recast z (horizontal) extent and
  the vertical slab spans the full recast y range; triangle filtering, dirty-tile marking
  and the full-vertical tile slab follow the same mapping. Tiled bakes now count and
  report `walkable_triangles` (previously always 0).
- `src/npc/npc-navigator.cpp`: planning budget is a measured per-fixed-tick cost
  (6 ms/tick, 1 ms reserved per attempt, actual cost charged) instead of a global
  four-plans-per-second count. A live actor with a goal and no route now gets a bounded
  advance direction from the existing open-direction scorer, then the shared unstuck
  chooser, with a 1 Hz `npc.nav.no-route-progress` record. The route follower skips
  horizontally reached waypoints whose rise exceeds jump-plus-dash reach instead of
  returning a zero heading under a stacked-floor node.
- `src/npc/npc.cpp`: the ledge guard does not guard an ascending route and never returns a
  zero heading when no adjacent floor exists (it starts a 0.5 s local correction instead).
  `npc.movement-decision` now carries `nav_valid`, `nav_has_path`, `nav_blocked`,
  `nav_plan_failed`, `nav_dir`, `nav_destination`, `nav_height_delta`, `nav_goal_kind`,
  `sense_has_target` (one sampled record per second, unchanged rate). First-shot reaction
  delay gains a deterministic per-actor 0-0.45 s spread; navigation rocket-jump launches
  are spread over about 0.35 s with a deterministic per-actor tick gate.
- `src/physics/movement/physics-collision-glb-sweep-slide.cpp`: `collision.speed_collapse`
  requires real horizontal motion, so standing or falling actors no longer emit it.
- `config/gamemodes/jugger_horde.json` and `docs/specs/gamemodes/juggernaut-horde.md`:
  Fighters capacity 96, `npc_spawn.max_count` 100 (96 fighters + 4 juggernauts).
- `src/rpg/rpg-profile-store.cpp` (another agent's untracked file): one C++20
  `unordered_map::contains` replaced with a C++17 `find/end` test to restore the shared
  build; the owner was messaged with the exact line.

## Builds

| generation | change | seconds | result |
| --- | --- | --- | --- |
| 886 | navmesh tile axis, plan budget, no-route fallback, speed-collapse, capacity | 24.3 | published |
| 887 | follower skips unreachable-rise waypoints, nav diagnostics | 26.0 | published |
| 890 | ledge guard: no zero heading, no guarding ascents | 30.0 | published |
| 893 | reaction spread + rocket-jump launch spread | 20.3 | published |

Requests: `build-request-de2eb04caf98`, `-31f5821290f8`, `-d2a816ffd93c`/`-4d6a123a239d`,
`-9e99fded9942`. Postmortems: 24-30 s, link 1.9-3.6 s, peak host CPU 76-99 %, minimum free
RAM 746-1720 MB from concurrent jobs; no cache invalidation. Two attempts were refused by
the host resource gate and one by the revision gate; the ledger is in the issue discussion.

## Runtime proof

Pinned isolated run `20261129_190101`, generation 893, map `dust2cyberiav4`, mode
`jugger_horde`, 99 roster NPCs (96 fighters + 4 juggernauts, one fighter slot joined by an
agent client), 0 human players. Journal:
`logs/2026-11-29/20261129_190101/server-01/events.jsonl`.

- Navmesh bake adopted: `walkable_triangles=2835`, `navmesh_polys=1914` (baseline 0).
- 4 771 `npc.nav.result` with `backend_authoritative=recast_detour`; 23
  `npc.nav-plan-failed`; 1 `npc.nav.no-route-progress`.
- 13 sampled actors, 944 one-second movement samples: 27 zero-movement samples (2.9 %),
  longest zero streak 2 s; every zero sample has `nav_valid=true`, `nav_has_path=true`
  and a non-zero `nav_dir`. Baseline was 7/8 sampled actors at 129/129 zero and 65 s.
- Roster resolved t=6.14 s, first NPC movement t=3.3 s: no minutes-long startup delay.
- No synchronized volley: maximum `npc.projectile-created` on one tick is 4 (baseline 95
  distinct NPCs on tick 740); 86 distinct shooters with first launches spread 11.6-129.9 s.
- 358 roster projectiles, 11 `kill.reward` events: combat continues.

Performance on the same run (99 NPCs, 1 client): `performance.server-tick-window` npc_avg
mean 30.47 ms (p50 24.39, p95 71.20, max 259.3); 80/5600 fixed-tick samples over 100 ms
(1.43 %), largest 748 ms at the roster spawn burst; server working set 348 MB, CPU about
one saturated core; client `performance.fps` median 24.7 with top scope
`Rendering::Actors::NetworkEntities` 25.1 ms incl / 19.9 ms self. Not 60 Hz / 240 FPS;
appended to `issue-8bfc1ca56222` as the current baseline for the remote-actor perf owner.

## Limits

Runtime proof is authoritative-server plus journal state. No human player joined that run,
so rendered-body jitter and smoothness were not human-accepted, and the workload is 99 NPCs
plus one agent client rather than 100 NPCs plus multiple humans. Recast routes that return
`DT_PARTIAL_RESULT` are accepted as authoritative; actors advance along the partial
corridor and replan when it ends.
