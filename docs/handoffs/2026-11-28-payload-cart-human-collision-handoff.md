# Handoff: Payload cart human collision, mimita-pipes grounding, payload_ultra

## 1. Session and identity

- Agent: `payload-pipes-ultra` (session `session-821f9be154da`,
  work session `work-fd369ad8edd9`)
- Date: 2026-11-28, checkout `C:\mimita-v9`, branch
  `checkpoint/one-checkout-condensation-20261111`
- Prior handoff: `docs/handoffs/2026-11-28-payload-mimita-pipes-ultra-npc-handoff.md`
- Published game generation when this session started: 836. This session's
  build: **838** (`game-dll-20261128T222250668790Z-880d4b`, 31.05 s, 4 TUs,
  code hash `2071b5e1575da98460d402493ce5d1490a641c36d343ed6e716d4c34389a4438`).
- The tree is shared and dirty. `rocket-rl-bounce-settle` holds leases on
  `src/physics/physical-entity.{h,cpp}` and vehicle files; do not edit those.

## 2. Implemented and compiled in generation 838

### 2.1 Client mirror cart collision (`issue-87d8c9c7ffb1`)

- `src/network/multiplayer-physical-entities.cpp`: a replicated
  `reserved & 2` (collisionBox) mirror now gets
  `PhysicalEntityShape::Box`, including the duplicate-spawn refresh branch.
  The box collision triangles were already built; only the shape predicate
  was missing.
- `src/physics/movement/physics-collision-glb-sweep-slide.cpp`: the actor
  sweep now uses `physicalEntityRenderTransform(entity)` for
  `serverDriven` (client mirror) entities and `entity.transform` for
  authoritative bodies, so collision follows the rendered cart pose.
  Mirror triangles are transformed by that pose into a reused
  thread-local buffer because `cachedEntitySurface` bakes `entity.transform`.
- `src/physics/movement/physics-collision-glb-main.cpp`:
  `npc.collision.fall-sample` now includes `exact_aabb_count`,
  `column_count`, `below_count`, `column_min/max`, `mesh_bounds_min_z`.

### 2.2 `payload_ultra` profile

- `config/behavior-profiles.json`: added `payload_ultra`
  (`ultra_elite` tier, tdm_ultra flags plus `objective_rush: true`).
- `config/gamemodes/payload.json`: `npc_behavior_profile` = `payload_ultra`.
- `docs/specs/npc-behavior/npc-behavior.md`: section 16.1 documents the
  profile, the explicit-`false` opt-out, and activation evidence.
- `boolOr` already honors explicit `false`; no parser change was needed.

## 3. Runtime evidence produced

Run `20261128_222552` (gen 838, map mimita-pipes, mode payload, launch mode 15,
profile `tdm-validation`, client name `NPC Dev`, human actor 1 attacker):

- `profile=payload_ultra` in `npc.nav.result` / `npc.target-sense`.
- 103 `npc.payload-role` assignments: push 491, attack cover 411, contest 82,
  defend 913 samples.
- Cart pushed 0 -> 291 m with 21 `collision.arcade_entity.sweep` events, all
  `entity_id=1`, all NPC actors.
- Client mirror spawn: network_id 1, half extents [5,4.5,4.5],
  source_kind 1 (GLB).
- **Human gap:** the human crossed the cart footprint at route level
  (head ~(95.7,40.2,882.5) then (94.0,-47.8,885.6); cart (96.7,-5.0,882.7),
  AABB x 91.7-101.7, y -9.5..-0.5, z 878.2-887.2) with **zero**
  `collision.arcade_entity.sweep` for `NPC Dev` on client or server.
- The human's local capsule path is active: 391
  `collision.capsule-world.solve` events with `arcade_mode=true` and start
  positions matching the human spawn walk. The miss is inside the dynamic-box
  entity pass, not a different movement executor.
- Grounding: 2 `npc.below-map.respawned` (NPC-100019 from z 600.7,
  NPC-100005 from z 537.96, floor 606.29). Their preceding fall samples have
  `column_count=0` and `below_count=0`, i.e. genuine voids. Across 1857
  samples `exact_aabb_count == candidate_count` except one sample
  (candidate 0, exact 2). Conclusion: mimita-pipes falls are off-edge/void
  exposure, not a broadphase gather bug.

This was appended to `issue-87d8c9c7ffb1` and `issue-1d1b9c62ac08`.

## 4. Pending (blocked by a peer batch build)

A diagnostic change is **saved in the tree but not yet built**:

- `multiplayer-physical-entities.cpp`: `physical_entity.mirror_spawned` now
  logs `reserved`, `shape`, `collision_box`.
- `physics-collision-glb-sweep-slide.cpp`: for non-NPC actors, a 1 Hz
  `collision.arcade_entity.near` event names entity id, shape,
  `server_driven`, triangle count, entity pose and actor position whenever
  the swept AABB overlaps a box entity.

