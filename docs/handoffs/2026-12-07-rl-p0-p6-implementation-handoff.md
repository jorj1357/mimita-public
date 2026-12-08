# RL P0-P6 implementation handoff

**Date:** 2026-12-07
**Status:** gen 1094/1095 published (sphere + handoff age fix); ball hit and
moving handoff scenarios PASS. Dribble/camera evidence and camera rate budget
are queued in `build-request-5a4fb737dff4`; runtime proof NOT yet claimed. This document is the implementation record for
the physics-first request. The planning handoff is
[`2026-12-07-rl-physics-first-controls-and-performance-handoff.md`](2026-12-07-rl-physics-first-controls-and-performance-handoff.md).
**Parent issue:** `issue-76c1a6c2ff82`
**Physics issue:** `issue-9a83c12db29a`
**Owner at handoff:** `rl-physics-p0-p6`

## User priority

> still driving up the wall i dont sitck to the wall the whole time it need sot
> be stuck whole time
>
> yes start with p0 try to do p0 to p6 all

Earlier in the same report: the ball becomes a “beach ball” after server
authority; side-dodge cancel does not work; wheels at wall/ceiling seams do
not count; wall landings need work; jump hold must use 60 Hz client ticks
(1-5 minimum, 6-15 linear ramp); camera must stay inside the arena and be
editable; dribble, air dribble, and flip reset need hitbox/camera support;
prove 240 FPS / 60 Hz and controls with regression tests. NPC behavior and
1v1/2v2/3v3 modes stay later.

## What changed in this pass

### P0 — ball handoff

- `src/network/multiplayer-physical-entities.cpp`
  - Removed the `kMaxCorrectionSpeed` cap on `serverVelocity + errorVector*2.5`
    and the `glm::mix(..., 0.20)` velocity blend. That cap braked every ball
    faster than 10 m/s toward 10 m/s on each 30 Hz snapshot.
  - Added age compensation
    (`serverPosition + serverVelocity*age + 0.5*g*age^2`). Age is half the
    measured inter-snapshot interval, capped at 50 ms; the old 60 Hz server
    tick assumption saturated at 100 ms on the ~54 Hz proof server.
  - Reconciliation is position-only (<= 0.05 m per snapshot for 0.05-1.0 m
    error). Velocity/spin change only on a reset or >1 m divergence.
  - Added `arena.ball.handoff` (1 Hz) and changed `arena.ball.soft_correct`
    to log only applied corrections with `correction_mode`, `correction_m`,
    `snapshot_age_ms`, and expected server position.
- `src/network/physical-entity-replication.cpp`: the physical-entity state
  packet is sent every 60 Hz tick while an arena ball exists (ordinary
  entities remain 30 Hz).
- `src/network/server-packet-chat.cpp`: `va_ball_contact` now applies a
  **delta velocity** (`after - before`) to the server ball instead of assigning
  the client's future absolute velocity. Proximity is 5 m, delta is capped at
  46 m/s, and the existing 2-tick same-contact dedupe remains.

### P1 — ball constants

- `src/physics/physical-entity.h`: `maxLinearSpeedOverride` (-1 = global,
  0 = no cap, >0 = cap).
- `src/physics/physical-entity.cpp`: the integration cap uses the override.
- `src/gamemode/map-config.h` / `.cpp`: `maxAngularSpeed` and
  `angularDamping` are map-config fields.
- `src/gamemode/arena-ball.cpp`: ball uses map `maxAngularSpeed` (default 6),
  map `angularDamping` (default 0), and a zero linear cap when map
  `maxSpeed=0`.
- `config/maps/rl_arena.json`: `maxSpeed: 0`, `maxAngularSpeed: 6`,
  `angularDamping: 0`.
- `src/network/multiplayer-physical-entities.cpp`: the client ball receives the
  same values.

