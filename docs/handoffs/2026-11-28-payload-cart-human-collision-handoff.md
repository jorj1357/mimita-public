# Handoff: Payload cart human collision, mimita-pipes grounding, payload_ultra

## 0. Resolution addendum (2026-11-28T23:0xZ)

The player-vs-cart bug is **proven fixed** on generation 843.

- Root cause chain: (1) the map had no spawnpoint entities, so payload fell
  back to a generic spawn ~90 m from the cart; (2) the client mirror never set
  `shape = Box`; (3) the sweep used the raw `entity.transform` instead of the
  interpolated mirror pose.
- `config/maps/mimita-pipes.json` now authors `payload_attacker_spawn` at
  (26.0, -0.833, 843.101) and `payload_defender_spawn` at (-120, 215, 904).
- Run `20261128_225951`, gen 843, DLL `build/game/generation-843/game-g843.dll`
  sha `a3c125329ac0ff88c1d5fc8457b9bd96ec7f807cb53facc2bf4e5c878f917bb1`:
  4 `collision.arcade_entity.near` for actor `NPC Dev` (shape 1 = Box,
  12 triangles, server-driven) and 2 `collision.arcade_entity.sweep` for
  `NPC Dev` vs entity 1 (contact points (37.33,-0.71,843.13) and
  (61.44,1.67,844.88), surface velocity [29.96, 0, 1.52]). Capsule solve
  finals sit ~0.8-0.9 m outside the cart face; hot-corrections stay
  <= 0.021 m with max penetration <= 0.00094 m.
- Proof record id 43 result=`proven` (`collision.arcade_entity.sweep`).
  Task `payload-cart-arcade-contact` is still owned by
  `payload-arcade-collision-fix` for acceptance/close.
- Caveat: the cart was being pushed at ~30 m/s by six attackers, so the
  high-speed near samples show transient overlap during the carry. A
  stationary-cart walk and a human visual review remain.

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

## 7. Continuation session 2 (2026-11-28T23:0x-23:2xZ)

### 7.1 Cart proof (done)

See section 0. Run `20261128_225951` (gen 843) proves player contact;
proof record id 43; map spawnpoints added; handoff section 0 has the numbers.

### 7.2 Build unblock (done)

`game-dll-20261128T230120256805Z-6b699a` failed at
`packet_registry_codegen.py --check` (stale ledger after a peer packet change).
Ran the canonical `python devscripts/packet_registry_codegen.py`
(packets=80, regenerated `src/host/generated/packet-registry-v1.h` and
`config/hot-reload/packet-ledger.json`); `--check` passes. Peer
`rocket-rl-bounce-settle` was messaged. Build 845 then passed codegen.

### 7.3 Header split (implemented, build 845 validating)

- `src/terminal/terminal-state.h`: `#include "npc/npc.h"` replaced with
  `class NpcSystem;`. The header only holds `NpcSystem*` and is the hub that
  made `npc.h` fan out to 144 sources.
- 24 TUs that use `Npc`/`NpcSystem`/`THE_NPC_SYSTEM` now include
  `npc/npc.h` directly (list in build note `ce47bcd7d8df`):
  melee-client, duel-queue, player-ai, killfeed, devtools/terminal,
  physics-mini, terminal/weapon-commands, weapon-bench-commands,
  map-editor, actor-commands, confirmed-damage-presentation, crate-commands,
  community-match-client, network-commands, duel-commands,
  map-entity-commands, multiplayer-shots/interpolation/projectiles/tick,
  render-player, engine-tick, engine-tick-state, engine-tick-setup.
- Build `game-dll-20261128T231057272362Z-0ccacd` (gen 845, revision
  8bcc89e2...) started 23:10:57 with 9 jobs, then fell to 1 job with
  6.5-minute queue waits; only ~20 TUs done by 23:18. It includes the split.
  If it fails, check the failure TU for a missing `Npc` include and add it.
- After it publishes:
  `python devscripts/dependency_graph.py --affected src/npc/npc.h`
  should drop below 100 (was 144). Record the number in
  `issue-196c3045b4cb` and in the next build note.

### 7.4 Metrics (partial)

`src/npc/npc.cpp` `npc.movement-metric` (1 Hz, current life) already carries
average speed, distances, net displacement, dwell/stationary, air, wall,
dash/bhop, jump, freeze counts. Added `life_path_efficiency`
(net planar displacement / planar path length). Still missing from the
handoff's list: `time_to_first_contact`, kills/deaths, damage dealt/taken
(combat owners, not movement) and a `payload.team-metrics` event.
Do not duplicate `npc.movement-metric`; extend it or add a per-life summary
only if a consumer needs one.

