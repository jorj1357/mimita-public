# RL freeplay 1:1 contract + slice 1

- Date: 2026-12-04
- Agent: `rl-freeplay-1to1`
- Issue: `issue-9a83c12db29a`
- Spec: `docs/specs/vehicles/rl-freeplay-1to1.md`
- Generation: 1016 (published)
- Run: `20261204_022212` (visible, rl_arena, gen 1016)

## Why

The creator asked for an exact-reference contract with RocketSim/Bullet that,
if followed, gives 1:1 single-car freeplay car+ball physics; and reported
sticky ground driving, wheel-landing bounce, invisible ray wheels, and the need
for a visible representation of the actual wheel collider/hitbox.

Evidence from run `20261204_013749`:

- 80 wheel-ticks where the pushback would fire; 64 had a separating contact
  velocity, implying delta-v up to 26.5 m/s.
- tick 38056..38058: velocity z `-0.20 -> 3.64 -> 9.97 m/s`; no landing event
  because the launch arrived after the first contact tick.
- the one-wheel edge landing at tick 34355 (`wheel_mask 7`, `support_plane_ok
  false`, tilt 10.5) popped to +3.6 m/s and spun to 12 rad/s.

## What changed

- **Spec:** `rl-freeplay-1to1.md` pins RocketSim `c2baacb8…` + Bullet 3.24,
  maps every rule to a `file:line` reference and a MiMITA owner, defines the
  120 Hz order, formulas, evidence events, tolerances, and the remaining gaps.
  Linked from `rocketsim-parity.md` with two decision-log rows.
- **Issue:** `issue-9a83c12db29a` records the creator's verbatim goal, scope,
  evidence, risk, and acceptance.
- **Pushback:** approach-only; `deltaV = min(intoSurface, overlap/dt)`.
  Never adds separation velocity and never reverses an approach. New fields
  `into_surface_mps` and `desired_delta_v_mps` in `physics.wheel.pushback`.
- **Wheel friction:** `0.2` (RocketSim `resolveSingleBilateral` contact
  damping) × lateral curve × `mass/3` × `dt` × `tire.mu`, replacing the full
  effective-mass sideways cancel.
- **Wheels:** visual width `0.12 -> 0.22 m`; physics stays ray + radius 0.15.
- **Debug overlay:** `vehicle_wheels [on|off]` draws the suspension ray, hub,
  contact point, radius sphere, and chassis `halfExtents` box.
- **Bounce evidence:** `vehicle.physics.bounce_detected` watches a 10-tick
  window after wheel contact instead of only the transition tick.

## Build

- Request `build-request-fc6e80614e81`, note `d761e842475c`, attempt
  `game-dll-20261204T021347107655Z-c3be06`, generation **1016**, published.
- `changed_sources`: `vehicle-commands.cpp`, `vehicle-render.cpp`,
  `vehicle-system.cpp`; both changed headers invalidated 23 dependents.
- Postmortem: 425.2 s vs 300 s note budget (over), compile 399.2 s dominates,
  max queue wait 379.6 s, peak CPU 100 %, min free RAM 84 MB. Appended to
  `issue-3a31e4d20aec`.
- `vehicle-system.cpp` was written at 02:14:17Z and compiled at 02:19:59Z, so
  the published object includes the final pushback formula.

## Runtime evidence (startup only)

Run `20261204_022212` on gen 1016:

- client `map.load-success` `assets/maps/rl_arena.glb` bounds
  `[-61,-42,-1] .. [61,42,21.75]`
- `vehicle.wheel.spec`: width `0.22`, radius `0.15`, rest length `0.36255`
- `arena.config.loaded`: 2 goals, 34 boost pads, ball present
- server and client online

## Not claimed

- No synthetic driving tests were run; the creator drives.
- Pushback/bounce/friction/overlay runtime acceptance is still pending.
- 120 Hz full car+ball step, persistent contact manifolds/warm start,
  per-point lever arms, angular sleep, ball authority, and goal proof remain
  the next slices in the spec.

## Follow-up: A-D (generation 1017)

Creator playtest `20261204_022212` measured dodge angular speed 12.0 rad/s
(RocketSim caps 5.5), 6 edge landings, 37 pushback rows with some
`delta_v > into_surface` (gen 1016 had the pre-final formula), 3 small
`vehicle.physics.bounce_detected` rebounds, roof-only `vehicle.autoroll`, and
no `vehicle.side.recovery`.

Generation 1017 (attempt `game-dll-20261204T024336179901Z-9b495d`, request
`build-request-b111a0c0a538`, note `ce229d8b420a`, 556.7 s) adds:

