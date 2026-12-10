2026 10 06 1607 jorj todo - make it like

like tf2 payload on upward
thats awesome

ppl flying aroundn  bunches of voice lines sound effects
air pressure grund pressure
INSTANT RESPAWN THO NO  WAITING THAT SUCSK 
AND ALSO MUCH More  varied classes like its fine just do whatever u want really 

but expand this 

2026 10 21 1515

# MiMITA Payload v1.0 — Working Design Specification

**Status:** TARGET CONTRACT. The NPC-vs-NPC contest is implemented on
generation 897-900; the attacker win, bhop/air-strafe speed gain, slope launch,
and shortcut planning are not yet proven. A 1:1 implementation with every good
event present and no bad event must produce the desired behavior; if it does
not, this spec is wrong and must be amended.

**Owner:** `src/gamemode/payload-runtime.*` (cart rules), `src/network/server-gamemode.cpp`
(phases, roster, presentation), `src/npc/npc-behavior-module.cpp` (contest
roles), `src/npc/npc.cpp` / `src/npc/npc-traversal.cpp` / `src/npc/npc-navigation.*`
(movement tech and navigation).

**Companions:** [`docs/specs/README.md`](../README.md),
[`docs/workflows/spec-first.md`](../../workflows/spec-first.md),
[`../movement/movement.md`](../movement/movement.md),
[`../../architecture/player-npc-systems/npc-movement.md`](../../architecture/player-npc-systems/npc-movement.md),
[`../npc-behavior/npc-behavior.md`](../npc-behavior/npc-behavior.md),
[`../effects/effects.md`](../effects/effects.md),
[`../../architecture/vision-mentality/mapping.md`](../../architecture/vision-mentality/mapping.md).

**Target:** 12v12 objective-based combat, including NPC fills

**Design philosophy:** Make the game playable first, then improve it through repeated testing. Preserve the freedom of MiMITA's movement system.

---

## 0. Implementation snapshot (2026-10-25)

This section is the handoff source of truth for a fresh agent. It describes what the code does now, what was verified, and what is still wrong. The design sections below remain the desired behavior where they do not conflict with this snapshot.

### 0.1 Current status

- A playable Payload vertical slice exists for `payload1`.
- `payload2` is now listed as a Payload map and has a starting `config/maps/payload2.json` copied from Payload 1. Its authored route/spawns still need map-specific review.
- The cart, route/checkpoints, overtime, healing, HUD, and NPC cart objective are server-authoritative.
- The cart renders the authored GLB and uses a separate gameplay collision box; model and collision are separate geometry but consume the same presented pose (`docs/specs/networking/replicated-entity-pose.md#R-ENTITY-POSE-01`).
- The client HUD shows intermission, countdown/GO, red/blue team labels, timer, cart progress/status, and overtime.
- `presentation.friendly_healthbars` controls teammate healthbars in the shared gamemode masterlist. Payload sets it to `true`; set it to `false` to hide teammate bars without changing enemy bars.
- Remote/AI damage presentation was expanded to show damage numbers and hit effects for hits the local client did not predict.
- A map-editor outliner lists authored entities, blocks, route points, cart origin, and all mesh-bearing GLB nodes from the loaded map.
- Last verified build: `3212` (debug). Runtime NPC/spawn proof was captured on `3197`; build success is not gameplay acceptance.
- The dev loop later entered `launch_failed` with `server_build_identity`; manual server startup from the same build remained healthy. Treat that as an open tooling issue, not proof that the game cannot start.

### 0.2 Authoritative owners and data flow

Server:

1. `src/network/server-gamemode.cpp` owns phases, roster, round clock, checkpoints, overtime, cart result, and team statistics.
2. `src/gamemode/payload-runtime.*` owns cart distance, push/block/rollback, healing remainder, checkpoint crossing, and overtime ticks.
3. `src/network/server-npcs.cpp` owns NPC bodies, role/team assignment, respawn, and snapshots.
4. `src/physics/physical-entity.*` owns the cart body and actor support/carry.
5. `src/network/physical-entity-replication.cpp` replays physical-entity spawns to late joiners.
6. `src/network/packets.h` protocol `45` carries Payload HUD fields in `DuelStatePacket`.

Client:

1. `src/network/community-match-client.*` applies replicated Payload HUD state.
2. `src/engine/engine-tick-ui-overlays.cpp` draws Payload HUD elements from `config/gui/gamemode-meta-gui.json`.
3. `src/map/map-editor.*` edits map JSON and loaded GLB object selections.
4. `src/map/map-loader-gltf-nodes.cpp` records `MapGLBObject` metadata during GLB loading.
5. `src/network/confirmed-damage-presentation.cpp` and `src/network/multiplayer-shots.cpp` present remote damage feedback.

Map/mode data:

- `config/gamemodes/payload.json` owns mode rules, teams, class pool, map list, and presentation.
- `config/maps/payload1.json` and `config/maps/payload2.json` own spawnpoints, cart origin, cart size, interaction box, facing, and route/checkpoints.
- `config/roles.json` and `config/weaponsets.json` own Payload classes/loadouts.
- `config/gui/gamemode-meta-gui.json` owns the Payload HUD layout.

### 0.3 Current cart behavior

- Cart origin comes from map JSON `payload.cart_origin.position`.
- Cart size comes from `payload.cart_size`, authored per map. The mimita-pipes `10 x 9 x 9` cart is intentional; payload1/payload2 use `3 x 3 x 2` and funworld3 `5 x 5.5 x 5`. The contact/presentation contract is size-independent.
- Cart model is `assets/objects/things/gamemode-objects/payload-payload.glb`; it is scaled to the authored gameplay size. Model and collision box are separate geometry but MUST consume one presented pose (`docs/specs/networking/replicated-entity-pose.md`); drawing one pose and colliding at another is a defect.
- `payload.facing_mode` is `"fixed"` or `"route"`.
  - `"fixed"` uses `cart_origin.yaw` as `cart_yaw`, with no route pitch.
  - `"route"` follows the route tangent and pitch.
  - Payload 1 currently uses `"fixed"`; the authored yaw is `180`.
- The cart moves only on the server's fixed 60 Hz tick.
- Clients present the cart slightly behind the newest state (pose buffer delay) and resolve local contact against that same presented pose (`R-ENTITY-POSE-02`/`R-ENTITY-POSE-03`).
- A living Team A actor whose capsule intersects the transformed interaction box contributes to push speed.
- A living Team B actor in the box blocks forward movement.
- Standing on the cart top is supported and carried by the cart delta.
- Cart origin, size, facing/yaw, and interaction-box size/offset/rotation hot-reload
  from map JSON during every Payload phase. A size change rebuilds the server
  collision body and reliably respawns its client mirror so the GLB visual and
  physical box use the same new dimensions. Route point edits apply next round.
- A player cannot pass through the cart between server ticks. The authoritative
  60 Hz Payload contact owner checks the player's previous-to-current movement
  segment, resolves the first cart surface, and removes only velocity into that
  surface. `payload.cart.blocked` records the player, cart, contact kind,
  resolved local position, clearance, and authoritative pose source. This is
  owned by `R-ENTITY-POSE-03/04` in
  `docs/specs/networking/replicated-entity-pose.md`.

### 0.4 Current route and checkpoint behavior

