# RL physics Build 1–3 handoff (2026-12-05)

**Issue:** `issue-9a83c12db29a`
**Spec:** `docs/specs/vehicles/rl-freeplay-1to1.md`
**Owner:** `rl-freeplay-1to1`
**Baseline generation:** 1026 (batch B)
**Status:** implementation handoff for the creator’s latest physics report.

## 1. Goal

Bring the car/world and ball behaviour to RocketSim/Bullet parity in three
build groups, then let the creator drive a visible `rl_arena` run while the
agent reads the live `events.jsonl`. No scripted test is the acceptance; the
creator drives and the journal proves the contract.

Build 1: Bullet contact contract + wheel contact + velocity kill.
Build 2: ball ownership/world contact + smooth pass + RocketSim powerslide.
Build 3: sticky 1.5 g + opt-in stylish edge mode + boost effects JSON + goal
regression + multi-client/NPC note.

The user requested one combined implementation pass. If the combined build is
too large or fails, split it at these boundaries; do not change the decisions.

## 2. Creator decisions (locked)

1. **Collision mesh:** rebuild a collision-only, consistently inward-wound mesh
   if the GLB audit finds open/mixed shells. Do not make per-contact normal
   flipping the primary design.
2. **Restitution:** car chassis/roof/corner vs world **0.3**; car vs car
   **0.1**; wheels/suspension **no bounce**; car-ball **0**; ball-world
   **0.6**, friction **0.35**. (RocketSim `CARWORLD_COLLISION_*`,
   `CARCAR_COLLISION_*`, `CARBALL_COLLISION_*`, `BALL_*`.)
3. **D-pad-left pass stays.** It must be smooth on a single localhost client:
   keep the pass, no pose teleport, predict/relay cleanly, log before/after.
   Multi-client/NPC pass testing comes after the ball is accurate.
4. **1:1 default:** no edge catch; the car falls off corners under COM. The
   “stylish” edge-catch is an opt-in profile/live command, documented.
5. **Sticky:** RocketSim default **1.5 g wall / 0.5 g floor**
   (`0.5 + 1.0*(1-|up.z|)`). Keep the 2.5 g version only in the stylish profile.
6. **Powerslide:** port RocketSim’s exact steer/friction curves and long-friction
   path.
7. **Corners:** port the Bullet contact contract (persistent manifold, warm
   start, per-point lever arm, friction/restitution, internal-edge handling).

## 3. Reference points

Pinned RocketSim/Bullet snapshot:
`.dev/build-snapshot-trash/game-dll-20261129T190431118010Z-9a3f3e-ffacbb5475/source/external/rocketsim`

- `btVehicleRL.cpp:120-204` raycast; `:215-232` first/second; `:270-303`
  suspension; `:306-397` friction.
- `Car.cpp:117-118` `isOnGround = wheels >= 3`; `:135-136` auto-roll;
  `:210` `btBoxShape`; `:234-235` car friction/restitution; `:417-483`
  powerslide steer/friction; `:485-495` sticky.
- `Ball.cpp:79-100` `btSphereShape` + rigid body.
- `Arena.cpp:995-1027` collision BVH; `:1030-1067` floor/ceiling/side planes;
  `:308` `btAdjustInternalEdgeContacts`.
- `RocketSim.cpp:168` `btGenerateInternalEdgeInfo`.
- Bullet `btContactConstraint.cpp:60-147`;
  `btSequentialImpulseConstraintSolver.cpp:796/923`;
  `btDiscreteDynamicsWorld.cpp:452`.
- `RLConst.h`: `CARWORLD 0.3/0.3`, `CARCAR 0.09/0.1`,
  `CARBALL 2.0/0.0`, `BALL 0.35/0.6`, `HANDBRAKE_LAT 0.1`,
  `HANDBRAKE_LONG 0.5->0.9`, `POWERSLIDE_STEER 0.39235->0.12610`.

Our code:
- `physical-entity.cpp:208-453` world solver; `:425-451` custom rolling
  resistance; `:2307` ball mirror skip; `:1454-1462` sphere triangle normal.
- `vehicle-system.cpp:208-226` all-four plane check; `:3436-3438` sticky 2.5 g;
  `:4828` edge recovery; `:5949-6002` swept chassis clamp; `:5979` speed cap.