**Analytic sphere (done in this retry):** the ball no longer authors a
512-triangle proxy. `PhysicalEntityShape::Sphere` uses an analytic
sphere-vs-world path, an analytic sphere-vs-body/car pair path, a centre±radius
world AABB, and `2/5 m r²` inertia. `arena.ball.spawned` records
`collision_shape=analytic_sphere`, `collision_triangles=0`.

Two remaining robustness notes: a player-on-foot sphere contact is not covered by
the car/ball proof scope, and a sphere fully inside the car's box still resolves
through the authored box-triangle normal rather than an OBB nearest-face
push-out. The normal car/ball hit does not take that path.

### P2 — wall stick and wheel support

- `src/vehicles/vehicle-system.cpp`: wall/ceiling adhesion grace is now
  16 ticks at full strength (was 7 ticks at half strength), and uses the
  chassis contact normal when the wheel normal is unavailable. The grace log
  records `source=wheel_grace|chassis_contact`.
- No wheel ray geometry change in this pass. The three-ray envelope and the
  RocketSim single-ray-plus-radius model remain a decision item. The authored
  Octane outer rear wheel ray is `0.405 m` vs a chassis half-width of
  `0.4335 m`, so the “wheels wider than the hitbox” hypothesis is not
  confirmed by the config.

### P3 — jump hold ticks

- `src/vehicles/vehicle-profile.h` / `.cpp` and both `rl_soccar*.json` profiles:
  `minJumpHoldTicks=5`, `maxJumpHoldTicks=15`,
  `extraJumpDeltaVelMps=2.9166`.
- `src/vehicles/vehicle-types.h`: `jumpExtraAppliedMps`, `jumpHoldTicks`.
- `src/vehicles/vehicle-system.cpp`: the continuous held-force is replaced by
  the deterministic 60 Hz model. Two 120 Hz ticks = one 60 Hz hold tick.
  1-5 ticks keeps the immediate minimum jump; 6-15 ramps the extra delta-v
  linearly; >15 holds maximum; release applies the release tick once and never
  latches. `vehicle.jump.hold` records the result.
- `vehicle.jump` now records the min/max hold ticks and extra delta-v.

### P4 — side dodge cancel

- `src/vehicles/vehicle-types.h`: separate `dodgeInputPitch/Yaw/Roll` and
  `flipCancelLatch`.
- `src/vehicles/vehicle-profile.h` / `.cpp`: `cancelOppositeThreshold=0.5`.
- `src/vehicles/vehicle-system.cpp`: cancel compares only the channels that
  started the dodge, not `yaw + roll`. A deliberate opposite input latches a
  full cancel: dodge torque 0 and the flip-axis spin is damped until landing
  (including after the torque window).
- `vehicle.flip.cancel` records `cosine`, `opposing`, `latch`, and spin. It
  still logs once on entry; a periodic sample is a remaining evidence item.

### P5 — camera

- `src/camera.h` / `.cpp`: `followSurface` builds the chase position from the
  look-back tangent plus the support-normal height.
- `src/engine/engine-tick-camera.cpp`:
  - The vehicle camera blends a surface up (wheel/chassis normal when
    supported; car up biased to world up in the air) and uses
    `followSurface`.
  - Ball cam has its own distance/height/pitch/FOV/stiffness, a 1.4 m car
    distance floor, and a pitch clamp so the car stays in frame.
  - The camera JSON is mtime hot-reloadable.
- `config/cameras/vehicle-camera.json`: `ballCam` block, `minCarDistanceM`,
  `keepCarInView`, `minCarScreenMargin`, and the three preset value tables in
  comments.
- `rocketsim-parity.md` §5.5/§17 and `rl-freeplay-1to1.md` §17 record the
  surface-relative and ball-cam contract.

**Not done:** the alternative-position camera solver (raise/rotate when the
probe hit is closer than the car-visible minimum) is still a follow-up; the
current fix raises the hard floor from 0.45 m to 0.90 m and avoids the
world-up height.

### P6 — dribble/camera evidence (2026-12-07 playtest)