- `payload.route[]` is ordered; each point has `id`, `position`, `radius`, `order`, `waitTicks`, `enabled`, `checkpoint`, `final`, and `time_bonus_seconds`.
- The cart position is interpolated along the authored route by `distanceTravelled`; it is not a free-moving physics cart.
- `radius` is a real arrival sphere in cart world space. The cart triggers a route point/checkpoint when its position enters that radius, so a large radius can fire slightly before the exact route distance.
- `waitTicks` is a real authored pause. The cart holds its current distance for that many server ticks when the point is first entered. Attackers in the box still refresh overtime during the pause; they just cannot move the cart.
- Checkpoints are once-only. Intermediate checkpoints add their configured seconds to the round clock.
- The final point ends the round for Team A.
- Unattended rollback is clamped to the last reached checkpoint distance (the cart's actual trigger distance, not a forward snap).
- Route points and cart origin are visible/selectable in the map editor. Selected points show checkpoint/final/off/radius/wait/bonus state in their label.
- The editor exposes route-point authoring through terminal commands (`route_checkpoint`, `route_final`, `route_enabled`, `route_radius`, `route_bonus`, `route_wait`, `route_move`, `route_validate`) and shows the same data in labels. A mouse property panel is later work.
- Authored-data validation reports long/steep segments, cart-origin/route-start mismatch, missing final, zero checkpoint bonuses, duplicate ids, and tiny radii. Warnings keep the map playable; errors are logged as `payload.authoring-validated` with `valid=false`.
- `payload2.json` is still a copy of Payload 1 and must be re-authored against Payload 2 geometry before calling it playable content.

### 0.5 Current spawn behavior and the open spawn bug

Current code path:

- `gamemodeSpawnPointForActor` → `gamemodeSpawnPoint(d, team)`.
- Team identity comes from `actorTeamOf`: `matchTeams` → `matchActors.teamId` → `ServerPlayer/ServerNpc.matchTeam`.
- `gamemodeSpawnPoint` prefers authored spawnpoint entities whose `tag` matches the team's `spawn_group`.
- If no authored candidates exist, it falls back to `teamSpawnPoints`, then `spawnA`/`spawnB`, then the shared anchor.
- Payload teams declare `spawn_group: "attacker_spawn"` and `"defender_spawn"`.
- Payload 1 map entities declare `tag: "attacker_spawn"` and `tag: "defender_spawn"`.

Resolved 2026-10-25. Root cause: `config/gamemodes/payload.json` did not declare `spawn_strategy`, and `Gamemode::spawnStrategy` defaults to `"shared"`. The shared strategy returns the single map anchor before the resolver can read team spawn groups, so both teams collapsed onto the untagged `spawnpoint_1`.

Current behavior:

- `payload.json` declares `"spawn_strategy": "team_shared"`.
- `gamemodeSpawnPointForActor` now logs `gamemode.spawn-resolved` with actor, role, team, spawn group, tag filter, candidate count, position, fallback, reason, mode, and map.
- `assignGamemodeSpawns` logs `gamemode.spawn-groups-resolved` with both team cluster counts, positions, separation, and resolution state.
- The resolver refuses untagged spawnpoints for a team that declares spawn tagging.
- `serverSpawnTagSelfTest` now checks that Payload does not use the shared strategy and that both Payload maps contain enabled `attacker_spawn`/`defender_spawn` entities.

Mimita Pipes (2026-11-28): the map is used for Payload but had `entities: []`,
so no authored team spawns existed and the shared-anchor fallback put the
player ~90 m from the cart. Two spawnpoint entities were added:
`payload_attacker_spawn` at (26.0, -0.833, 843.101) on the route base beside
the cart start, and `payload_defender_spawn` at (-120, 215, 904) near the
route end. Any map used with Payload must author these tags; the untagged
fallback is only a safety net for maps without spawn data.

Runtime proof (2026-10-25, payload1, build 3197):
- `gamemode.spawn-groups-resolved`: team A `(-312.59,-28.12,1150.36)`, team B `(-292.56,-64.83,2256.30)`, separation `1106.74`.
- `gamemode.spawn-resolved` for the player: `candidate_count=1`, `fallback=authored-team-group`.
- Human observation: all NPCs spawned and were visible.

Do not add a Payload-name branch. The one owner remains the shared spawn resolver plus the mode's spawn strategy.

### 0.6 NPC invisibility — resolved 2026-10-25

The reported invisibility had two code causes, both now fixed:

1. **Roster ids could collide with player ids.** `buildObjectiveRoster` only reserved the `100000+` range when the NPC mirror map was empty. A normal GUI server starts with one startup NPC, so roster ids began at `0`. A roster NPC with id `1` collided with the host player id, and the client rejects an entire snapshot whose entity ids repeat (`snapshot-chunks.cpp`, `duplicate-entity`). Roster NPCs therefore never replicated. The old cleanup also only erased ids `>=100000`, so low-id roster bodies accumulated every rebuild.
2. **Shared spawn strategy bypassed team spawns.** `payload.json` had no `spawn_strategy`; the default is `"shared"`, which returns the map anchor before reading `attacker_spawn`/`defender_spawn`. Both teams and all roster NPCs spawned at the untagged `spawnpoint_1`, fought, died, and respawned there.

Current behavior:

- Objective roster ids always start at `100000`, never use a player/startup/map id, are tracked in `objectiveRosterNpcIds`, and are reused after the previous roster is retired.
- The server drops and logs a duplicate snapshot id instead of sending an invalid snapshot. The client logs `client.snapshot.reassemble-failed` with the reason if reassembly still fails.
- `client.npc.viewport-window` now reports `dead`, `sample_npc_alive`, and `model_loaded`.
- `client.actor.draw-submission` records one-time render evidence per remote actor: alive, model loaded, valid parts/batches, tint, world position, and camera distance.
- Payload uses `team_shared` spawns and the resolver prefers authored team groups.

Runtime proof (2026-10-25, payload1 with `--npcs 1`, build 3197, journal `logs/2026-10-25/20261025_151724/events.jsonl`):

- roster ids `100000..100022`; no duplicate snapshot ids; no client reassembly failures.
- `remote_npcs=24`, `alive=24`, `dead=0`, `model_loaded=24`, `in_view` up to `10`.
- team spawns resolved to separate authored clusters.
- Human observation: all NPCs spawned and were visible.

Do not add a second NPC renderer. The shared remote NPC snapshot/render path remains the owner.
### 0.7 Current HUD behavior

- HUD layout: `config/gui/gamemode-meta-gui.json`, `gamemodes.payload`.
- Intermission text uses `match.phaseTimer()`.
- Countdown shows 3, 2, 1, then `GO!!!`.
- Top timer uses replicated `roundTimerLeft`.
- Overtime shows whole seconds plus milliseconds, derived from replicated server ticks.
- Red/blue team labels show “YOUR TEAM” / “ENEMY”.
- Tab scoreboard team tags are red/blue.
- Cart progress, nearby attacker/defender counts, and cart state are replicated.
- `DuelStatePacket` protocol is `45`.

### 0.8 Current damage and hit-effect behavior

- Confirmed hits are broadcast to all clients.
- Local attacker: hitmarker, hit sound, damage number, predicted effects remain attacker-owned.
- Remote attacker/AI: damage number, blood, decals, and hit burst are presented locally through `HitEffects::onHit`.
- Local victim: existing local-victim presentation path remains.
- NPC damage events now present the same effects to observers, not only to the local shooter.
- Decal opacity still comes from `config/impact_decals.json`; there is no separate NPC opacity path in the current code.
- If visual opacity still differs, compare the actual effect source (predicted local hit vs confirmed remote hit) before changing config.

### 0.9 Current map-editor behavior

- Outliner lists cart origin, route points, all loaded GLB mesh objects, entities, and blocks.
- World picking supports GLB objects via their world bounds.
- Ctrl+click toggles selection; Shift+click selects a range in the outliner.
- PgUp/PgDn scroll the outliner.
- Moving a selected GLB object translates its vertex range and rebuilds collision through `buildCollisionMeshFromRenderMesh` plus authored geometry.
- Selected-object position/name/size/vertex count is displayed live.
- GLB object copy/cut/delete/paste and JSON persistence of GLB transform overrides are **not implemented**.
- RMB aim-FOV is disabled while the editor is active.
- Local death deactivates the editor and restores the player camera.

### 0.10 Verification commands and evidence

Build/test:

The root dev-loop auto-builds saved changes. Agents confirm it is online with
`python devscripts/dev-loop.py --status` (or `--ensure-running`), then request
a normal or pinned build/test through the root dev-loop when needed. Do not
invoke a compiler directly or start a second loop. Record the agent identity,
build ID, and wait reason.

```text
.dev/builds/<build>/mimita.exe --payload-selftest
.dev/builds/<build>/mimita.exe --payload-authoring-selftest
.dev/builds/<build>/mimita.exe --map-config-selftest
.dev/builds/<build>/mimita.exe --map-authored-geometry-selftest
.dev/builds/<build>/mimita.exe --npc-utility-selftest
.dev/builds/<build>/mimita.exe --team-brain-selftest
```

Runtime journals to inspect:

- `logs/2026-10-25/20261025_020711` — Payload 1, build 3165, 23 NPCs/model loaded.
- `logs/2026-10-25/20261025_020848` — Payload 2, build 3166, cart configured, 23 NPCs/model loaded.
- `logs/2026-10-24/20261024_032221` — earlier GLB cart mirror and push evidence.

### 0.11 Next todos, in order

1. Finish the NPC invisibility investigation with the draw-submission diagnostic; do not assume the model is missing.
2. Fix the Payload team-spawn collapse and add spawn-cluster diagnostics/invariant.
3. Author Payload 2 route/spawns against its actual geometry; do not ship the copied Payload 1 route as final content.
4. Make GLB object transforms persist as map JSON overrides and add duplicate/delete/paste coverage.
5. Fix the dev-loop `launch_failed` / `server_build_identity` regression so live verification is reliable.
6. Re-run the Payload acceptance sequence with human visual review.
7. Add remote-damage and decal-opacity visual checks to the acceptance list.
8. Add `payload2` to the allowed dev map pool only after its config is real.

### 0.12 Implementation update - 2026-11-29 (NPC vs NPC contest and movement)

Published generation at this update: `904`. The rules below supersede the
older "any defender freezes the cart" sketch and the 0.2 m/s / six-pusher
numbers in Section 5. Runtime evidence is from mimita-pipes, payload,
23 roster NPCs, generations 897 and 900.

**Cart movement rule (implemented in `src/gamemode/payload-runtime.cpp`)**

```text
attackers = living offense actors whose capsule intersects the interaction box
defenders = living defense actors whose capsule intersects the interaction box
net       = max(0, attackers - defenders)

if cart is in an authored wait:            hold
else if net > 0:                           advance at net * push_rate
else if defenders > 0:                     blocked, no movement
else if attackers > 0 but net == 0:        blocked (defenders cancel them)
else:                                      unattended rollback rule
```

- One defender cancels one attacker. 10 attackers + 10 defenders = no
  movement. 10 attackers + 9 defenders = one net pusher of forward movement.
- `push_rate` is `payload.push_meters_per_second_per_attacker`
  (`config/gamemodes/payload.json`); current value **2.0 m/s**.
- `payload.max_push_attackers` is the net-pusher cap; current value **64**, which
  in practice means every attacker counts (12 per team).
- There is no cart speed cap: the user decision is that speed is purely
  `net * base_push_value`, so team play decides the outcome.
- `blocked_meters` counts the negated pushers (`min(attackers, defenders)`), so
  it is the advance the defense denied, not a second movement formula.

**NPC contest roles (implemented in `src/npc/npc-behavior-module.cpp`,
`assignPayloadRole`)** — STATUS: SUPERSEDED by 0.14 for roles and rings. The
role ids and net-push accounting remain history; do not use the 1.2 m attacker
ring as the current contract.

- Every attacker gets role `1` (push) and every defender role `3` (contest).
  There is no push-cap slot split and no outside holding ring.
- Attackers are placed on a ring at the cart hull (~1.2 m); defenders on a ring
  at the interaction-box mid-radius (~5.5 m). Both teams are inside the box.
- This is the desired behavior for the NPC-vs-NPC acceptance: both teams are at
  the cart, not one team parked outside.

**Movement technology**

All movement options are first-class and equivalent; see Section 12 for the
full list and the equality rule.

**Metrics and evidence**

- `payload.team-metrics` carries the occupancy/blocked fields plus
  `attacker_absent_seconds`, `max_attacker_absent_seconds`,
  `defender_absent_seconds`, `max_defender_absent_seconds`, and (spec
  requirement) `net_pushers` / `net_push_mps`.
- `npc.movement-metric` runs for every NPC at 1 Hz; the `npc_movement` level in
  `config/debuglogger.json` is the switch.
- Proven on 2026-11-29: both teams contest the box at up to 10 vs 10, 314-446 s
  of both-team box time, and the round terminates with
  `payload.overtime-expired` + `round.result` winner Defense (`task-proof-b03a61010430`).
- Not proven: an attacker win by `payload.finished`; the cart peaked at 287.8 m
  of 787.34 m. Bhop/air-strafe speed gain is also unproven. Slope launch is
  ### 0.13 Implementation update - 2026-12-04 (generic defender guard plan, no authoring)

This section supersedes the "every defender contests the cart box" role
assignment in 0.12. The cart contest rule (net push) is unchanged.

STATUS: the defender guard-plan split, the 1-2 path guards, and "a real target
releases the hold" are SUPERSEDED by 0.14. The net-push cart rule remains. The
guard-plan text below is history, not the current NPC contract.

**User decision:** defenders go directly to the cart, but also guard the path
to it. The behavior must be owned by the payload gamemode and derived entirely
from data every map already has: navmesh, collision, cart route, team spawns,
and living attackers. There are **no authored defender points, choke markers,
or per-map entity additions**. Any map with a cart route works.

**Rules**

1. **Defender guard plan.** At most once per second, build a plan from the
   cart's current position and the attack approach:
   - path from the cart to the living attacker centroid (or the route point
     behind the cart when no attacker is alive);
   - sample 10, 18, and 30 m along that path, with `0` and `±4 m` lateral
     offsets;
   - snap each sample to the navmesh and keep only points whose floor is within
     `3.0 m` of the cart's current level and whose projection error is at most
     `1.5 m`;
   - de-duplicate and cap at `clamp(npc_defenders, 2, 8)` anchors.
   If no anchor survives, the old cart-ring contest is the fallback; the plan
   never leaves defenders idle.
2. **Assignment.** Deterministic by payload team slot. Every defender contests
   the cart except at most **two** path guards (`npc_defenders / 6`, clamped to
   1–2 when there are at least three defenders; smaller rosters contest with
   everyone). Guards hold derived anchors (role 4, defend), closest anchors
   first; everyone else keeps role 3 (contest) at the cart ring. Anchors are
   recomputed when the cart moves more than 3 m, the approach moves more than
   5 m, the defender count changes, or one second elapsed.
3. **Cart first.** The cart remains the objective point; anchors are the travel
   slot. Defenders still move with the cart as it advances and rejoin the
   contest when the cart is pushed. While a defender has no combat target, the
   C++ goal is forced to `DefendSite` so the `MoveToObjective` tie cannot walk
   it past the guard anchor; a real target releases the hold.
4. **Arrival is 3D.** For payload, `atObjective` is the cart interaction-box
   membership (`payloadActorIntersectsInteractionBox`), not a horizontal
   distance. The payload stop distance uses 3D distance, so an actor directly
   below the cart is not "arrived" and keeps climbing.
5. **No FCS override.** The Counter-Strike terrorist objective-rush lock
   (`matchTeam == 1`) must not apply when `payloadObjective` is true. Payload
   defenders keep the module's `DefendSite` goal; payload attackers keep the
   hard `MoveToObjective` lock.
6. **Fallbacks.** No navmesh route, no valid anchors, no attack approach: keep
   the cart ring and the existing traversal chain. A map without a route is not
   a payload map.

**Evidence contract**

| Event | When | Fields | Proves |
|---|---|---|---|
| `payload.defense-plan` | plan rebuild, at most 1/s | cart, approach, route_index, level_band, defender_count, anchor_count, anchors[], method | the plan is derived, not authored |
| `npc.payload-role` | 1 Hz per actor | actor, team, role, slot_index, destination, anchor | defenders hold anchors (role 4) or contest (role 3) |
| `npc.objective-context` | change edge | at_objective, distance_to_objective, objective_position | arrival is 3D, not 19 m below the cart |
| `payload.cart-trace` | 1 Hz while active | attackers, defenders, advancing, cart_position | the cart still advances while defenders guard |

**Acceptance**

- `mimita-pipes` (the proof map for this pass): `payload.defense-plan` reports
  anchors derived with `method="navmesh_approach_path"` and no map JSON change.
  `payload1`/`payload2` are out of scope for this proof pass; the rule remains
  generic and has no per-map data.
- At least one defender holds a derived anchor; the rest contest only when the
  cart is pushed.
- No `npc.objective-context` sample has `at_objective=true` with a 3D distance
  greater than the interaction-box allowance.
- The cart still reaches checkpoints and `payload.cart-trace` stays
  `advancing=true` while attackers are in the box.
- Rebuild cost is bounded to one plan query per second and does not appear as a
  fixed-tick spike.

### 0.14 Target contract - NPC home target and local combat (2026-12-06)

Status: active target contract. Supersedes the NPC ring, defender guard-plan,
and "a real target releases the hold" text in 0.12/0.13. The cart push math and
net-pusher rule remain unchanged. Behavior rules R-PAYLOAD-NPC-01 through
R-PAYLOAD-NPC-05 live in `docs/specs/npc-behavior/npc-behavior.md`; this section
owns payload numbers and events. Implementation is `issue-676d43d88c5a`;
navigation spine and fastest rejoin are `issue-a2f28921218c`.

**User decision:** every living payload NPC treats the cart's current position as
its home target with a nominal 0.0001 m epsilon. It keeps seeking; normal actor
collision and actor-actor contact resolve the crowd. There is no special press
force, no ring slot, and no second crowd system. NPCs may aim, fire, and
strafe/dodge while seeking, but combat does not change the home target. All
defenders contest the cart. Off-level NPCs do not fight; they return via the
authored route and movement techniques as fast as they can.

**Numbers (proposed; add to `config/gamemodes/payload.json` with the
implementation):**

First slice reuses the existing hot-reloaded navigation tuning:
`goal_arrival_vertical_m` owns the self/target level band,
`vertical_step_search_radius_m` owns the engage leash, `plan_radius_m` owns the
route lookahead, and the home target uses a float-epsilon seek tolerance. The
dedicated payload keys below are the follow-up; hot-reloadability of the decision
logic is `issue-02c435ab3913`.

- `cart_seek_epsilon_m` = 0.0001
- `cart_contact_slop_m` = tune
- `cart_level_band_m` = tune, start 2.5
- `cart_top_band_m` = tune
- `engage_leash_m` = tune, start 20
- `los_grace_s` = tune, start 1.0
- `return_lookahead_m` = tune
- `return_replan_s` = tune
- `defender_guard_slots` = 0

**At the cart:** inside the interaction box in X/Y and feet inside the level
band, or on the cart top. Being under the cart is not being at the cart. If the
cart floats, the nearest reachable cart surface owns the height, not the floor
under it.

**Combat:** a target is engageable only when it is within the engage leash in
X/Y, within the same level band, and has line of sight. Visible, remembered, and
focus targets obey the same test. While engaged, the movement home target stays
the cart; the NPC may strafe/dodge inside the volume but does not chase outside
it. An off-level NPC does not engage.

**Return:** no combat. Project onto the authored route, choose the nearest
same-level entry, and advance toward a rendezvous ahead of the moving cart, not
the cart's current point from below. Use the existing movement techniques
(dash, bhop, air strafe, slope launch, down-dash, jump, dash-jump, rocket jump,
ledge/actor bounce). Resume combat only when back inside the volume.

There is no cart-relative respawn or redeploy in payload. NPCs always start
from their map spawn and run back to the cart; long spawn-to-cart runs are
accepted. Do not add a teleport or cart-side spawn shortcut.

**Evidence contract:**

| Event | When | Fields | Proves |
|---|---|---|---|
| `payload.npc-home` | 1 Hz per actor and on change | actor, cart, position, distance3d, in_volume, level_delta, contact, home_target, dodge, engage_target | the home seek and 3D arrival |
| `payload.npc-contact` | contact start/end | actor, other (cart/actor), normal, penetration, pushout_m | normal physics resolves the crowd; no special force |
| `payload.npc-engage-denied` | change edge | actor, target, reason (`off_level`, `out_of_leash`, `no_los`), target_level_delta, target_cart_distance | off-level or far targets are ignored |
| `payload.npc-return` | start/end | actor, from, cart, route_entry, rendezvous, eta_s, techniques[], caught | off-level actors use the route and techniques |
| `payload.cart-trace` | 1 Hz | existing fields plus per-NPC `in_volume`, `level_delta`, `pressed`, `engage_target` | roster-level distribution around the cart |

**Bad events:**

- `payload.npc-home` reports `goal=KillTarget` or `FocusTarget` while
  `in_volume=false`.
- `npc.utility-decision` selects `KillTarget` for a target outside the leash or
  level band.
- An NPC is stationary under the cart for more than 5 s without a return or
  contact event.
- `npc.nav.level-mismatch` is sustained without `payload.npc-return`.
- No `payload.npc-contact` while NPCs are inside the cart area (the crowd is not
  being resolved by physics).
- Contact jitter or replan rate exceeds the configured budget.
- Server tick p99 exceeds the server-tick budget.

**Acceptance:** a pinned `mimita-pipes` payload run with 24 NPCs records no
off-level `KillTarget`/`FocusTarget`; at least 90% of living NPCs are within the
cart height band in a sampled 60 s window after reaching the cart; no NPC remains
stationary under the cart for more than 5 s; both teams contest the interaction
box and attack each other there; the events above are present; the server tick
budget is met without skipping movement, collision, or damage.

**Decision log:**

- 2026-12-06: the cart position is the NPC home target with a nominal 0.0001 m
  epsilon; no special press force; normal physics resolves the crowd; combat is
  local to the cart level and leash; all defenders contest; off-level NPCs return
  via the route and movement techniques. Rationale: run `20261205_235042` shows
  complete 380-412 m routes from the ground to the cart, but 20/24 NPCs were
  15-59 m below because target selection was X/Y-only and the old attacker ring
  was inside the cart hull. Context: `ctx-ebdc649f8ee8`,
  `issue-676d43d88c5a`. Agreed by: user request (2026-12-06).
- 2026-12-06 (first slice): reuse `goal_arrival_vertical_m`,
  `vertical_step_search_radius_m`, and `plan_radius_m` instead of adding new
  payload keys before the behavior is proven. The decision logic is compiled
  C++; live policy changes and dedicated keys are tracked by
  `issue-02c435ab3913`.
- 2026-12-06 (user decision): payload NPCs always run from their map spawn and
  never respawn or redeploy at the cart. Rejoin must use the authored route and
  movement techniques; long spawn-to-cart runs are accepted. No cart-relative
  spawn shortcut is authorized. Context: user request (2026-12-06); issue
  `issue-676d43d88c5a`.
- 2026-12-06 (behavior slice A-C, pending visible proof): the attack/fire path,
  not only the goal, is gated on the cart level band and the
  `vertical_step_search_radius_m` engage leash (`npc.fire-gate`,
  `npc.fire-blocked`); Return is a latched episode with 1.25x/1.5x hysteresis and
  a 90 s route re-plan, not a per-tick level-band bit; and the finally-selected
  aim target is filtered to the same cart leash/band so focus, retaliation,
  module, and proximity selection cannot aim far from the cart. Numbers reuse
  `goal_arrival_vertical_m`, `vertical_step_search_radius_m`, and `plan_radius_m`.
  Rationale: run `20261206_015110_01` had 711/788 shots fired from >2 m below
  the cart, 378 start / 379 end Return events, and a target median 119 m from
  the cart. Context `ctx-f5fea0a676ca`; issue `issue-676d43d88c5a`. Owners:
  `src/npc/npc-combat.cpp` (fire gate), `src/network/server-gamemode.cpp`
  (latched Return), `src/network/server-npcs.cpp` (target filter).
- 2026-12-06 (slice 1 visible proof, gen 1078 run `20261206_202843`): the cart
  home press is enforced in the shared movement intent, not as a physics force.
  When the payload objective is known and the final movement intent is zero or
  points away from the home/nav target, the lateral dodge is kept and a positive
  inward component is added. Measured: in-volume stationary fell from
  2,204/5,361 (41.1 %) in gen-1065 run `20261206_170635` to 133/1,731 (7.7 %) in
  gen-1078 run `20261206_202843`; in-volume share rose 9.3 % -> 17.6 %; 21
  `payload.npc-contact` cart episodes; 45 shots; 356 `off_level` denials.
  Rejected: navigator-only path to the cart centre (the 41 % idle samples had no
  target or contact), and a special press force (the user locked normal
  physics). The 90 % arrival target is not met: 19/23 NPCs still ended returning
  at dz -61..+41. Falsifier: a pinned run with in-volume stationary below 5 %
  and at least 90 % in-volume in the 60 s window after arrival. Next cause:
  vertical route rejoin / reachable climb steps. Context:
  `issue-676d43d88c5a`; report
  `docs/measurements/20261206_202843-npc-arrival-slice1.json`.
- 2026-12-06 (slice 2 experiments, reverted): two heuristic `findClimbStep`
  rise bounds were measured and rejected. A jump-only bound (8.81 m) in run
  `20261206_210537` removed every `npc.climb-step` and regressed in-volume to
  14.24 % / stationary 17.40 %; a jump+rocket bound (13.8 m) in run
  `20261206_213459` also produced 0 climb steps and 2.52 % in-volume. Both were
  reverted; the bounded `npc.nav-gap` event is kept. The next mechanism is B3
  route-link data with a required technique and max rise/drop per link, filtered
  by actor capability, not a global heuristic bound. Context:
  `issue-676d43d88c5a`.
- 2026-12-06 (B3 direction): after the two clamp experiments were reverted, the
  next mechanism is explicit route links (`walk`, `jump`, `dash-jump`,
  `rocket-jump`, `drop`, `slope`) built from actual geometry and filtered by
  actor capability. The data shape, ordering, failure mode, and acceptance are
  in `docs/specs/npc-behavior/npc-behavior.md` §18.1. Lane C owns graph
  insertion/query. Context: `issue-676d43d88c5a`.

---

## Evidence contract

The proof contract for this spec. Standard: `docs/specs/README.md`; workflow:
`docs/workflows/spec-first.md`. Every claim below is a bounded event, sampled
event, or numeric comparison, never a narrative.

### Good events

| Event | When | Fields | Proves |
|---|---|---|---|
| `payload.team-metrics` | every 10 s + `final=true` at cart finish / overtime expiry | `attackers`, `defenders`, `net_pushers`, `net_push_mps`, `both_seconds`, `attacker_seconds`, `defender_seconds`, `blocked_meters`, `blocked_seconds`, `max_attackers`, `max_defenders`, `attacker_absent_seconds`, `max_attacker_absent_seconds`, `defender_absent_seconds`, `max_defender_absent_seconds`, `pushed_meters`, `elapsed_seconds` | the box is contested and the defense denies progress |
| `payload.cart-state` | on state change / sampled | `pushed_meters`, `distance`, `state`, `overtime`, `attackers`, `defenders` | cart progress and overtime |
| `payload.cart-trace` | 1 Hz | `attackers`, `defenders`, `advancing`, `blocked`, per-NPC `cart_local_position` | who is actually near the cart |
| `payload.finished` | cart reaches the final route point | `distance`, `total_distance`, `attackers`, `defenders` | attackers win |
| `payload.overtime-expired` | overtime window expires with no attacker in the box | `distance` | defenders win by holding |
| `round.result` | round end | `winner_team`, `winner_name`, `reason`, `match_over` | the round terminated |
| `npc.movement-metric` | 1 Hz per NPC | `bhop_count`, `dash_count`, `air_dash_count`, `down_dash_count`, `jump_count`, `max_planar_speed_mps`, `air_seconds`, `life_path_efficiency` | movement variety and shortcut gain |
| `npc.rocket-jump` | on self-launch | `weapon`, `hp`, `ammo`, `origin` | rocket jump in normal play |
| `npc.slope-launch` | on ramp-lip launch (1 Hz max) | `speed`, `normal`, `z` | slope launch |
| `npc.climb-step` | on a goal-directed climb target | `rise`, `jump_reach`, `actor_bounce` | vertical navigation / shortcut |
| `npc.spawn.grounded` | once per spawn when snapped | `from`, `to`, `corrected_m` | safe spawn |

The cart proximity VFX has no server event by design. Its acceptance is a
pinned client visual capture (sphere present only near the cart, 10 ticks,
alpha 0.5 -> 0.0, rises 0.1 m/tick) plus the absence of any server or network
event for it.

### Bad events

| Event | When | Means |
|---|---|---|
| `process.crash` | any time | hard failure |
| `npc.below-map.respawned` | above the 843 baseline (0) | NPCs fall through the world |
| `collision.speed_collapse` | repeated spikes on the cart approach | physics instability |
| `npc.stuck-episode` / `npc.movement-progress-failed` | high rate with an active travel goal | navigation/steering failure |
| `payload.team-metrics` `both_seconds == 0` | a full round | no contest (roles failed) |
| `max_attacker_absent_seconds > 10` during active play | attacker-win goal | attackers are not at the cart as a unit |
| no `payload.finished` and no `payload.overtime-expired` | after 300 s + overtime window | unbounded round (defect) |
| `npc.rocket-jump` = 0 | a rocket weapon is in the loadout and a rise needs it | rocket-jump path stale |
| `npc.slope-launch` = 0 | a ramp/lip is present in the route | slope gate stale |
| `match.actor.identity-assigned` < 23 | roster build | roster incomplete |

### Accuracy indicators

| Indicator | Target | Method |
|---|---|---|
| Cart route length | `payload.finished` `distance == total_distance` (787.34 m on mimita-pipes) | event comparison |
| Cart speed | `pushed_meters` matches `net * push_rate * time` within sampling error | 10 s metrics vs tick model |
| Contest occupancy | `both_seconds / elapsed_seconds` >= 0.5 | 10 s metrics |
| Unit push (attacker win behavior) | at least one sustained window with `attackers > defenders` and `pushed_meters` rising, ending in `payload.finished` | 10 s metrics + cart-state |
| Net-pusher budget | cumulative `net * seconds` >= `total_distance / push_rate` (the cart cannot finish otherwise) | 10 s metrics |
| Attackers near cart | `max_attacker_absent_seconds` <= 10 s (defender win requires a 10 s streak) | 10 s metrics |
| Defenders near cart | `max_defenders` near team size (12) | 10 s metrics |
| NPC roster | 23 simulated for the whole round | `npc.adoption.breakdown`, `server.npc.lifecycle.trace` |
| Movement density | 1 Hz metric for all 23 NPCs; bhop/dash/air-dash/down-dash counts > 0 | 1 Hz metric |
| Event budget | metrics every 10 s, traces 1 Hz, one spawn event per spawn | journal size/rate |

---


## 1. Core game rules

Payload is an asymmetric team-based mode.

- **Team A (Offense):** Push a large bomb/cart up a tower to the final destination.
- **Team B (Defense):** Prevent Team A from completing the objective before the timer and overtime expire.
- Maximum of 12 actors per team, 24 combat actors total.
- Humans and NPCs can occupy team slots.
- Both teams respawn instantly throughout active gameplay.
- No halftime or mandatory side switching.
- After each match, the game automatically begins another round.
- The server keeps round/session statistics, including team victories and actor kills, in memory for this server process only. If the server process closes, these statistics are discarded. They are not saved across server restarts. Host migration is a later feature; do not promise that statistics or a match survive a host/server shutdown in v1.

The cart is physically present in the world and provides cover, healing, and a central combat objective.

## 2. Match phases

### Phase 1 — Intermission

**Duration: 30 seconds**, JSON-configurable.

- Players can join, explore, talk, and move around.
- Combat may occur during intermission but should not affect the upcoming round's outcome.
- Players can freely select Team A or Team B.
- NPCs fill unoccupied team slots.
- At the end, actors are returned to their team spawns for the countdown.

### Phase 2 — Countdown

- Display 3, 2, 1, GO.
- Everyone is frozen in their assigned spawn position before GO.
- On the same authoritative server tick, all players and NPCs are released.
- Round timer starts at GO.
- JSON-driven map events may occur at specified ticks, including doors opening or moving objects beginning their animations.

### Phase 3 — Active

- Team A pushes the cart toward its final destination.
- Team B defends and contests the cart.
- Players and NPCs fight continuously.
- Death causes immediate respawn.
- Checkpoints can add time to the clock.
- If the active round timer reaches zero, the exact overtime rules in Section 4 decide whether the round continues.
- The round ends with Team A's successful delivery or Team B's successful defense.

### Phase 4 — Results

**Proposed duration: 5–10 seconds**, configurable.

- Show the winning team.
- Show basic round statistics.
- Update server-session victories and actor statistics.
- Transition automatically into the next 30-second intermission.

## 3. Checkpoints and time

Four significant positions exist along the route:

| Position | Purpose |
|---|---|
| Checkpoint 1 | Starting position |
| Checkpoint 2 | First major milestone; adds 5 minutes |
| Checkpoint 3 | Second major milestone; adds 5 minutes |
| Checkpoint 4 | Final objective; Team A wins |

Initial time: approximately 5 minutes, configurable.

Each intermediate checkpoint awards additional time once.

Match length is not a fixed target. A match may be short or long depending on how the teams play. The initial clock, checkpoint bonuses, and overtime rules still need playtesting and final values; the numbers above are starting examples, not a promise that a match should last 15, 20, or 30 minutes.

## 4. Overtime

There is no automatic loss just because the timer hits zero while Team A is actively fighting for the payload.

V1 rule:

- When the active round clock reaches zero, enter overtime using the tick rules below.
- A living Team A actor intersecting the server-owned cart interaction box refreshes overtime once per server tick, as defined below.
- If the window expires, Team B wins.
- If the cart reaches the final destination, Team A wins.

Overtime behavior for v1:

- When the active round timer reaches zero, enter overtime and start the configured overtime window. The starting value is **10 seconds**, or **600 server ticks** at 60 Hz.
- On every overtime server tick, check the server-authoritative cart interaction box for living Team A actors.
- If at least one living Team A actor overlaps the box on that tick, refresh the overtime countdown to its configured full duration. This happens on every qualifying tick, even if a defender is contesting the box and preventing movement. Cart movement and overtime presence are separate checks: an attacker can keep overtime alive while defenders hold the cart still.
- If no Team A actor overlaps the box on a tick, decrease the remaining overtime by one tick. If it reaches zero before the cart reaches the finish, Team B wins.
- If the cart reaches the finish, Team A wins immediately.


## 5. Payload movement

The implemented system is a **net contest** (2026-11-29). Each defender cancels
one attacker, and only the surplus attackers push. The older 0.2 m/s /
six-pusher / "one defender freezes the cart" numbers are superseded.

- Attackers and defenders are counted when their collision body overlaps the
  transformed cart interaction box.
- `net = max(0, attackers - defenders)`.
- Cart speed = `net * push_meters_per_second_per_attacker`, with no speed cap.
  Current push rate: **2.0 m/s**; current net-pusher cap: **64** (all attackers
  count).
- 10 attackers + 10 defenders = no movement. 10 attackers + 9 defenders = one
  net pusher of forward movement. 1 defender cancels 1 attacker.
- A defender in the box also denies the advance: `blocked_meters` accumulates
  `min(attackers, defenders) * push_rate`, which is the distance the defense
  prevented.
- An unattended cart eventually begins rolling backward.
- Suggested unattended delay: 30 seconds.
- Rollback proceeds toward the previous stable/checkpoint position.
- The cart should not roll backward indefinitely past its applicable rollback boundary.

**For v1:** The cart follows a predefined route rather than being freely driven.

### Cart origin and server-authoritative interaction box

The cart needs a small, exact 3D origin point: three world coordinates that mark its anchor. The cart model can have any visual size. Its route, collision, and interaction area should be positioned from the cart's origin, with editable offsets, rather than assuming the visible model's center is always the right point.

The interaction area is a **box**, owned and checked by the authoritative server. Its position and rotation are configured offsets from the cart origin, so the box follows the cart's transform instead of depending on the GLB's size or pivot. The first size estimate uses a cart about 2 m long, 1.5 m wide, and 1 m tall; making the interaction box 150% of those dimensions gives about 3 m × 2.25 m × 1.5 m. These are starting dimensions and remain JSON-configurable. An actor counts as inside when its collision body intersects the transformed box; checking only the actor's origin point is not sufficient.

Use existing collision math and map-entity data/loading where their contracts fit, but do not use weapon hitboxes to decide payload behavior. The payload still needs one clear interaction-area owner and a confirmed configuration loader. Exact JSON owner/key names and final box dimensions need to be confirmed during implementation planning. The actual GLB size must not silently change the gameplay area.

```text
each server gameplay tick:
    cartWorldOrigin = cart transform's authored origin
    interactionBox = configured box placed at:
        cartWorldOrigin + rotated(configured local offset)
    nearbyActors = living actors whose collision bodies intersect interactionBox
    attackers = nearby Team A actors
    defenders = nearby Team B actors
    net = max(0, count(attackers) - count(defenders))

    if cart is in an authored wait:
        hold
    else if net > 0:
        pushCount = min(net, configured_max_push_attackers)
        speedMetersPerSecond = pushCount * push_meters_per_second_per_attacker
        distanceThisTickMeters = speedMetersPerSecond / 60
        advance cart along its configured route by distanceThisTickMeters
    else if defenders is not empty:
        blocked = true
    else if attackers is not empty:
        blocked = true                      # equal counts: net zero
    else:
        apply the configured unattended-cart rule

    if overtime is active:
        if attackers is not empty:
            overtimeTicksRemaining = configuredOvertimeSeconds * 60
        else:
            overtimeTicksRemaining -= 1
            if overtimeTicksRemaining <= 0 and cart is not at finish:
                Team B wins
```

`configuredOvertimeSeconds` starts at 10 seconds (600 ticks) and is JSON-configurable. `pushCount` is the net surplus, capped by `payload.max_push_attackers` (64, i.e. every attacker). A defender in the box cancels one attacker but does not stop a living attacker in the box from refreshing overtime.

At 60 ticks per second and a 2.0 m/s rate, one net pusher moves the cart about **0.0333 m per tick** and ten net pushers about **0.333 m per tick**. The server stores overtime as an integer tick count; the HUD presents the remaining time in seconds. The per-net-pusher rate is not capped; the cart speed is a direct consequence of team play.

This is the behavior contract. The implemented state and its evidence are in
§0.12 and the Evidence contract; do not treat the pseudocode as a claim about
current code.

The cart cannot be damaged, destroyed, or repaired in v1.

Future designs may allow destruction, repairs, physical pushing, steering, and fully player-controlled vehicles.

## 6. Physical cart

The cart initially looks like a large, approximately 1-meter-tall box or simple bomb-carrying vehicle.

- Big enough to take cover behind while crouching or positioning.
- Not tall enough to fully conceal a standing player's head.
- Has working world collision.
- Players and NPCs can stand on top.
- The cart physically carries actors standing on it.
- Actors can shoot and fight while riding.
- Actors can jump off freely.
- No vehicle seats, driving interface, or attachments in v1.
- Movement and collision must behave consistently under server authority.

### Cart proximity indicator (client-side VFX)

The cart MUST present a cheap local "you are at the cart" visual. It is a
presentation aid only and MUST NOT affect gameplay.

- The check is **client-side and lazy**: a bounded distance test between the
  local player and the cart interaction box, run on the client's update. No
  server event, no replication, no network cost.
- When the local player is near the cart, the client spawns one green sphere
  per tick at the cart position.
- Color `(0, 255, 0)`, full green.
- Diameter **1.0** world unit, edge to edge.
- Start alpha **0.5**, end alpha **0.0**, linear over the lifetime.
- Lifetime **10 ticks** (~0.1667 s at 60 Hz), then it disappears.
- It rises **0.1 m per tick** (6.0 m/s) and is not affected by gravity.
- It MUST use the shared effect pool (`src/effects/effect-part.*`) so it
  allocates no memory per spawn, expires on its lifetime, and returns its slot
  to the free list for reuse. At most one live sphere per local player.
- If the client POV replay must show it, the spawn must go through the same
  effect event path; otherwise it is presentation-only and excluded from
  replay.

### Payload healing

Nearby friendly attackers receive healing from the cart. The earlier estimate of 20 HP to 100 HP in 10 seconds is superseded by the tick rule below.

**Starting rule:** Give a nearby friendly attacker 1 HP for every 10 server ticks. At 60 ticks per second, that is 6 HP per second, so going from 20 HP to 100 HP takes about 13⅓ seconds. Keep a fractional remainder between ticks so healing does not get lost to rounding, and never heal above the actor's normal maximum. This replaces the earlier 10-second estimate.

Whether defenders also receive payload healing remains undecided.

## 7. Tower map

**Direction:** Payload may use **any map** that authors the cart route, cart
origin, and team spawns. The tower is one strong idea; it is not a requirement.
A Payload map's exact visual description and final geometry must come from
building and playing a greybox.

### Greybox-first map method (MUST)

1. **Decide the fights first.** Write down the fights you want to have: the
   first contact, the choke, the high-ground fight, the last stand.
2. **Greybox only.** Place plain gray blocks for floors, walls, ramps, and
   cover. Do not texture or decorate yet.
3. **Author the cart route.** Walk the greybox with the intended route and
   place the route points/checkpoints against real geometry.
4. **Check the fights, sightlines, angles, and movement options.** Adjust the
   gray blocks until the intended fights and routes work.
5. **Only then replace gray with finished geometry**, keeping the tested route,
   cover, choke points, and movement choices.

This follows the project mapping philosophy in
[`mapping.md`](../../architecture/vision-mentality/mapping.md). A Payload map is
not accepted on looks before the greybox fights and the cart route have been
played.

### Environment inspiration — not a finished map description

A huge ascending tower with a central shaft/hole. The payload climbs toward the final destination and drops into the hole, detonating or otherwise completing the objective.

Visual influences:

- Silent Hill 2/3 and PS2-era graphics.
- Y2K / early internet / weirdcore.
- Serial Experiments Lain-inspired atmosphere.
- Dark gray, faded blue, muted green, brown, yellow.
- Cold, desaturated Midwestern winter atmosphere.
- Breakcore, jungle, drum-and-bass and rhythm-game influences.

### Geometry ideas — confirm through the map blockout

- The long, shallow ramp is the main map idea: about 100 m long with an incline around 30 degrees. The exact angle reference and dimensions need to be checked while making and playing the map.
- Use simple gray boxes to plan the route and fighting spaces first. Then replace or reshape those boxes into finished, freeform geometry that keeps the intended route, cover, choke points, and movement choices.
- Some spaces may be around 10m × 10m and larger fights around 30m × 30m; these are examples to guide the blockout, not limits on the final map.
- Very large ramps and slopes.
- Multiple levels, ledges and vertical routes.
- Potentially around 10 floors, but not finalized.
- Central open shaft for the final payload drop.
- Elevated positions for defenders to attack downward.
- Cover suitable for both gunfights and melee ambushes.
- Freeform geometry: rocks, spheres, cones, triangles and irregular surfaces, not exclusively rectangular rooms.

Avoid mandatory waiting mechanics such as elevators that players must wait for before progressing.

The environment should encourage creative movement without artificially restricting skilled players.

## 8. Spawning

- Team A has one fixed spawn location.
- Team B has one fixed spawn location.
- Spawn points do not advance with checkpoints in v1. This is confirmed by
  decision on 2026-11-29: no forward spawn and no cart-follow spawn; movement
  quality and team grouping decide the cart, not respawn position.
- Both teams instantly respawn after death: `respawn_seconds: 0.01` (one tick).
  This is a deliberate decision; the attacker-finish lever is the cart rule and
  team play, not a respawn delay.
- Suggested spawn protection: 60 server ticks.
- Players retain MiMITA's fast traversal mechanics.
- **Multiple spawns per team per map are later work.** One authored spawn per
  team is enough for v1 and is what the current map configs use. The data shape
  should stay list-friendly so a later version can pick among several spawns
  without changing the rule.

Spawn locations and protection should be editable in JSON.

## 9. Classes and actor presets

Players select classes without fixed class-count restrictions.

Initial proposed classes:

| Class | Weapons / identity |
|---|---|
| Scout | Revolver + shotgun, highly mobile |
| Soldier | Rocket launcher, rocket jumping |
| Demoman | Grenade launcher; possible sticky launcher |
| Heavy | Large machine gun, higher health and slower mobility |
| Melee fighter | Smash-inspired attacks, launches and combos |
| Sword fighter | Swordsword with Marth-inspired reach and movement |
| Chainsaw fighter | Extremely dangerous at close range, ambush-focused |

Some class definitions are still experimental.

Classes may share weapons or expose configurable loadout customization.

Avoid artificial class limits. Prefer inherent tradeoffs in movement, range, recoil, damage and positioning.

### Heavy machine gun

Sustained firing should naturally become harder to control because recoil accumulates.

A full team choosing Heavy should have exploitable weaknesses arising from the underlying gameplay, rather than being blocked by arbitrary class limits.

### Chainsaw

Possible sustained close-range damage of 10–30 per damage interval, subject to balancing.

Should feel dangerous and intimidating when an opponent is caught nearby, while allowing meaningful counterplay through positioning, anticipation or telegraphed attacks.

The exact damage interval and attack rules remain unresolved.

## 10. Combat rules

- Preserve MiMITA's existing shooting mechanics where practical.
- Weapon properties must support mode-specific overrides.
- Headshots enabled.
- Self-knockback and target-knockback enabled.
- Strong air control and movement.
- Fall damage disabled.
- Ragdolls enabled.
- Environmental/void kills enabled.
- Collision knockback permitted.
- Collision damage not required.
- Friendly fire is disabled in v1: attacks pass through teammates and deal no teammate damage. A possible later rule is 10% teammate damage, but that is not part of v1.

Melee should support powerful, visibly telegraphed attacks that can launch players away from the payload.

Knockback-caused environmental deaths should be credited to the responsible attacker where attribution is clear.

## 11. Movement

Preserve the character of MiMITA's fast movement:

- Dash and down-dash combinations.
- Air movement and directional control.
- Rocket jumping.
- Momentum preservation.
- Advanced movement techniques.
- High-speed traversal across the map.
- Movement speed, weight, and available movement options may differ by actor role/class. Roles should use the shared movement system with different presets, not separate movement code for each class.

Do not arbitrarily prevent players from reaching distant parts of the level.

The payload is the reason players need to return to the objective.

The mode should reward teamwork while providing readable teammate and objective information so players can understand the battle.

## 12. NPC behavior

NPC behavior and NPC movement are two different jobs:

- **Behavior chooses what the NPC is trying to do:** fight a visible enemy, defend a place, or help the team objective.
- **Movement works out how the NPC physically gets there:** choose a route, steer around walls, use ramps, and move using the same actor movement rules as players.

Payload needs both jobs to work together. For example, a Team A NPC may choose “help push the cart,” while the movement system finds a route to the cart. If an enemy attacks, behavior may choose “fight back”; after the threat is handled, it should return to helping with the cart. A Team B NPC may choose “block the cart” or “intercept attackers.” These priorities and when one interrupts another need their own detailed behavior rules.

**Current-code finding (updated 2026-11-29):** NPC combat, target selection,
state choice, navigation, and shared actor movement still have separate owners.
Payload now has `config/gamemodes/payload.json` and the roster resolves a
Payload role per actor (`npc.payload-role`), so the older statement that there
is no Payload NPC configuration is superseded. The role assignment and cart
goal exist; the full priority system (when combat interrupts travel and when
the NPC returns) is still the desired behavior described below and is not
proven.

### Payload contest role assignment (implemented 2026-11-29)

`assignPayloadRole` in `src/npc/npc-behavior-module.cpp` assigns every
attacker role 1 (push) and every defender role 3 (contest). There is no
push-cap slot split and no outside holding ring. Attackers are placed on a ring
at the cart hull (~1.2 m) and defenders on a ring at the interaction-box
mid-radius (~5.5 m), so both teams are inside the box and the cart is
contended. This is deliberate: the acceptance goal is a heavily contested
NPC-vs-NPC round where at least once the whole team is at the cart, not one
team parked outside.

### Movement technology requirements (2026-11-29)

Payload NPCs use the shared movement/traversal surface, not Payload-specific
movement code. **All of these are first-class, equivalent navigation options.**
None is a special case or a recovery-only trick; NPCs SHOULD combine them
continuously:

```text
walk = jump = fall off a ledge = rocket jump = bhop = air strafe =
down-dash onto a slope for speed = dash into a slope to launch =
run into another actor for bounce speed = wall jump/climb =
wall rocket jump
```

- **Bhop:** elite and ultra_elite hold the shared jump input (ultra longer);
  air strafe alternates the wish direction while airborne. The enable flag,
  start chance, and hold ticks live under `techniques.bhop.*` in
  `config/behavior-profiles.json`; the starting defaults are documented here,
  the JSON is authoritative.
- **Rocket jump:** a rise above jump + dash reach selects `RocketJump` when the
  loadout has a rocket-family weapon with ammo and HP meets
  `techniques.rocket_jump.min_health` (starting default 45). The launcher is
  equipped for the launch tick and the shared explosion applies the impulse. An
  eligible profile may also use the configured optional rocket jump as a
  first-class movement choice; do not gate the technique on the currently
  equipped weapon.
- **Slope launch:** surface-normal driven; the starting default accepts
  5-85 degree ramps, owned by `techniques.slope_launch.*`, and the lip is where
  the launch happens. Do not narrow the gate to a smaller range without a
  measured map-specific reason.
- **Wall traversal:** 90 degrees is a wall; contact restores abilities, so dash
  into/along the wall, jump, hold jump to chain, and rocket-jump off it.
- **Shortcuts:** prefer the short line over the long walk. The navigator
  heuristic is approved; full nav-graph capability edges are deferred (Section
  23).

Acceptance for the movement goal is event-based: `npc.movement-metric` counts
(bhop/dash/air-dash/down-dash), `npc.rocket-jump`, `npc.slope-launch`, and a
path-efficiency improvement when a shortcut exists. Every number in this
section is a starting default; the resolved values in
`config/behavior-profiles.json` (`skill_tiers` and `techniques`) and
`config/npc-difficulty.json` are authoritative and hot-reloaded. The decision
logic remains in C++.

Fill all unused combat slots with NPCs.

For example, one human joins a 24-actor match and the remaining 23 actors are NPCs.

### Team A NPC priorities

- Travel toward the payload.
- Push it whenever useful.
- Respond to immediate threats.
- Defend themselves and nearby teammates.
- Resume pushing after combat.
- Use their selected class's weapons and movement abilities.

### Team B NPC priorities

- Locate and intercept attackers.
- Contest the payload.
- Attack advancing enemies.
- Use elevated positions, cover and appropriate combat range.
- Prevent progress until the timer expires.

These are desired goals, not proof that the current NPC code performs them in Payload.

### Navigation and stuck recovery requirements

Payload NPCs must navigate the actual walkable 3D map, including long shallow ramps, vertical changes, narrow passages, corners, irregular triangle geometry, and routes around cover. “A path exists” is not enough: an NPC must be able to follow it using the movement abilities allowed by its role and the same collision and fixed-tick movement rules as other actors. A route that requires an unavailable jump, dash, or traversal ability is not a usable route for that actor.

Keep these jobs distinct when investigating a stuck NPC:

1. **Goal:** Did behavior choose the right cart, defense, or combat goal?
2. **Route:** Did navigation return a route that is reachable for this role?
3. **Steering:** Did local avoidance choose movement toward the next useful waypoint?
4. **Action:** Did combat, waiting, or another higher-priority behavior intentionally override travel?
5. **Physics:** Did shared movement and collision produce the requested movement?
6. **Progress:** Did the NPC make useful progress toward its current goal over time?

An NPC is not stuck just because it pauses for one tick or makes little progress while intentionally defending, fighting, waiting for the cart, or moving sideways to dodge. Treat it as stuck only when it has an active travel goal, is not intentionally waiting or fighting in place, and its net progress toward that goal stays below a configured threshold for a configured time window. Measure progress toward the goal, not only raw movement: circling, moving into a wall, or moving sideways forever is not success.

Desired bounded recovery outline (pseudocode, not a claim about current behavior):

```text
each server simulation tick:
    goal = current authoritative NPC behavior goal
    if goal is absent or NPC is intentionally waiting/fighting:
        clear or pause this goal's no-progress timer
        continue

    record progress toward goal over the configured observation window
    if progress is sufficient:
        clear stuck episode and continue following the route
        continue

    if no-progress duration is below stuck threshold:
        continue

    mark one stuck episode and try the next bounded recovery step:
        1. adjust local steering around the immediate obstacle
        2. try a different nearby direction or valid traversal action
        3. invalidate the failed route and request a new route
        4. choose a different reachable approach to the same goal
        5. if all attempts fail, report route failure and wait for a
           meaningful change before retrying

    never teleport, pass through solid geometry, repeat the same failed
    route/traversal forever, or silently discard the team objective
```

Recovery attempts must be bounded and observable. Record the actor, active goal, position, route/waypoint, role movement abilities, chosen recovery step, and whether useful progress resumed. If recovery fails, keep the objective available so behavior can choose another task or retry after the map, goal, or obstruction changes. A persistent failure should be diagnosable as goal selection, route construction, local steering, traversal, collision, actor crowding, or networking/state replication rather than appearing as an unexplained frozen NPC.

### Map-authored navigation hints — open design choice

Generic navigation should handle ordinary map geometry without requiring a designer to place escape points everywhere. A map-authored “go out this way” hint or recovery volume may help with a known trap, one-way route, or intentional choke, but it is not yet an established Entity Editor feature. **NEEDS_SPEC_DECISION:** decide whether the editor should support named navigation hints, what their volume and exit target mean, which NPC roles may use them, and how they are validated. If adopted, hints should guide route choice only when relevant; they must not teleport actors or replace normal collision and route validation. Keep this question linked to the Entity Editor and NPC movement specifications.

The map must be played with NPCs on routes that include ramps, narrow spaces, corners, dead ends, and the cart approach. Acceptance requires that NPCs reach the objective when a valid route exists, recover from a temporary obstruction without looping, and stop retrying/report a bounded failure when no valid route exists. Include cases where combat interrupts travel and the NPC resumes its previous objective afterward.

## 13. Team selection and spectators

Commands should include:

- `start payload`
- `team_list`
- `team_pick 1` — Team A
- `team_pick 2` — Team B

During intermission, team changes are unrestricted.

During an active round, changing teams should have an approximately 5-minute cooldown.

Admins/hosts may override that restriction.

Spectators should receive the necessary game state without simulating a combat actor or sending continuous player movement updates.

Connection keepalives and intentional spectator camera/control commands remain permitted.

## 14. Networking

The authoritative server handles:

- Phase timing and transitions.
- Payload position and movement.
- Objective progress.
- Contesting actors.
- Damage, knockback and kills.
- Checkpoints and overtime.
- NPC decisions and movement.
- Session statistics.

The server decides cart movement and all match results. Clients may ask to push, but the server checks the actor's team, collision body, and overlap with the configured interaction area before changing the cart.

Current implementation uses two replication paths:

- The cart body is a replicated kinematic `PhysicalEntity`; late joiners receive a spawn replay.
- Cart progress, contest counts, overtime ticks, cart state, and team HUD data travel in `DuelStatePacket` protocol 45.

This client/server rule also applies when one person plays alone on one computer: the game client still sends normal gameplay requests to a local server process, and that server still owns NPC decisions, navigation, movement, cart state, collision, and match results. There must not be a separate offline-only gameplay implementation whose rules differ from multiplayer. Clients may predict presentation where the general networking design permits it, but the server's accepted state is authoritative and is what clients render or reconcile to. See `../networking/networking.md` for the shared connection and authority contract.

### Host handoff and session statistics

The networking specification describes host migration as future work, not a working feature. Choosing the player with the lowest ping is not enough: the replacement host needs the server's current match state, including the tick, random state, actors, NPCs, game-mode state, score, timers, and pending events. The networking spec describes checkpoints and a possible handoff flow, but the current Payload spec must not promise that a match survives when its host closes the server.

Host migration is future work and is not a v1 requirement. If the server process closes, the match and its in-memory session statistics end and are discarded. Do not save Payload's round/session statistics through the generic persistent match-result path. If host migration is added later, deciding which match state and statistics transfer is part of that separate feature.

## 15. HUD and player information

The player should know:

- Where the payload is.
- Its progress toward the final objective.
- Whether it is advancing, blocked or rolling backward.
- How many attackers and defenders are nearby.
- Remaining round time and overtime status.
- Checkpoint locations.
- Where teammates are.
- Which enemies are visible or have revealed themselves.
- What class and weapon an enemy appears to be using.
- Whether shots and melee attacks are connecting.

Initial UI concepts:

- Payload locator visible through walls.
- Timer at the top of the screen.
- World-space glowing checkpoint markers.
- Cart progress and contesting status displayed on or near the cart.
- Tab-held scoreboard showing teams, kills and other statistics.

## 16. Presentation

Art direction: PS2 atmospheric environments combined with Melee-inspired combat readability and high-impact visual feedback.

- Strong character visibility against muted geometry.
- Preserve user-generated avatar appearances.
- Experiment with client-side lighting/contrast rather than mandatory body outlines.
- High-quality hit sparks and directional hit reactions.
- Strong weapon/arm animation and recoil.
- Relatively weak camera recoil.
- Knockback and movement effects.
- Optional small damage numbers.
- Blood, ragdolls and satisfying impacts.
- Clear audio for weapons, objective changes and combat.

Music and announcer/voice presentation require a separate specification.

Potential future work includes configurable procedural speech, including pitch, speed and volume.

## 17. JSON configuration

The game mode should be composed from reusable JSON-controlled systems:

- Match phases and timing.
- Team definitions.
- Actor and class presets.
- Loadouts and weapon overrides.
- Movement parameters.
- Damage and knockback.
- Presentation presets.
- Spawn points.
- Payload path and checkpoints.
- Map triggers and tick-scheduled events.
- NPC behavior configuration.
- HUD configuration.
- Cart origin and cart interaction-area shape, size, local offset, and rotation.

Presets should be reusable and versionable without rewriting unrelated modes.

Avoid one enormous weapon-definition file. Prefer independently managed weapon definitions, with game-mode-specific overrides.

The files listed by the JSON architecture document are a map of configuration families, not proof that Payload settings already have a loader. Before adding a setting, identify the active file and the code that reads it. Do not create a second copy of the same setting in both a map file and a game-mode file without deciding which one owns it.

### Current Payload JSON files

| File | Owner | Current keys |
|---|---|---|
| `config/gamemodes/payload.json` | Gamemode loader | `teams`, `spawn_groups`, `spawn_strategy`, `rounds`, `payload.*`, `npc_targeting`, `npc_travel`, `presentation` |
| `config/maps/payload1.json` | Map config loader | spawnpoint entities, `payload.cart_origin`, `cart_size`, `facing_mode`, `interaction_box`, `route[]` |
| `config/maps/payload2.json` | Map config loader | starting copy of Payload 1; needs map-specific authoring |
| `config/gui/gamemode-meta-gui.json` | GUI layout loader | `gamemodes.payload` HUD elements |
| `config/roles.json` | Role registry | `payload_attacker`, `payload_defender`, and class roles |
| `config/weaponsets.json` | Weapon set registry | `payload_*` sets |

## 18. Map-building philosophy

The tower ramp is the main Payload map idea, but this document does not pretend the finished map already exists. First build a simple blockout so people can try the route, fight around the choke point, and test whether the cart is fun to defend and push. Then replace the plain boxes with finished shapes while keeping the useful routes and fighting spaces.

The map should support fast movement and several ways to approach or leave the objective. A choke point can make a good fight, but the map should not force every player to stand still or wait for a lift. The map's JSON and Entity Editor should own editable map details such as spawn points and placed entities; the GLB should provide world geometry and visuals. See [`mapping.md`](../../architecture/vision-mentality/mapping.md) for the broader map-making philosophy and [`entity-editor.md`](../entity-editor/entity-editor.md) for map JSON and entity editing. The exact map route and final geometry need to come from building and playing the tower map.

## 19. Future mode scripts

**Long-term direction:** Let a creator write a Lua script for a game mode or a small game, and let that script call existing, approved game functions. The engine remains the owner of physics, movement, networking, damage, and other core rules. A script asks the engine to do supported actions; it does not become unrestricted access to the C++ engine or let a remote player run arbitrary code on the server.

JSON should continue to own simple data such as numbers, routes, timings, and lists. A script is for rules and sequences that are awkward to express as data alone. The game needs a defined safe script sandbox, an approved function list, server/client authority rules, error handling, and a way to stop a bad script. Those details belong in the separate [`Code Wrapper` specification](../code-wrapper/code-wrapper.md). Lua is the preferred direction expressed here, but the exact language and safe API still need design work. This is a future capability, not a Payload v1 requirement.

## 20. Payload v1 acceptance experience

A successful v1 should support this playable sequence:

1. Start Payload.
2. Join a team with `team_pick`.
3. Fill unused slots with NPCs.
4. Run a 30-second intermission.
5. Teleport both teams to their spawns.
6. Show synchronized 3, 2, 1, GO.
7. Release all actors on GO.
8. Start the round timer.
9. Attackers push the cart.
10. Defenders contest and fight.
11. The cart carries standing actors.
12. Players use their class weapons, movement and melee.
13. Killed actors instantly respawn.
14. NPCs independently perform meaningful offensive/defensive behavior.
15. Checkpoints award their configured time bonuses.
16. An unattended cart can roll backward.
17. Overtime works correctly.
18. Team A wins by delivering the cart or Team B wins by defending.
19. Results and session statistics display.
20. A new round begins automatically.

The same sequence should work in repeated tests without accumulating incorrect state or breaking existing MiMITA modes.

### Current acceptance status (2026-10-25)

- Implemented in code: start, roster, phases, countdown/GO, server timer, cart movement, contest, carry, class weapons, instant respawn, NPC cart objective, checkpoints, rollback, overtime, win/loss, results.
- Reproduced in runtime: cart config/spawn/push, late-join cart mirror, 23 remote NPCs with models loaded, Payload 2 map identity.
- Not yet accepted: NPC visual visibility, team-separated spawn clusters, remote damage-number visibility, decal-opacity parity, ragdoll appearance, Payload 2 content correctness, and the full 20-step sequence on one journal.
- The provided acceptance list is intentionally not marked fully passed until a human watches the sequence and the open defects in Section 0 are closed.

### Current acceptance status (2026-11-29, NPC vs NPC)

- **Proven:** the NPC game is heavily contested (up to 10 attackers and 10
  defenders in the box; 314-446 s of both-team box time), and the round
  terminates. Two generation-900 mimita-pipes rounds ended with
  `payload.overtime-expired` and `round.result` winner Defense (reason 3).
  Proofs `task-proof-b03a61010430`, `task-proof-fa01db187e68`.
- **Proven:** rocket jump is reachable in normal payload play (106-130
  `npc.rocket-jump` events per round) and every NPC emits the 1 Hz
  `npc.movement-metric` (bhop, dash, air-dash, down-dash counts).
- **Not accepted:** an attacker win. The cart peaked at 215.0 m of 787.34 m
  (27%); `payload.finished` has not been observed. The desired attacker-win
  behavior is unit coordination: attackers move as one group, kill or push the
  defenders off the cart, then keep pushing by staying near it.
- **Not accepted:** bhop/air-strafe speed gain (counts exist, gain is not
  measured) and slope launch (`npc.slope-launch` = 0 on mimita-pipes).
- **Not accepted:** "never take the long way" shortcut planning (climb/rocket
  are fallbacks, not planned shortcuts).
- Human visual acceptance of the full 20-step sequence is still outstanding and
  must be recorded separately from these runtime events.


## 21. Follow-up files to review

This is a review list, not a promise that every file must change. First find each feature's current owner. Edit a file only when it owns a rule Payload needs or when an audit finds a real gap.

### Specifications and configuration

| File | Why it is related | What to check |
|---|---|---|
| [`gamemodes.md`](gamemodes.md) | Shared match phases, teams, spawns, and mode-neutral NPC objectives. | Make Payload fit the shared mode system instead of adding a Payload-only branch for a reusable rule. |
| [`../../specs/networking/networking.md`](../../specs/networking/networking.md) | Server authority, state replication, disconnects, and host migration. | Find what match state is actually replicated and whether any host handoff exists. |
| [`../entity-editor/entity-editor.md`](../entity-editor/entity-editor.md) | Map JSON, placed entities, spawn points, and editing without rebuilding a GLB. | Decide where the cart origin, route, and interaction-area settings belong. |
| [`../../architecture/vision-mentality/mapping.md`](../../architecture/vision-mentality/mapping.md) | General map-making philosophy. | Explain the blockout-first, playtest, then detailed-geometry process for maps. |
| [`../npc-behavior/npc-behavior.md`](../npc-behavior/npc-behavior.md) | What an NPC decides to do. | Add objective goals such as push, block, defend, and return after a fight. |
| [`../../architecture/player-npc-systems/npc-movement.md`](../../architecture/player-npc-systems/npc-movement.md) and [`../movement/movement.md`](../movement/movement.md) | How an NPC follows a goal and which movement rules actors share. | Check routes over ramps, role-specific movement presets, and how movement stays shared with players. |
| [`../../architecture/collision/collision.md`](../../architecture/collision/collision.md) | World and actor collision ownership. | Find the reusable way to test whether an actor overlaps the cart area. |
| [`../../architecture/json-configuration/json-configuration.md`](../../architecture/json-configuration/json-configuration.md) and [`../config-load/config.load.md`](../config-load/config.load.md) | Where JSON settings live and how they are loaded. | Confirm the real loader before naming or adding a Payload configuration file. |
| [`../code-wrapper/code-wrapper.md`](../code-wrapper/code-wrapper.md) | Long-term scripted game modes. | Specify the safe Lua sandbox, approved engine functions, and server/client rules. |
| [`../vehicles/vehicles.md`](../vehicles/vehicles.md) | Future drivable Payload and reusable vehicles. | Keep v1's route-following cart separate from later driving and vehicle work. |
| [`../weapons/weapons.md`](../weapons/weapons.md), `config/weapons.json`, and `config/weaponcollisions.json` | Class weapons, weapon overrides, and collision configuration examples. | Keep shared weapon rules reusable and investigate how to organize definitions without expanding one huge file. |
| [`../gui/guiv2.md`](../gui/guiv2.md), [`../gui/gui-general.md`](../gui/gui-general.md), and `config/gui/hud.json` | HUD ownership and editable player information. | Find which HUD file is actually active before changing Payload's display. |
| [`../live-voice-generation/live-voice-generation.md`](../live-voice-generation/live-voice-generation.md) | Voice and announcer features. | Keep voice generation in its own system and link to it from Payload. |

The router mentions `docs/specs/gui/gui.md`, but that exact file is not present in this checkout. The current GUI documents found during this review are `guiv2.md` and `gui-general.md`.

### Code owners to inspect before implementation

| File or group | Current job | Payload question |
|---|---|---|
| `src/network/server-gamemode.cpp` and `src/network/server-gamemode.h` | Runs the server's shared game-mode lifecycle and current TeamBrain updates. | Where should server-owned cart route, phase, checkpoint, and result state live? |
| `src/network/server-npcs.cpp` | Connects NPCs to the authoritative server. | How are Payload NPCs spawned and given the correct team and role? |
| `src/network/community-match-client.h` and `src/network/community-match-client.cpp` | Carry and apply current replicated objective state. | Can the existing generic objective state describe a moving cart, or does it need a general extension? |
| `src/npc/team-brain.cpp` and `src/npc/team-brain.h` | Shares team information and chooses team-level objective/focus positions. | Can the general team planner support a moving Payload objective and different attacker/defender jobs? |
| `src/npc/npc.cpp`, `src/npc/npc-state-machine.cpp`, `src/npc/npc-states.cpp`, and `src/npc/npc-combat.cpp` | Builds NPC senses, selects actions, and uses the shared combat rules. | How should objective work pause for danger and resume afterward? |
| `src/npc/npc-targeting.cpp`, `src/npc/npc-navigation.cpp`, `src/npc/npc-navigator.cpp`, `src/npc/npc-nav-request.cpp`, `src/npc/recast-navigation.cpp`, and `src/npc/npc-traversal.cpp` | Finds targets and routes, avoids obstacles, and performs traversal. | Can NPCs reach the cart across the tower's ramps and alternate paths? |
| `src/physics/movement/actor-pair-collision.cpp` and the shared actor movement code | Resolves physical contact between actors and their movement. | Which existing collision query can test cart-area overlap without making a duplicate hot-loop system? |

### Current-code reuse audit (source inspection, 2026-10-22)

This is a source-level ownership audit, not proof of live Payload behavior. The references below show current code paths and reusable pieces; runtime integration and gameplay still need verification.

| Existing owner | Reusable foundation | Current gap and work Payload needs |
|---|---|---|
| `src/network/server-gamemode.cpp` (`serverGamemodeTick`, `serverGamemodeState`) and `src/network/server-gamemode.h` | The server already owns the fixed-tick game-mode lifecycle, phases, round state, and team statistics. Use this authoritative lifecycle and its existing state owner. | Generic match-time expiry currently transitions to results. Payload needs its own overtime decision, route/checkpoint progress, contest and push calculation, and finish result, integrated through the shared mode owner. Do not create a second independent match loop. |
| `src/gamemode/gamemode.cpp`, `src/gamemode/gamemode.h`, and `src/game/objective-state.*` | Game-mode JSON already loads shared time and objective definitions; the generic objective state and replication envelope can inform a Payload extension. | The objective kind parser currently recognizes Bomb only, and the objective self-test expects `payload` to resolve to None. The generic objective does not contain route progress, push/block state, checkpoints, or Payload overtime. Add a deliberate shared objective contract before extending packets or adding a Payload-specific state path. |
| `src/gamemode/map-config.*` | `MapConfigRegistry` loads, saves, and reloads map JSON. Map entities already have positions and sizes. Reuse this established map-data owner if cart placement and route belong to map data. | `mapEntityContainsPoint` checks a point against an axis-aligned box or radius; it does not check an actor collision body against a rotated box. The current map entity shape has no cart origin/route/interaction offset contract. Add the needed schema and a suitable overlap query, or select another single owner. |
| `src/physics/physical-entity.h`, `src/physics/physical-entity.cpp`, `src/network/physical-entity-replication.cpp`, and `src/network/multiplayer-physical-entities.cpp` | `PhysicalEntitySystem` supports kinematic entities, collision geometry, and moving them. Existing moving-entity behavior includes actor support/carrying, and physical-entity replication already exists. This is the strongest candidate for the cart's physical body and server-authored movement. | It is not yet wired to Payload route/configuration, objective phase/results, or cart interaction rules. Verify dedicated/listen-server creation and replication ownership before using it as the cart implementation. Its source self-test is not live-game proof. |
| `src/npc/team-brain.*`, `src/network/server-gamemode.cpp`, and `src/npc/npc-*` | TeamBrain shares team information and supports coordinated objective/focus choices; NPC behavior and navigation already have separate owners. Reuse those decision and movement systems. | Current game-mode context supplies bomb/site information, not a moving cart target or push/contest roles. Provide a moving cart objective to the shared planner, define attacker/defender priorities, and ensure NPCs resume their objective after combat. Route following over real tower geometry needs map playtesting. |
| `src/network/server-gamemode.cpp` and `src/persistence/persistence-queue.cpp` | Current team/kill session values live in server game-mode state, which matches Payload's v1 process-only statistics. | Generic match completion also emits a persistent match result and queues a persistence save. Payload's temporary round/session counters must not be sent through that path. On server process shutdown, v1 state is discarded; host migration remains future work. |
| `src/network/packets.h` and `src/network/server-gamemode.cpp` objective replication | Existing objective state already carries a position and basic status, which may be enough to avoid inventing a wholly separate cart presentation protocol. | It has no confirmed Payload contract for route progress, checkpoint, overtime, contested state, or display data. First list the client-visible fields required by the HUD and interpolation, then inspect packet size limits and serialization before changing packet layouts. |

### Payload-specific implementation work identified by the audit

1. Add Payload configuration through the confirmed game-mode or map-data loader, with one owner for cart origin, route/checkpoints, interaction-box dimensions/offset/rotation, push rate, cap, overtime duration, and unattended-cart behavior.
2. Advance the cart only on the server's fixed 60 Hz tick. Count living Team A and Team B actor collision bodies intersecting the transformed box. One defender sets cart speed to zero. Otherwise, attackers produce `min(attackerCount, 6) * 0.2 m/s`, capped at `1.2 m/s`; convert that speed to distance per tick by dividing by 60.
3. Keep overtime presence separate from motion: each tick with at least one living Team A actor in the box resets the configured countdown, even while a defender contests. With no Team A actor in the box, decrement by one tick. Finish wins for Team A; expiry wins for Team B.
4. Decide and document the replicated cart state needed by clients, then reuse or extend the existing objective/physical-entity replication after packet size and receive/apply paths are traced.
5. Feed the current cart position and team-specific jobs to NPC planning. Keep behavior choices in NPC behavior and route following/traversal in NPC movement/navigation; do not duplicate navigation in Payload code.
6. Keep v1 statistics in server process memory and keep them out of the persistent match-result path. A server shutdown ends the match and discards those values.

`config/gamemodes/payload.json`, `config/maps/payload1.json`, and `config/maps/payload2.json` now exist and are loaded by the shared gamemode/map-config owners. Payload-specific behavior still belongs in those shared owners; do not add a parallel cart/map loader. See Section 0 for the current implementation handoff.

---

## 22. Handoff checklist — next implementation pass

### P0 — NPCs are still reported invisible

Acceptance: a human stands in each team spawn area and sees allied and enemy NPCs at the expected positions.

Investigate with:

- `client.npc.viewport-window` (`remote_npcs`, `alive`, `model_loaded`, `in_view`, map, camera, sample NPC).
- A one-time `renderNetworkPlayer` submission log with modelLoaded, part-mesh count, position, camera distance.
- Snapshot membership if `remote_npcs` is lower than the server roster.

Do not assume the model is missing. Current evidence shows 23 remote NPCs and 23 models loaded.

### P0 — Team A and Team B spawn separation

Acceptance: attacker and defender NPC clusters are separated by the authored spawn groups; no actor with a valid team falls back to the shared anchor.

Add diagnostics to `gamemodeSpawnPoint`/`gamemodeSpawnPointForActor`:

- actor id, role, resolved team
- spawn group
- candidate count
- chosen position
- fallback reason

Add a Payload spawn selftest using the real mode and map JSON. Do not add mode-name branches.

### P1 — Payload path authoring for Payload 2

- Re-author `config/maps/payload2.json` against Payload 2 geometry.
- Verify `cart_origin`, `cart_size`, `facing_mode`, interaction box, and every route point.
- Add route points through the map editor and save them to JSON.
- Keep route points visible in the editor.

### P1 — GLB object editing persistence

- Persist selected GLB object transforms as map JSON overrides.
- Add duplicate/cut/delete/paste coverage.
- Keep using `buildCollisionMeshFromRenderMesh` and `buildCollisionChunks`; do not add a second GLB collision path.

### P1 — Remote damage and opacity visual acceptance

- Observe AI-vs-AI and remote-player-vs-AI hits.
- Confirm damage numbers appear for hits the local player did not fire.
- Compare NPC and player decal opacity at the same distance and weapon.

### P2 — Dev-loop launch reliability

The dev loop entered `launch_failed` with `server_build_identity`; manual server startup worked. Fix the preflight/identity path before using the dev loop as the only runtime evidence source.

### P2 — Full acceptance run

Run Section 20 end to end on the requested map, one journal, and record:

- requested map vs server map vs client map
- red/blue team rosters
- spawn cluster positions
- cart route completion or overtime result
- NPC visibility and combat behavior
- human visual acceptance

---

## Future features explicitly excluded from the initial playable version

- Player-controlled driving.
- Freely physics-pushed carts.
- Cart destruction and repairs.
- Fully simulated wheels and suspension.
- Multiple drivable vehicle types.
- Extensive dynamic world destruction.
- Advanced presentation systems not required for v1.
- Automatic host migration, unless a working reusable system already exists.

These remain documented future goals rather than being discarded.

**Specification status:** Gameplay direction established. Exact formulas, implementation ownership, JSON schemas, numerical defaults, map dimensions, and tests still require engineering refinement. This document records desired behavior and research needs; it does not claim these features already exist.

## Map presentation direction — 2026-11-28

> “paload map texturing”
>
> “i want a longer map with a lot of parts to the map”

Interpretation: Payload's long-form route should receive a deliberate texture and visual pass, with distinct readable areas across multiple map sections. Texture work must preserve objective visibility, route readability, and the existing payload gameplay contract. The note does not choose an art style, specific assets, or a final round duration; those remain authored-map decisions.

## 23. Decision log

### 2026-12-06 - Cart position is the NPC home target; combat is local

- **Decision:** every living payload NPC seeks the cart's current position as its
  home target with a nominal 0.0001 m epsilon. Normal actor collision and
  actor-actor contact resolve the crowd; there is no special press force, ring
  slot, or second crowd system. Combat is local to the cart level and engage
  leash. All defenders contest; no path-guard split. Off-level NPCs do not
  fight; they return via the authored route and the existing movement
  techniques. This supersedes the 2026-12-04 defender guard-plan decision and
  the 0.12/0.13 ring/guard text.
- **Rationale:** run `20261205_235042` shows 20/24 NPCs 15-59 m below the cart
  even though Recast returns complete 380-412 m routes from the ground to the
  cart. The failure is X/Y-only target selection (a visible target or a
  remembered target within 25 m of the cart counts as near) plus an attacker
  ring 1.2 m inside the 10 x 9 cart hull. The user wants the cart position to be
  the home target and physics to resolve the crowd, with NPCs still able to
  shoot and dodge.
- **Reference:** user context `ctx-ebdc649f8ee8`; issues
  `issue-676d43d88c5a` (behavior), `issue-a2f28921218c` (navigation),
  `issue-5fb78b510bba` (vertical arrival).
- **Acceptance:** 0.14 event contract; no off-level `KillTarget`/`FocusTarget`;
  at least 90% of living NPCs in the cart height band in a 60 s window; no NPC
  stationary under the cart for more than 5 s; both teams contest the box.

### 2026-12-04 - Defenders guard the derived path, not authored points — SUPERSEDED 2026-12-06

Status: superseded by the 2026-12-06 decision above. Retained as history; the
1-2 path guards and the "real target releases the hold" rule are not the current
contract.

- **Decision:** payload defenders are cart-first but guard the approach path.
  All but at most two living defenders contest the cart; one or two hold
  navmesh-derived path anchors. The guard anchors are derived at runtime from
  the navmesh, cart route, collision, and living attackers. No map authoring,
  choke markers, or per-map entity additions. Arrival is the 3D cart
  interaction box; the Counter-Strike terrorist objective-rush lock does not
  apply to payload defenders.
- **Rationale:** every defender currently paths to a ring at the cart's Z, and
  `at_objective` is horizontal-only; the last run marked 38 samples as at the
  cart while 15.6-19.0 m below it. The user requires a generic solution that
  works on any map made of any blocks without extra authoring.
- **Reference:** user chat `ctx-5d54e980011d` follow-up, spec sections 0.13 and
  0.12, runs `20261204_033731` / `20261204_033354`.
- **Acceptance:** `payload.defense-plan` anchors without map changes, no
  horizontal-only arrival, cart still advances, defenders hold approach anchors.

### 2026-11-29 - Cart contest is a net push

- **Decision:** cart speed uses `net = max(0, attackers - defenders)`; each
  defender cancels one attacker. 10 attackers + 10 defenders = no movement;
  10 attackers + 9 defenders = one net pusher forward. Every attacker counts
  (`max_push_attackers` 64, no six-pusher cap). Every defender is assigned to
  contest the cart box.
- **Rationale:** the user wants a heavily contested NPC-vs-NPC round where both
  teams are at the cart, not one team parked outside or a single defender
  freezing it. The net rule makes the contest readable and keeps a surplus push
  meaningful.
- **Reference:** user chat `ctx-27e7bbfa2b50`, issue `issue-1d1b9c62ac08`.
- **Acceptance:** `payload.team-metrics` shows both-team occupancy, blocked
  meters/seconds, max attackers/defenders; the round ends by
  `payload.finished` or `payload.overtime-expired`.

### 2026-11-29 - Respawn stays instant (0.01 s)

- **Decision:** keep `respawn_seconds: 0.01` (one tick) for all payload teams.
  Do not add a respawn-delay window as the attacker-finish lever.
- **Rationale:** instant respawn is the mode's design and the user explicitly
  kept it. The consequence is recorded: with instant respawn both teams are
  almost always in the box, so net-positive time is small and the cart advances
  slowly. The attacker-finish lever is team play and the cart rule, not respawn
  timing.
- **Reference:** user chat `ctx-5e6c4f079d7b`, issue `issue-1d1b9c62ac08`.

### 2026-11-29 - Attacker win is unit coordination

- **Decision:** the desired attacker-win behavior is that attackers coordinate
  and move as one unit: kill or push the defenders off the cart, then keep
  pushing by staying near it. The proof is `payload.finished` with a sustained
  window where `attackers > defenders` and `pushed_meters` rises; not a single
  lucky sample.
- **Rationale:** the user defined the win as team play, not a cart-speed
  trick. The cart rule is already net-based; the missing behavior is the
  coordinated clear-and-hold.
- **Reference:** user chat `ctx-56c118a75e74`, issue `issue-1d1b9c62ac08`.
- **Acceptance:** `payload.finished` + `payload.team-metrics` net-positive
  window + `max_attacker_absent_seconds <= 10 s` during the push.

### 2026-11-29 - Proof goals for NPC-vs-NPC payload

- **Decision:** the mode is accepted only when events prove: (1) attackers can
  win by `payload.finished`, (2) defenders can win by
  `payload.overtime-expired` + `round.result`, (3) `npc.rocket-jump` fires in
  payload play, (4) bhop and air strafe add measurable speed, and (5) NPCs take
  a vertical shortcut rather than a long walk when one exists
  (path-efficiency improvement).
- **Rationale:** the user asked to prove each branch rather than infer it from
  code. Counts alone are not "fun"; pair movement with contest and cart
  progress.
- **Reference:** user chat `ctx-5e6c4f079d7b`, `ctx-27e7bbfa2b50`, issue
  `issue-1d1b9c62ac08`.
- **Current status:** (2) and (3) proven (proofs `task-proof-b03a61010430`,
  `task-proof-fa01db187e68`); (1), (4), (5) not proven.

### 2026-11-29 - No cart speed cap, no push cap

- **Decision:** `max_cart_speed` is effectively unlimited (999,999 m/s); the
  base per-attacker push value stays as configured; there is no maximum number
  of pushers. Cart speed is purely `net * base_push_value`, so the outcome
  depends on how many attackers and defenders are at the cart, i.e. on team
  play. Teams must move as a unit to move the cart meaningfully.
- **Rationale:** the user wants the cart speed to be a direct consequence of
  the contest, not an artificial throttle. A cap would hide the team-play
  outcome.
- **Reference:** user chat `ctx-7a75457a993b`, issue `issue-1d1b9c62ac08`.
- **Consequence:** with instant respawn and both teams at the cart, net-positive
  time is small; an attacker win requires the attackers to actually clear the
  box as a unit. That is a team-play proof, not a cart-cap tuning knob.

### 2026-11-29 - Ramps, walls, and ability reset on world contact

- **Decision:** any slope angle is valid movement geometry: 5-85 degrees is a
  ramp; 90 degrees is a wall. NPCs (and players) may dash into or along a wall,
  jump on it, and use the shared "touched world" ability reset to chain jumps
  and climb it. Rocket-jumping off a wall is legal. Slope launch uses the
  surface normal, not a fixed 23-degree floor.
- **Rationale:** the user wants all movement tech to be legal and combinable:
  dash, wall jump, wall climb, rocket jump, air strafe, bhop, slope launch.
- **Reference:** user chat `ctx-7a75457a993b`, issue `issue-1d1b9c62ac08`.
- **Implementation note:** the exact ability-reset rule (which touches refresh
  which abilities and on what cooldown) belongs to the shared movement spec;
  Payload only requires that the tech is allowed and measurable. The 5-85
  degree gate and capsule-height normal query are implemented and slope launch
  is proven (129 events, gen 921); wall jump/climb and wall rocket jump remain
  open, not part of the current build.

### 2026-11-29 - All movement options are equal and combined

- **Decision:** walk, jump, falling off a ledge, rocket jump, bhop, air strafe,
  down-dash onto a slope for speed, running into another actor for bounce speed,
  dashing into a slope to launch, wall jump/climb, and wall rocket jump are all
  valid, first-class navigation options. NPCs SHOULD combine and use them
  constantly; none is a special case or a recovery-only trick.
- **Rationale:** the user's movement goal is that NPCs navigate like a skilled
  human, choosing whichever option gets them to the objective.
- **Reference:** user chat `ctx-56c118a75e74`, issue `issue-1d1b9c62ac08`.
- **Acceptance:** `npc.movement-metric` shows the mix (bhop/dash/air-dash/
  down-dash counts), `npc.rocket-jump` and `npc.slope-launch` fire, and
  `life_path_efficiency` improves when a shortcut exists.

### 2026-11-29 - Shortcuts are preferred over long walks

- **Decision:** when a vertical shortcut (climb step, rocket jump, wall climb)
  reaches the goal faster than the planned walk, the NPC SHOULD take the
  shortcut. The first implementation is the navigator heuristic: if the planned
  walk is >1.6x the direct distance and the goal is above jump reach, take the
  climb/rocket step. Full nav-graph capability edges are deferred.
- **Reference:** user chat `ctx-7a75457a993b`, `ctx-56c118a75e74`, issue
  `issue-1d1b9c62ac08`.
- **Acceptance:** `life_path_efficiency` improves, `npc.climb-step` /
  `npc.rocket-jump` fire on the long-detour case, and the cart is reached
  faster.

### 2026-11-29 - Cart proximity indicator VFX

- **Decision:** a client-side green sphere: (0,255,0), 1.0 diameter, alpha 0.5
  to 0.0, 10 tick lifetime, rises 0.1 m/tick, lazy local distance check, shared
  effect pool, no replication.
- **Reference:** user chat `ctx-7a75457a993b`.
- **Acceptance:** a pinned client journal/visual shows the sphere only when the
  local player is near the cart; it lives 10 ticks, fades 0.5 -> 0.0, and adds
  no server event or network traffic.

### 2026-11-29 - Fixed spawns; movement and team grouping decide the cart

- **Decision:** both teams keep fixed spawns. There is no forward spawn and no
  spawn that advances with the cart. The attacker win is a movement/outplay
  outcome: NPC movement must be good enough to clear the box as a unit and
  punish a team that is not grouped (position/size mismatch).
- **Rationale:** user decision on 2026-11-29 (question answer), recorded here
  because chat is transient. The spawn rule stays v1; the improvement target is
  NPC movement quality and team coordination.
- **Reference:** issue `issue-1d1b9c62ac08`.
- **Acceptance:** `payload.finished` with fixed spawns, driven by movement and
  grouped play. If movement cannot make it reachable, edit route length or
  round time, never the spawn.

### 2026-11-29 - Open decisions

Open decisions stay in the spec. Agents MUST surface them whenever the spec is
read, discussed, or changed, and resolve them in the spec, not in chat.

1. **Attacker-win proof — fixed spawns, movement and outplay decide it.**
   Resolved by the user: both teams keep **fixed spawns** (no forward spawn, no
   spawn that advances with the cart). The attacker win must come from better
   NPC movement, outplays, and punishing a team that is not grouped: if your
   team is not with you, you lose the cart. Gen-911 run `20261129_231318`
   (shortcut heuristic, 137 rocket jumps, 218 climb steps) reached 287.8 m
   before the defender overtime win. The remaining proof is movement quality
   and coordination, not the spawn rule. If movement cannot make it reachable,
   the spec edit is route length or round time, never the spawn.
2. **Movement-tech ownership and exact inputs.** Slope/wall/ability-reset and
   bhop/air-strafe gain must be written into the shared movement/NPC movement
   spec with their own events before implementation; Payload references them.
3. **Shortcut stage 2.** Full nav-graph capability edges (dash/climb/rocket/
   slope costs) change `NavCapability` in `src/npc/npc-surface.h` (fanout 100)
   and need review. Stage 1 (the heuristic) is approved and is the first proof;
   stage 2 is deferred, not required for the current behavior.

## 24. History: attempts and related regressions

Standard: `docs/specs/README.md`. The proof events are in the Evidence contract
above.

### Confirmed regressions and lessons

- `issue-1d1b9c62ac08` - NPCs fall through the world / below-map respawns.
  Lesson: do not claim "no falls" from one short sample; keep the pinned run
  and the event count.
- `docs/regressions/collisions/source-air-movement-REG-2026-09-22.md` - air
  movement behavior is easy to regress; air strafe/bhop changes must be
  measured, not assumed.
- `docs/regressions/collisions/npc-wall-containment-REG-2026-11-03.md` - wall
  and containment behavior must stay bounded; wall climbing must not become
  tunneling.
- `docs/regressions/dev-loop/game-dll-link-loses-translation-units-REG-2026-11-27.md`
  - mixed struct layouts in one DLL caused a wild-read crash. Lesson: a
  header-only layout edit must invalidate dependent TUs; a clean rebuild is the
  first discriminator.

### Tried and did not work

- **0.2 m/s per attacker with a six-pusher cap and "any defender freezes the
  cart".** Reason: a contested round became a permanent stalemate (160.7 m of
  787.34 m in 480 s, no `payload.finished`/`payload.overtime-expired`) and the
  cap hid team play.