Build request already approved as `build-request-3018940dd982`
(2 TUs, `--paths` those two files). It is waiting because batch attempt
`game-dll-20261128T223219080465Z-6c8b5c` (revision 849cab..., started
22:32:19Z) is still compiling with per-TU queue waits of 567-658 s and one
job under resource pressure. Build friction appended to
`issue-c3ecfab72cba`.

Exact next steps when the batch clears:

```text
python devscripts/dev-loop.py --status        # confirm idle/published
python devscripts/dev-loop.py --request agent-build --build-request build-request-3018940dd982
# wait for publish (read .dev/build-timings latest json: success true)
python devscripts/dev-loop.py --start-test-run --test-profile tdm-validation \
  --test-launch-mode 15 --test-map mimita-pipes --test-game-generation <new gen>
# after run is online and cart spawned, find the cart position in
#   server-01/events.jsonl payload.cart-state, then:
python devscripts/dev-loop.py --run-id <run> --client client-01 \
  --command "teleport <x>,<y>,<z>"          # ~8 m from the cart at route level
python devscripts/dev-loop.py --run-id <run> --client client-01 \
  --command "agent.aim <cart x> <cart y> <cart z>"
python devscripts/dev-loop.py --run-id <run> --client client-01 \
  --command "agent.move 1 0 120"
# then inspect client-01/events.jsonl for collision.arcade_entity.near and
# collision.arcade_entity.sweep with actor "NPC Dev", and the
# physical_entity.mirror_spawned reserved/shape fields.
```

Interpretation:

- no `near` while the human overlaps the cart: the entity pass is skipped
  (shape / collidesWithActors / localTriangles / AABB gate).
- `near` present but no `sweep`: pose or triangle TOI is wrong
  (interpolation / half extents / velocity).
- `near` + `sweep` with actor `NPC Dev`: the client fix is proven; then check
  no penetration and no correction thrash.

Two failed run starts are explained and must not be re-reported as crashes:
`20261128_222335` (mode 33) failed readiness with
`network.join.map-required-missing` (`required_map_id=""`, snapshots 0) even
though the client was playing; `20261128_222552` (mode 15) passed. Mode 15 +
`tdm-validation` is the working recipe from run `20261128_062046`.

## 5. Remaining handoff work (not started)

1. **Human cart collision diagnostic + fix** (section 4).
2. **Header split** (fan-out 144/146 is the `npc.h` hub, not the specific
   headers). Bounded first cut: replace `#include "npc/npc.h"` in
   `src/terminal/terminal-state.h` with `class NpcSystem;`, then add the
   include to the 8 TUs that use `THE_NPC_SYSTEM` without it:
   `duel/duel-queue.cpp`, `engine/engine-tick.cpp`,
   `engine/engine-tick-state.cpp`, `engine/engine-tick-setup.cpp`,
   `mapeditor/map-editor.cpp`, `terminal/weapon-commands.cpp`,
   `terminal/weapon-bench-commands.cpp`, `terminal/duel-commands.cpp`.
   Measure with `python devscripts/dependency_graph.py --affected src/npc/npc.h`
   before/after; target <100. Put any new vertical/rocket-jump state in a lean
   new header included by `npc.cpp` / `npc-traversal.cpp` / `server-npcs.cpp`
   only, behind a forward declaration in `npc.h`, so tuning it does not fan
   out to 144 TUs.
3. **Vertical traversal / rocket jump / air strafe / down-dash / actor
   bounce** per the prior handoff sections 6-7. The nav graph already links
   stacked floors (`npc-nav-graph.h:27-42`), `ultra_elite` owns the competence
   values, and payload roles already exist (`npc-behavior-module.cpp:224`).
   Rocket jump must reuse the rocket self-damage/knockback path and needs a
   foot/behind aim intent through the shared fire path.
4. **Metrics**: `npc.life-metrics` and `payload.team-metrics` do not exist yet;
   movement counters do (`npc.cpp:3860+`). Extend `payload.cart-state`, do not
   duplicate it.
5. **Grounding decision**: off-edge/void exposure should be fixed by an NPC
   edge constraint or authored collision at the tower edges, not by re-tuning
   the gather. Coordinate with `issue-1d1b9c62ac08` before editing movement.

## 6. Coordination state left by this session

- Leases held at handoff: `src/network/multiplayer-physical-entities.cpp`,
  `src/physics/movement/physics-collision-glb-sweep-slide.cpp`,
  `src/physics/movement/physics-collision-glb-main.cpp`,
  `config/behavior-profiles.json`, `config/gamemodes/payload.json`. They expire
  about two hours after creation; commit or let them expire if the next agent
  takes over.
- No runtime is owned by this session; run `20261128_222552` was stopped.
- Do not start a second build while `game-dll-20261128T223219080465Z-6c8b5c`
  is building.
- `config/maps/mimita-pipes.json` and `src/physics/physical-entity.{h,cpp}`
  remain owned/modified by other agents; preserve them.