- `map-loader-collision.cpp:168-175` raw winding normal.
- `multiplayer-physical-entities.cpp:361-473` ball reconciliation.
- `server-packet-chat.cpp:821-891` pass velocity override.

## 4. Build 1 — contact contract, wheel contact, velocity kill

### 4.1 Contact contract

- Persistent manifold: 4 points per body/pair/triangle-local point, refresh
  each tick, breaking threshold; warm-start normal/tangent impulses; per-point
  `r`, `normalMass`, `tangentMass`; friction clamped by accumulated normal
  impulse; restitution threshold; split-impulse/position correction.
- Remove the custom rolling-resistance term unless a measured case requires it.
- Internal-edge handling: build triangle edge adjacency (shared edge/dihedral)
  at collision load; adjust contacts near a shared near-coplanar edge using the
  edge normal, Bullet `btAdjustInternalEdgeContacts` style. Log
  `internal_edge=true`.
- Materials: car-world 0.3/0.3; car-car 0.09/0.1; car-ball 2.0/0; ball 0.35/0.6.
- Chassis contact suppression: if any wheel is grounded, chassis contacts whose
  normal is close to the wheel contact normal are skipped/downweighted so the
  suspension owns the surface. Roof/corner contacts (no wheels) remain and use
  0.3 restitution.

### 4.2 Wheel contact

- Match `btVehicleRL::rayCast`: one ray per wheel, hub origin, suspension
  direction, `rest + travel + radius - 0.05`, contact normal, suspension length.
- 3-wheel `isOnGround`; no all-four shared-plane requirement.
- Wall stable support: 2–3 grounded wheels with a shared wall normal counts as
  a landing; no side recovery for that pose.
- Prefer wheels over chassis; do not start recovery on a 3-wheel wall contact.
- Per-wheel miss diagnostics: ray origin/direction, candidate count, nearest
  triangle, distance.
- 1x/1.5x/2x wheel radius/reach diagnostic only; do not commit geometry blindly.

### 4.3 Velocity kill

- Guard/remove the swept clamp at `vehicle-system.cpp:5979`:
  - only when the hit normal opposes travel;
  - cap only the normal component;
  - preserve tangential speed;
  - never cap below a minimum tangential speed.
- Audit rest latch, fuzz respawn, containment component clamps, contact friction.
- Add `vehicle.velocity.drop` with owner, normal/gap, before/after linear+angular.

### 4.4 Events

- `vehicle.contact.manifold` (or enriched `vehicle.contact.torque`): point count,
  point/normal/r, normal/tangent impulse, warm start, restitution, friction,
  internal edge, triangle, before/after velocity.
- `vehicle.wheel.contact`: per-wheel ray data, suspension force, candidate count.
- `vehicle.velocity.drop`.
- `vehicle.landing` adds `wall_support`, wheel normals/count.
- `vehicle.side.recovery` adds `edge_assist_enabled`.

### 4.5 Acceptance

- Wall landing with 2–3 wheels counts; no `vehicle.rest.edge`; no recovery spam.
- No >2 m/s one-tick tangential drop without a logged contact/impulse.
- Chassis/roof/corner bounces; wheel landing does not bounce.
- Car can jump off immediately from a wall landing; no penetration.

## 5. Build 2 — ball and powerslide

### 5.1 Ball ownership

- Add a `PhysicalEntity` flag for the **local predicted chassis** ball-collision
  owner; set it on the predicted car and false on mirrors. The ball pair filter
  uses that flag, not `serverDriven` alone. Add `arena.ball.pair` with the other
  entity’s id, persistence id, flags and velocity.
- Acceptance: 0 client contacts with `car_velocity_before=[0,0,0]`.

### 5.2 Ball world

- Fix winding at load (collision-only mesh if needed); orient sphere contact
  toward the ball’s previous valid side as a safety net; add side-wall planes
  where the arena has a flat wall.
- Add `arena.ball.world_contact` with triangle, normal, centre side, before/after.
- Acceptance: no ball beyond the side walls, no out-of-bounds fall/reset in
  normal play, wall bounce with 0.6.