- **A defender-only outside holding ring.** Reason: defenders never contested
  the box (max_defenders 2, blocked_meters 23 m).
- **Rocket jump gated on the currently equipped weapon.** Reason: payload NPCs
  hold a revolver/shotgun, so `npc.rocket-jump` was 0 in every run.
- **Bhop gated on `skill_tier == "elite"`.** Reason: payload uses
  `ultra_elite`, so payload NPCs never bhopped.
- **Movement metric gated to `fun_cs_rush*`.** Reason: no payload movement
  evidence at all.
- **Slope gate 23-63 degrees.** Reason: mimita-pipes route ramps are 14-18
  degrees, so `npc.slope-launch` was 0.
- **Climb/rocket only after a failed plan.** Reason: the NPC walks the long way
  when a plan exists; that is the shortcut gap.
- **Spawn inside the cart / 34.5 m above the floor.** Reason: payload1 roster
  spawns free-fell about 1150 units; fixed by the safe-spawn ground snap
  (`npc.spawn.grounded`).

These are historical constraints, not current tuning rules. New code must not
repeat them: bhop applies to `ultra_elite`, rocket jump equips the launcher,
the slope gate stays at the configured starting range, and the movement metric
covers every profile. The numeric values behind those rules live in
`config/behavior-profiles.json` and `config/npc-difficulty.json`.