- dodge angular cap 5.5 rad/s; `vehicle.flip` records `applied_limit`;
- live `vehicle_sticky <scale>` and `vehicle_dodge <radps>` overrides;
- sticky base 1.0 + 1.5 × (1−|up.z|), with `vehicle.stick` evidence;
- RocketSim auto-roll on throttle + partial wheel or chassis contact;
- edge recovery after 15 ticks below 0.5 m/s, and `upright` now requires a
  common four-wheel support plane;
- camera five-ray probe and collision-limited minimum distance; the old order
  pushed the camera back through the wall;
- persistent per-body/triangle/local-point contact impulse cache with warm
  start, per-point lever-arm recompute, and linear + angular sleep;
- wall-landing `first_contact`/chassis fields on `vehicle.landing`.

Startup evidence for run `20261204_025348` (gen 1017): `rl_arena` bounds
`[-61,-42,-1]..[61,42,21.75]`, wheel width 0.22, commands delivered. Runtime
feel and the new evidence rows are pending the creator's drive.

## Spec pass: server authority, prediction, 120 Hz (2026-12-04)

No physics code changed. `rl-freeplay-1to1.md` now records:

- current status: 60 Hz world, two wheel-force evaluations only;
- the true 120 Hz car+ball island design (120 sim tick, 60 network, substep
  integration/contact/sleep, deterministic differential, perf caveats);
- authority table: server authoritative, client predicts local car and ball;
  the ball needs its own reconciliation path, never the car-only
  `clientPredicted` branch; freeplay is the single-client case, not
  client-owned state;
- dodge: time-based 0.65 s torque, local-axis torque, no 360 counter, no
  post-flip damping, proportional cancel, default 9.5 rad/s live cap, actual
  rotation evidence;
- contact-normal edge recovery, 2–4 tick wall-adhesion grace, and RocketSim's
  powerslide steering curve;
- baseline run `20261204_030120` evidence (109 flips at 228.6°/229.9°/142.2°,
  90 vs 29 ball contacts, 52 m divergence, 7 side recoveries, 151 stick
  samples).

`rocketsim-parity.md` decision log has matching rows.

## Spec correction: 120 already exists, ball mirror collision (2026-12-04)

Source and live verification changed two spec premises; no code changed.

- `PhysicalEntitySystem::advanceKinematics` already runs a 1/120 accumulator and
  increments `simulationTick` twice per 60 Hz world tick
  (`physical-entity.cpp:1142-1149`); the vehicle callback and ball are in that
  island. `simulationTick` slope in run `030120` is ~119.5/s.
- The defect is `rlParityWheels` called twice with `dt/2`
  (`vehicle-system.cpp:5643-5645`, 240 Hz forces), plus 60 Hz math:
  `tickScale = dt * 60` (`:2866`), boost drain (`:3517`), airtime `/60`
  (`:4383`, `:4810`, `:4881`). The spec now requires one 120 Hz pass split into
  RocketSim first/second passes and a tick audit, not a 120 migration.
- Ball: all 90 client `arena.ball.contact` rows in `030120` have
  `car_velocity_before = [0,0,0]`; all 29 server rows are nonzero. The client
  ball is colliding with the zero-velocity server-mirror car. The spec now
  requires local-predicted-car-only collision, mirror visual-only, dedicated
  `arena-ball` reconciliation, no 0.15 position mix/4 m snap, and server-only
  reset/goal.
- Evidence added: repeated ~4.3 m `arena.ball.hard_resync`, one 50.34 m at
  `t=483.49`, 52 m client/server delta at `t=483.57`.

## Batch 1-5: 120 unification, dodge, ball, edge/wall/powerslide (2026-12-04)

Generation 1020 (attempt `game-dll-20261204T034449313537Z-d8d111`,
request `build-request-dd6a3ddc247f`, note `66c60fbe2136`, 335.7 s) adds:

- one full `rlParityWheels` pass at 1/120 (the old code halved dt and called
  twice, running forces at 240 Hz);
- airtime and loop-phase diagnostics divided by 120, not 60;
- dodge: time-based torque, car-local axis, proportional cancel, no 360
  termination/post-flip damping, cap 9.5, accel 224/260, live
  `vehicle_dodge <max> [pitch] [roll]`, actual quaternion rotation evidence;
- ball: client-predicted ball skips `serverDriven` car mirrors; reconciliation
  is velocity-only (no 0.15 position mix, 8 m hard snap) with
  `arena.ball.soft_correct`;
- edge recovery targets the contact normal at 10.5 rad/s + 1.5 m/s hop;
- wall adhesion has a 4-tick contact-loss grace from the last wheel normal;
- powerslide blends `POWERSLIDE_STEER_ANGLE_FROM_SPEED_CURVE` by handbrake.

Visible run `20261204_035134` (gen 1020) is online; arena bounds and wheel
width 0.22 confirmed. Runtime feel and the new evidence rows are pending the
creator's drive. The internal `rlParityWheels` calculate/apply split remains a
follow-up if the one-pass order is not sufficient.