### 7.5 Build-state warnings

- `game-dll-...0ccacd` (845) was still building at handoff (~20 TUs done).
  Do not start a second request while it is building.
- My leases were released at handoff; the edits are saved in the tree.
- The dev-loop's build slot is held by peer requests; the coordinator
  `active_build` can say "building" while the dev-loop is failed. Check both
  `dev-loop --status` and `build list` before assuming idle.

## 8. Continuation session 3 (2026-11-28T23:3x-23:4xZ)

### 8.1 Header split measured

Build 845 (attempt `...0ccacd`) compiled the split successfully (90 TUs).
Measured after it:
- `npc.h`: **144 -> 104** affected sources
- `npc-behavior.h`: **146 -> 106**
- `terminal-state.h`: unchanged at 92

The remaining 104 is 90 direct `.cpp` includers plus transitive headers. All
NPC `.cpp` files already include `npc.h` directly, so `npc-internal.h` is not a
lever. The issue's `<50` target needs the deeper `npc.h` split (core state
header plus per-actor state behind opaque pointers). Recorded in
`issue-196c3045b4cb`.

### 8.2 Implemented and published in generation 848

Build `game-dll-20261128T232727565887Z-a91980`, 109 TUs, success.

- **`payload.team-metrics`** (`src/gamemode/payload-runtime.{h,cpp}` and
  `src/network/server-gamemode.cpp`): per-round accumulators for attacker,
  defender, and contested box seconds, blocked seconds and blocked meters
  (the push-rule advance the defense denied), max attackers/defenders. Emitted
  every 10 s and once as `final=true` at cart finish/overtime expiry.
  `payload.cart-state` now also carries `pushed_meters`, `blocked_meters`,
  `blocked_seconds`.
- **`npc.movement-metric`**: added `life_path_efficiency`
  (net planar displacement / planar path length). The existing 1 Hz event
  already had speed, distance, dwell, wall, air, dash/bhop counts; do not
  duplicate it.
- **NPC ledge guard** (`npc.cpp`, after the navigator update): when a grounded
  actor's steering direction points at an exposed edge (no floor within 2 m
  under a speed-scaled 1.2-4.0 m probe), it tries +/-35/70/110 degree
  alternatives and otherwise holds. Intended drops (height delta below -1.5)
  and gap traversals are exempt. Bounded `npc.ledge-guard` event (1 Hz).
- **Rocket jump** (`npc.h`, `npc-combat.{h,cpp}`, `npc-traversal.{h,cpp}`,
  `npc.cpp`): new `TraversalType::RocketJump` selected only when the rise
  exceeds jump + 2.5 m dash reach and the actor has a rocket-family weapon with
  ammo, >= 45 HP, and an off-cooldown self-launch. `NpcCombat::trySelfLaunch`
  aims below/behind the feet, decrements ammo, sets the shared shot fields, and
  lets the normal server projectile + explosion apply self-damage and
  knockback. 3 s cooldown, bounded `npc.rocket-jump` event.
- **Down-dash chain**: a completed down-dash converts into a forward dash on
  landing while the shared dash is available.

Runtime verification pending: pinned mimita-pipes run on 848 must show
`payload.team-metrics`, `npc.ledge-guard` on exposed edges, and no increase in
`npc.below-map.respawned`; `npc.rocket-jump` only where a tall rise needs it.

### 8.3 Still open

- Actor bounce (rocket under an actor) was not implemented; the self-launch
  can still knock nearby actors as a side effect of the shared explosion.
- Full goal-directed vertical planner (choosing intermediate climb targets when
  no nav route exists) is not implemented; rocket jump currently triggers from
  an existing nav waypoint height delta.
- Grounding edge fix is a movement constraint, not authored collision; the
  already-classified off-edge voids on mimita-pipes remain possible with
  external pushes (cart/explosion).

## 9. Continuation session 4 (2026-11-28T23:4x-2026-11-29T00:0xZ)

### 9.1 Delivered

- `payload.team-metrics` (10 s + final) with pushed/blocked meters, box
  occupancy, max attackers/defenders; `payload.cart-state` extended.
- `npc.movement-metric` gained `life_path_efficiency`.
- NPC ledge guard (speed-scaled probe, +/-35/70/110 alternatives, bounded
  `npc.ledge-guard` event; intended drops/gaps exempt).
- `TraversalType::RocketJump` + `NpcCombat::trySelfLaunch` (shared rocket
  projectile/explosion/self-damage/knockback, 3 s cooldown, >=45 HP, ammo and
  rocket-family weapon required, bounded `npc.rocket-jump`).