### Currently working (with evidence)

- **Off-level fire gate and latched Return (gen 1060, run `20261206_050735`).**
  Generation 1060, `mimita-pipes`, 24 NPCs, visible. 5 `npc.shot` total (previous
  run `20261206_015110_01`: 711, of which 711/788 were from >2 m below the cart).
  Every `npc.fire-gate` allow sample had `in_volume=true`, self level delta within
  the 2 m band, and target cart distance <= 15.3 m; denials were self_off_level
  74, target_off_level 56, self_out_of_leash 17, target_out_of_leash 1, no_los 4.
  `payload.npc-return` was 149 starts / 126 clean `arrived` ends / 34 timeout
  re-plans over the run versus 378/379 toggles in the previous run, so Return is
  latched. This proves slices A-B. Occupancy is still open: `payload.npc-home`
  in_volume 4.4%, last `payload.cart-trace` 1/24 in volume, 21/24 returning,
  level-delta median -9.6 m, with 351 `npc.stuck-episode`. Run identity:
  request `build-request-7ac786927a19`, attempt
  `game-dll-20261206T044829718243Z-0092ff`, DLL SHA
  `3bff71e20f2e728fc84dcb2e781380f3aed76a16c00930a1791f9c92e118f96d`.

- Net push + all-team contest: generation 900, runs `20261129_203806` and
  `20261129_205522`; up to 10 attackers and 10 defenders in the box, 314-446 s
  of both-team box time.