- Live client `20261207_205810` is on gen 1095. Average frame time is
  2.4–3.1 ms, but p99 is 6–7 ms and 8/64 frames miss the 4.167 ms budget; the
  server is 60.16 Hz. The reported “FPS down” is a hitch/p99 symptom, not a low
  average.
- `arena.ball.dribble` now samples a ball above the car at 10 Hz with relative
  pose/velocity, roof clearance, and `bounce_count`.
- `vehicle.camera.state` now samples camera position/target/distance, yaw/pitch,
  linear/relative/angular speed, collision, and snap reason at 10 Hz.
- Camera budget: `maxRelativeSpeedMps=6`, `maxAngularSpeedDegPerSec=360`;
  collision/respawn bypass the linear budget but not the angular budget.
- New scenarios: `rocket_dribble_v1` (launch mode 80, ball on the car roof) and
  `rocket_camera_rate_v1` (sustained right/left turns).
- Gen-1096 dribble trace named the car→ball extra intent impulse: the ball
  accelerated 0 → 2.4 m/s on a stationary roof and `bounce_count` reached 6.
  The impulse is now gated to `>= 3 m/s` relative speed
  (`extraImpulseMinRelativeSpeedMps`), with `min_relative_speed_mps` on the
  extra-impulse event. Fix build: `build-request-9229cb962736` (gen 1097).
- Gen-1097 dribble passes `bounce_count=0`, but the ball still rolled off
  because the launch-mode ball spawns while the car is settling. `ball_set` now
  forwards `va_ball_set` in multiplayer, and `rocket_dribble_v1` places the
  ball after the settle; test-surface build `build-request-e18946c04a55` (fixed
  by `build-request-2b35b6f46ef8`, gen 1099).
- Gen-1099 post-settle result: `bounce_count=0` (the extra-impulse bounce is
  fixed), but the ball still rolls forward on a **stationary** roof:
  relative x 0.22 → 1.35 m and roof clearance 0.91 → 0.67 m over ~1.5 s while
  car speed stays ~0.02–0.08 m/s. The ball’s weight pitches the car and the
  roof contact rolls the ball off. This is a balance/dribble issue, not the
  extra impulse. Active dribbling or a stationary hold fix remains.

### P6 — proof

The regression matrix and 240 FPS / 60 Hz assertions are in the planning
handoff §11 and `rl-freeplay-1to1.md` §14. This pass adds three scenarios to
the existing runner and suite:
`rocket_ball_handoff_v1`, `rocket_jump_min_v1`, and `rocket_jump_max_v1`, all
listed in `devscripts/scenarios/suites/rl_gold_baseline_v1.json`. The intended
proof is:
- `performance.frame-slice` (client frame distribution, p99, over-budget);
- `performance.server-loop-window` (`actual_hz`, p95 loop ms, overruns);
- `performance.server-tick-window` (tick cost);
- `simulationTick` ~120/s and server tick ~60/s;
- the control matrix (throttle, brake/reverse, steer, powerslide, jump
  tap/ramp/release, double jump, four dodge directions, cancel, air roll,
  boost, ball cam, pass/reset, wall drive, wall landing, dribble, flip reset,
  camera).

## Build and run

- Build note: queued, 19 paths, header fanout 157 (`camera.h`; also
  `physical-entity.h` 43, `vehicle-types.h` 25, `vehicle-profile.h` 24).
- Build request: `build-request-809cf3d96b83` (P1 sphere retry), status
  `approved`, queued via `dev-loop.py --request agent-build`. Previous request
  `build-request-38e515c5f69f` failed only on the 1080 s attempt watchdog
  (200/208 TUs compiled, no compile/link error).
- Live human run `20261207_190347_01` must not be stopped or reused as proof.

## First proof to run after publish

Use an isolated `rl_arena` run. Required first checks:
1. `arena.ball.handoff`: error p99 < 5 cm, no `divergence_safety` resync in
   10 minutes, no velocity cut on a fast ball.