### 5.3 Pass

- Keep the pass, but make it smooth:
  - no pose teleport;
  - server velocity is applied with a visible `arena.ball.pass` before/after;
  - client prediction accepts/relays the pass; hard snap only reset/goal;
  - single localhost client must be exact.
- Multi-client/NPC pass testing follows after ball parity.

### 5.4 Powerslide

- Port `POWERSLIDE_STEER_ANGLE_FROM_SPEED_CURVE` blend by `handbrakeVal`
  (already present), `HANDBRAKE_LAT_FRICTION_FACTOR_CURVE` (0.1),
  `HANDBRAKE_LONG_FRICTION_FACTOR_CURVE` (0.5->0.9), `LONG_FRICTION_CURVE`
  (empty/default 1), `NON_STICKY_FRICTION_FACTOR_CURVE` (0.1/0.5/1).
- Compute `handbrakeVal` before wheel friction; currently `rlParityWheels`
  runs before `updateArcadeControls`, so it is one tick stale.
- Drive through the friction-limited longitudinal path, not direct velocity.
- Acceptance: full throttle + full steer + powerslide = controlled 180.

## 6. Build 3 — sticky, stylish mode, effects, goals

### 6.1 Sticky

- `stickyForceGravityScale` 0.5, wall term 1.0 => 1.5 g wall / 0.5 g floor.
- Add a separate `stickyWallGravityScale` profile field (or equivalent) so the
  stylish profile can keep 1.5 => 2.5 g wall.
- Acceptance: wall/ceiling driving keeps 3–4 wheel contacts; slow car peels;
  roof not sticky.

### 6.2 Stylish edge mode

- Default `manualRightingEnabled=false` in `rl_soccar*.json`; the car falls off
  corners under COM.
- Add `vehicle_edgeassist on|off` live command and/or a
  `rl_soccar_stylish.json` profile with edge assist + 2.5 g sticky.
- Document: default 1:1 has no edge catch; stylish mode restores the “cool”
  corner catch.
- Acceptance: 1:1 no edge rest; opt-in mode reproduces the old catch.

### 6.3 Boost effects JSON

- Add `config/effects/vehicle-boost.json` with color, alpha, endAlpha, scale,
  halfSize, spawnIntervalTicks, soundVolume; hot reload.
- Current hardcoded boost FX is `vehicle-system.cpp:3673-3703`.
- Acceptance: edit JSON, boost alpha/size changes live; creator can see.

### 6.4 Goal/arena

- Preserve drive-into-goal smoothness; add a regression scenario.
- Add/verify goal frame collision for car and ball; goal detection volume is
  not a collider.
- Acceptance: no kick-out/teleport at the goal line; ball cannot pass through
  the goal frame.

## 7. Build/watch protocol

1. Agent: `agent-coord.py begin`; take leases for all touched files.
2. `build-note.py` before the first compiler-input save; one note per
   independent change.
3. `agent-coord.py build request --auto`; wait for terminal via a read-only
   observer; `dev-loop.py --request agent-build --build-request <id>`.
4. Read the postmortem; verify published source hashes equal live.
5. Start a visible `rl_arena` freeplay run pinned to the new generation.
6. The creator drives. The agent tails `client-01/events.jsonl` and
   `server-01/events.jsonl` live and reports the contract events. No scripted
   test is the acceptance.
7. If an event is missing or wrong, fix the owner, rebuild, repeat.

## 8. What to preserve

- Current goal driving (no kick-out/teleport).
- Current air cap 5.5 / dodge 9.5 / cancel damping 20/s / actual rotation.
- 120 Hz island; one wheel force set per 120 tick.
- Existing uncommitted user work; no reverts.
- Build worker live-source coherence; verify source hashes every build.

## 9. Open risks

- Full Bullet manifold is a large refactor; if the combined build is too large,
  land it in the three groups above.
- Internal-edge adjustment is the riskiest contact change; gate it with a
  config/flag and a `internal_edge` event so it can be disabled from evidence.
- The GLB may be open/non-manifold; the collision-only mesh rebuild is the
  fallback, not gameplay normal flipping.
- Multi-client/NPC ball parity is explicitly out of scope until the single
  client is exact.