- Defender win by overtime hold: `payload.overtime-expired` + `round.result`
  winner Defense in both runs; proof `task-proof-b03a61010430`.
- Rocket jump in payload: 106 events (gen 897, run `20261129_200150`) and 130
  (gen 900); proof `task-proof-fa01db187e68`.
- Movement metric for every NPC: 11,047 samples in the gen-897 run; example
  actor 100013 with 1424 dashes, 316 air dashes, 155 down dashes, 185 jumps,
  43 bhops.
- Cart ground snap: 23 `npc.spawn.grounded` events on payload1 (gen 885).
- Shortcut heuristic: gen-911 run `20261129_231318` logged 218 `npc.climb-step`
  and 137 `npc.rocket-jump` (vs 3 and 26 early in the 897 round) and moved the
  cart to 287.8 m of 787.34 m, up from 215.0 m. The round still ended with
  `payload.overtime-expired` (defense). No crash; 1 below-map respawn.
- Slope launch: **proven on gen 921** (run `20261130_023010`): 129
  `npc.slope-launch` events on mimita-pipes. The blocker was the capsule-relative
  search distance, not the angle gate; see the probe result below.
- Wall jump: gen-926 run `20261130_053624` logged **352 `npc.wall-jump`**
  events after allowing wall jumps while routing and skipping the recovery-hop
  cooldown for climbable walls.