- Down-dash chain into a forward dash on landing.
- All compiled in generation 848 (build `a91980`, 109 TUs, success).

### 9.2 Payload runtime crash (blocker, under investigation)

Payload maps with roster NPCs crash on 848/849/851 at the first active NPC
tick. Symbolized with `addr2line` (DLL image base 0x180000000):

- g848 `+0x7dfbd2` -> `adoptNewServerNpcs` server-npcs.cpp:795, iterator
  increment over `npcSystem.all()`.
- After the defensive lookup fix (find one Npc by id, no iterator held across
  finalizeServerNpcSpawn) the crash moved to g851 `+0x754eb3` ->
  `serverTeamBrainTick` server-gamemode.cpp:7800, again
  `std::vector<Npc>::iterator::operator++` with a wild read address.
- It persists with `payload_ultra` `shared_enemy_knowledge` and
  `enemy_positions_through_walls` set to false, so the ultra awareness loop is
  not required for the fault.
- Runs on 843 (run 20261128_225951) worked with the same map/spawns.
- Treated as a `vector<Npc>` heap/layout corruption, not two independent loop
  bugs. Object cache `build/game/objects/b10e3a31b3ae8637` was moved to
  `b10e3a31b3ae8637.bak-20261128T235723Z` and a clean build
  `game-dll-20261128T235740944493Z-43cb66` (generation 852) requested to rule
  out stale TUs from the npc.h/npc-traversal.h layout changes.

If 852 still crashes: bisect the Npc layout changes (revert the rocket-jump
fields and/or the terminal-state.h split in a scratch build) and inspect
`server-gamemode.cpp:7790-7850` + `TeamBrain::reportEnemySighting` for a write
past the report arrays. The crash issue is the `ctx-0bae35d9ef9d` intake
(created 2026-11-28T23:50:30Z); link this handoff.

Test-run harness caveat: the dedicated-server payload join still sometimes
reports `network.join.map-required-missing` (required_map_id empty) and the
run times out waiting for active mode even when the client connected. The
server can crash during that window; check the run's server journal for
`process.crash` rather than trusting the readiness message alone.

## 10. Continuation session 5 (2026-11-29T00:0xZ)

- The cart proof (gen 843, proof id 43), the header split measurement
  (144 -> 104), and the metrics/edge/rocket implementation (compiled in 848)
  are unchanged and remain the delivered work.
- Payload crash: the adoption-iterator fix (in 851) moved the fault from
  `adoptNewServerNpcs` to `serverTeamBrainTick`; it persists with the ultra
  shared-knowledge flags off. It is treated as `vector<Npc>` heap/layout
  corruption.
- Object cache `build/game/objects/b10e3a31b3ae8637` was quarantined to
  `b10e3a31b3ae8637.bak-20261128T235723Z`; the .bak must be preserved.
- Clean attempt `game-dll-20261128T235740944493Z-43cb66` wedged (worker
  PID 18680 and its cc1plus children blocked, 3 CPU-s after 9 min). The worker
  was killed; the dev-loop daemon and live run 235837 were preserved.
- Retry `game-dll-20261129T001038427017Z-c5290d` (generation 853, revision
  `a740122e...`, fresh cache, 8 jobs) was running at handoff and is expected to
  take about an hour.

Next:

1. Wait for 853 to publish; verify `current.json` status ok and its
   `changed_sources` include the working-tree fixes.
2. Run payload1 then mimita-pipes on 853
   (`--test-profile tdm-validation --test-launch-mode 15 --test-map <map>
   --test-game-generation <gen>`); read the **server** journal for
   `process.crash`. A readiness timeout alone is not a crash (`map-required-
   missing` is a known join-harness issue).
3. If 853 is stable: verify `payload.team-metrics`, `payload.cart-state`
   pushed/blocked fields, `npc.ledge-guard` on exposed edges, and
   `npc.rocket-jump` for a tall rise; then re-enable/keep the ultra flags and
   record runtime proof.
4. If 853 still crashes: bisect the 843->848 delta. Fastest first cuts:
   (a) revert the `rocketJumpRequested`/`rocketJumpCooldown` fields in `npc.h`
   (layout), (b) revert the `terminal-state.h` split, (c) inspect
   `TeamBrain::reportEnemySighting`/`mState.enemyReports` and the peer changes
   in `animation-procedural-solver.cpp`/`animation-overrides.cpp` for a write
   past the report arrays. Use the crash-report stack and `addr2line` with
   image base `0x180000000`.