2. `vehicle.jump.hold`: 5-tick and 15-tick holds produce minimum and maximum
   apex; 8-tick release is between, not maximum.
3. `vehicle.flip.cancel`: full opposite input produces `latch=true`,
   `cancel_scale=0`, and 90-95% flip-axis spin removal within 150-200 ms for
   all four dodge directions.
4. `vehicle.stick`: a wall/ceiling run keeps adhesion through seams with
   `source=wheel_grace` and `grace_ticks <= 16`.
5. `vehicle.camera.follow`: `surface_up` matches the wall/ceiling normal,
   `camera_distance_m >= min_car_distance`, no camera outside the arena, car
   visible in ball cam.
6. Performance: 240 FPS frame distribution and server `actual_hz >= 59`.

## 2026-12-07 22:50 — ball-motion FPS regression closed (gen 1103)

User report: "the ball moving appears to tank FPS". Compared accepted run
`20261207_231402` (1 `PERFORMANCE_SPIKE`) with `20261207_220431` (75 spikes,
`Combat::PhysicsEntities` p50 80.2 ms). Three ball-owned costs, fixed in
sequence:

| Gen | Change | Proof |
|---|---|---|
| 1100 | Sphere world contacts use `worldTree` | `physics.ball.world.tested_count=2` |
| 1101 | Sphere pair contacts use the other body's tree | `physics.ball.pair.tested_count<=10` |
| 1102 | Skip recovery when `localTriangles` is empty; empty AABB query returns nothing; `physics.advance_kinematics` sample | `AdvanceKinematics` 28-88 ms -> 0.64/1.22 ms |
| 1103 | `entity_us_per_step` (entity loop only) | client p50 29-97 us, max 186 us; server max 456 us |

Root cause: an awake ball with no contact had no local triangle soup, so
`makeSweptActorMeshAABB` returned `min=FLT_MAX/max=-FLT_MAX`;
`appendChunkTrianglesForAABB` clamped and swapped that into the whole world and
gathered every collision triangle twice per 60 Hz frame (8 ms/step, 255 KB/step).

Regression contract now in the suite:
- `rocket_ball_handoff_v1`: world `tested_count <= 128`,
  `entity_us_per_step <= 2000`, `recovery_skipped_no_mesh >= 1`,
  `error_m <= 0.2`. Gen 1103 PASS, run `20261207_223713`.
- `rocket_dribble_v1`: pair `tested_count <= 128`.
- `rocket_ball_moving_perf_v1` (visible mode 73) in
  `rl_gold_baseline_v1`: awake-ball frame slices and candidate counts for
  attribution. Gen 1103 PASS, run `20261207_223752`.

Remaining in this area:
- 240 FPS / 60 Hz is NOT claimed. Steady-state p50 is 3.0-3.2 ms, but all
  over-budget slices in the scenario runs are command stalls (3.4 s
  `EngineTick::AgentCommands`); a clean idle-window measurement is still needed.
- Stationary roof dribble still slides tangentially (`relative x 0.23 -> 1.32 m`,
  `bounce_count=0`). `rocket_dribble_v1` passes because it only counts vertical
  bounces; it needs a tangential-drift bound before it can gate dribble.
- Gen 1099 render spikes (`Skybox::Reload`, `BoostPads`, `VehicleWheels`) did
  not reproduce above 1 ms on gen 1103.

## Open decisions

1. Wheel model: adopt the RocketSim/Bullet single ray plus collision radius,
   or keep three rays and classify support/flip from the center ray. Do not
   remove the three-ray envelope without the landing baseline.
2. Wall/ceiling flip rule: all four wheels, or accept two wheels on a
   wall/ceiling as a valid flip arm.
3. Ball cam default height/distance (2.60 m / 1.20 m proposed) and whether a
   separate flip-reset camera profile is needed.
4. JZR preset values are community-reported; confirm or replace.
5. 240 FPS p99/over-budget threshold on the target machine.
6. Jump max: match the current accepted apex or retune.