- Movement tech mix, same run: `npc.slope-launch` **487**, `npc.rocket-jump`
  **141**, cart peak **319 m** of 787.34 m.
- Measured gain fields: `air_strafe_gain_mps` present in 10,003 of 11,121
  samples (max 182.2), `bhop_gain_mps` in 968 samples (max 40.1). These include
  external impulses (rocket/explosion), so they are an upper bound, not a pure
  input-gain number.
- Cart VFX: implemented client-side (gen 911); not visually verified.
- Payload attacker objective lock (gen 930/935): attackers now group at the
  cart. Gen-935 run `20261130_063439` pushed 89 -> 293 m in 60 s with
  `max_attackers` 8, so the lock works. **But the defenders never contested:**
  every defender stayed at the authored spawn (`-120, 215, 903`), `defenders`
  was 0 for the whole round, 802 `npc.stuck-episode` and 526
  `npc.movement-progress-failed`; no deaths. The run is therefore an
  uncontested push, not a valid attacker-win proof, and it had no
  `payload.finished`/`payload.overtime-expired` before the 12-minute stop.

### New blocker: payload defenders stuck at spawn

On gen 935 the defender roster is alive at 100 HP on the authored spawn but does
not path to the cart. This is a navigation/stuck defect (not the attacker
lock): 802 stuck episodes with no deaths, defenders 0 in the box. It must be
fixed before the attacker-win proof is meaningful. Next diagnostic: check
`npc.nav-plan-failed`, the Recast start/end polygon for the defender spawn to
the cart, and bisect the gen-900 -> gen-935 navigation changes (shortcut
heuristic, wall jump, objective lock) for the defender path.

### Open gaps

- **Final arrival/occupancy (gen 1060, run `20261206_050735`).** With the fire
  gate and Return latch active, only 1/24 NPCs were in the cart volume at tick
  11456; 21/24 were returning, level-delta median -9.6 m, and 351
  `npc.stuck-episode` occurred. The authored route brings NPCs beside the cart,
  but the final vertical approach to the cart surface does not complete. This is
  the next slice (D/E): a near-cart rendezvous at the reachable cart surface plus
  path-progress/reversal/corner-stuck telemetry and an unstick loop. It is not a
  fire or Return regression.
- **Target selection still global until slice C.** `npc.target-changed` reasons
  were squad_focus 1089, retaliation 61, module_scored 13; the proposed
  `server-npcs.cpp` filter (`proposal-015c3554fadc`) keeps the chosen target
  within the cart leash/band. One spawn-phase `KillTarget` occurred while
  `objective_known=false`; suppression until the payload objective is known
  should accompany slice C.
- **Client join on the 24-actor launch mode 79.** Two gen-1060 attempts failed
  readiness (one client ACCESS_VIOLATION after first frame, one stuck join with
  `local_player_id=0`), while launch mode 33 joined. Route to `client-perf`.


- **Defenders stuck at spawn (gen 935, blocker).** Every defender stayed at
  `-120, 215, 903` with 100 HP; `defenders` was 0 all round, 802
  `npc.stuck-episode`, 526 `npc.movement-progress-failed`, no deaths. The
  attacker push was therefore uncontested and is not a valid attacker-win
  proof. Fix the defender path before re-running the proof.
- Attacker win (`payload.finished`) - see Section 23 open decision 1. Cart peak
  is 319 m; the attackers group now (gen-935 `max_attackers` 8) but the defender
  blocker above invalidates the contest.
- Air-strafe/bhop gain needs an **impulse-excluded** metric: the current fields
  include rocket/explosion speed, so a 182 m/s "air gain" is not strafing.
- Wall rocket jump - wall jumps work (352 events), but a rocket jump aimed
  specifically off a wall is not separately proven.
- Falls regressed on gen 926: 8 `npc.below-map.respawned` (vs 0-1 before) as
  wall jumps/slope launches throw actors off edges. Watch the rate.
- Shortcut preference - see Section 23 open decision 3.
- Remove the bounded `npc.slope-probe` now that slope launch is proven.
- Human visual acceptance of the full 20-step sequence and the cart VFX.

### 2026-11-30 - Slope launch proven (capsule-height query)

The early probe (gen 914) sampled almost nothing because the slope normal query
searched only 1.5 m below the capsule center, while the 3.5-unit capsule puts
the floor ~1.75 m below the center. With the search distance derived from the
capsule height, gen-921 run `20261130_023010` on mimita-pipes logged 3,493
`npc.slope-probe` samples (1,391 ramp, 436 climbing) and **129
`npc.slope-launch`** events (speed 6.1-67.4, mean 25.0), 0 crashes. `normal_z`
ranged 0.470-1.000 (up to ~62 degrees). Proof
`task-proof-adb53fd7b206` = proven. The probe is still bounded per actor at 1/s
and can be removed now that the case is proven.
