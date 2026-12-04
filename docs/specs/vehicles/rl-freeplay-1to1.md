# RL freeplay 1:1 physics contract

**Status:** ACTIVE for the single-car freeplay slice. This is the implementation
contract; `rocketsim-parity.md` remains the creator-facing behaviour authority.
**Issue:** [`issue-9a83c12db29a`](../../issues/capability/20261204-rl-freeplay-car-ball-1-1-physics-contract-rocket-issue-9a83c12db29a.md).
**Owners:** vehicle physics, shared contact solver, ball, networking, scoring.
**Scope:** one car vs the ball on `rl_arena`, freeplay, including scoring.
Not in scope: NPC cars, >1 player, mutators, other maps.

## 1. Definition of 1:1

This spec does **not** claim to reverse-engineer Psyonix. It targets
**RocketSim** (the MIT reference the creator already accepted) and the Bullet
3.24 behaviour it builds on.

"1:1" means: for every deterministic scenario in §14, the MiMITA car and ball
states match the pinned RocketSim reference within the §14 tolerances **and**
the creator accepts the freeplay feel. If a deterministic scenario diverges,
the first divergent owner is named by §4 and fixed; the spec is not "done"
until the scenario set is green.

Pinned references (replace with exact SHAs before implementation starts):

- RocketSim `c2baacb8f4b441dd8505e63c2aeb5a1679b60b02`
  (already cited by `rocketsim-parity.md`).
- Bullet `bullet3` at the 3.24 line used by RocketSim, not `master`.
- MiMITA generation and run recorded in the issue at each proof.

Line numbers below were resolved 2026-12-04; **re-resolve by symbol** if the
reference files change. Our line numbers are resolved at issue creation and can
move; the function/symbol name is authoritative.

## 2. Units, frame, tick

- 1 Rocket League unit (uu) = 0.01 m. Car hitbox 118 × 84 × 36 uu =
  1.18 × 0.84 × 0.36 m. Ball radius 91.25 uu = 0.9125 m.
- World is Z-up. Forward is car local +X, right is +Y, up is +Z.
- Physics is a **fixed 120 Hz step** (`1/120 s`), not a 60 Hz step with two
  force evaluations. Network is 60 Hz. Inputs are sampled once per 120 Hz tick.
- All force, impulse, and integration math runs in the same fixed order every
  tick (§3). No render-frame physics.

Reference: Bullet `btDiscreteDynamicsWorld.cpp:452`
`internalSingleStepSimulation`; RocketSim `Car.cpp:71`
`_PreTickUpdate` (first at `:103`, wheels at `:122`, second at `:141`).

## 3. Per-tick order

The car step must be:

1. Update wheel transforms from the chassis.
2. Raycast all wheels; store contact normal, distance, `clipInv`,
   suspension length, and `extraPushback` (`btVehicleRL.cpp:215`,
   `btRaycastVehicle.cpp:256`).
3. Compute friction impulses from the current contact state
   (`btVehicleRL.cpp:306`).
4. Compute and apply suspension forces (`btVehicleRL.cpp:270`,
   `btRaycastVehicle.cpp:384`).
5. Apply friction impulses at COM height (`btVehicleRL.cpp:383`,
   `btRaycastVehicle.cpp:488`).
6. Apply drive/boost/jump/dodge/air torque.
7. Integrate the rigid body.
8. Solve persistent world contacts and car-ball contacts.
9. Update sleep state from linear **and** angular velocity.

Our current `rlParityWheels` is called twice inside one 60 Hz tick
(`vehicle-system.cpp:5643-5645`). That is a different order and is replaced by
this sequence at 120 Hz.

## 4. Reference and owner map

| Behaviour | Reference | MiMITA owner | Contract |
|---|---|---|---|
| Rigid body mass/inertia | `RLConst.h:28` car 180, `:29` ball 30 | `physical-entity.cpp`, `octane_rl.json` | same mass, inertia tensor, COM |
| Gravity | `RLConst.h:12` −650 uu/s² = −6.5 m/s² | profile `gravityMps2` | 6.5 |
| Sleep | `btRigidBody.h:499` `updateDeactivation`, `:516` `wantsSleeping` | `physical-entity.cpp:352` `updateSettling` | linear < 0.8 m/s **and** angular < 1.0 rad/s for the deactivation window; never sleep supported/input car |
| Persistent contacts | `btPersistentManifold.cpp:212`, `:247` | `physical-entity.cpp:144-300` | keep 4 points/pair, refresh each tick, remove by breaking threshold |
| Warm start | `btSequentialImpulseConstraintSolver.cpp:796`, `:923` | `physical-entity.cpp:155` | cache normal/tangent impulses |
| Wheel ray | `btVehicleRL.cpp:140-205`, `btRaycastVehicle.cpp:191-255` | `vehicle-system.cpp:2471` | `rayLen = rest + travel + radius − 0.05`; contact at hit |
| Suspension | `btVehicleRL.cpp:270-304`, `RLConst.h:161-165` | `vehicle-system.cpp:2650-2695` | `force = (rest−len)·500·clipInv − damping·relVel`, `·forceScale`, clamp ≥0 |
| Pushback | `btVehicleRL.cpp:181-196` → `resolveSingleCollision` / wheels; `btContactConstraint.cpp:108/141` | `vehicle-system.cpp:2563-2598` | approach-only or RocketSim form; never add separation speed |
| Friction scale | `btVehicleRL.cpp:306-381` (`mass/3`, `·dt`) | `vehicle-system.cpp:2756` | side impulse scaled by lat/long curves and mass/3 |
| Friction circle | `btRaycastVehicle.cpp:584-600` | `vehicle-system.cpp:2756` | clamp `forward²+side²` by `load·dt·mu`, scale both |
| Curves | `RLConst.h:455/463/477/483/489` | `rl-constants.h:193-200` | exact points |
| Sticky | `Car.cpp:485-495` | `vehicle-system.cpp:3304` | `0.5 + (1−|up·worldUp|)` while throttle/speed |
| Drive | `Car.cpp` `_UpdateWheels` engine force | `vehicle-system.cpp:3900` | engine force through the friction-limited path |
| Boost | `Car.cpp` boost force | `vehicle-system.cpp` | 9.9 m/s² ground, 6.6 air (per RL constants) |
| Jump/dodge | `Car.cpp` jump/flip | `vehicle-system.cpp` | creator-accepted current controls stay |
| Ball body | `RLConst.h:44-47`, radius 91.25 | `physical-entity.cpp`, `rl_arena.json` | drag 0.03, friction 0.35, restitution 0.6, spin cap 6 |
| Car-ball | `RLConst.h:34-35` | `physical-entity.cpp:2109-2116` | friction 2.0, restitution 0 |
| Arena | `RLConst.h:25-26` | map GLB + `physical-entity.cpp` | friction 0.6, restitution 0.3 |
| Goal | RL goal 1786 × 642.775 uu | goal detection + server | server `arena.goal.detected`, reset |

Deviation already decided by the creator: car-vs-world body restitution is
**0.0** (not RocketSim's 0.3) so a wheel/chassis landing cannot bounce; the
wheel suspension absorbs landings. Recorded in `rocketsim-parity.md`.

## 5. Car body

- Mass 180 kg, Octane hitbox 1.18 × 0.84 × 0.36 m, COM at the authored offset.
- Angular speed cap 5.5 rad/s (`RLConst.h:66`).
- Linear/angular damping: only what the reference uses; do not add vehicle-only
  damping to hide a contact problem.
- No "auto right", "snap to ground", or velocity-kill except the explicit rest
  latch, which may only sleep, never correct pose.

## 6. Wheel model

- The physics collider for a wheel is a **ray plus radius sphere**: ray from
  `hub` along the suspension axis, length `restLength − maxTravel + travel +
  radius − 0.05`, with `restLength` stored in config and 0.12 m travel.
- `radius` is the honest collision radius (0.15 m front/rear for Octane).
- `width` is **visual only**. It must be wide enough to look like an RL wheel
  and is drawn with `vehicle-render.cpp:124-170`. It is not a cylinder collider;
  RL and RocketSim also use raycast wheels.
- Add a debug view that draws the ray, hub, contact point, and radius sphere,
  plus the chassis `halfExtents` box, so the visual can be checked against the
  physics.

## 7. Suspension

Exact form (RocketSim `btVehicleRL.cpp:270-304`):

```
length = dot(hub - contactPoint, up) - radius
suspension = clamp(length, rest - travel, rest + travel)
compression = clamp(rest - suspension, 0, travel)
clipInv = denominator > 0.1 ? 1/denominator : 10
relVel = dot(velocityAtContact, normal) * clipInv
force = (rest - suspension) * 500 * clipInv
force -= (relVel < 0 ? 25 : 40) * relVel
force *= (front ? 35.75 : 54.265)
force = max(force, 0)
impulse = normal * (force * dt + extraPushback)
apply at contact point
```

`extraPushback` must come from a collision resolution, not a velocity target:
either the RocketSim `resolveSingleCollision(...) / numWheels` form or an
approach-only correction. It must be zero while the contact point is
separating, and it must never add positive separation velocity: cancel at most
the current approach speed (`deltaV = min(intoSurface, overlap/dt)`), never
`desired - intoSurface`. The suspension owns the push-out.

## 8. Friction

Per wheel, after raycast:

```
side  = dot(velocityAtContact, axle)
along = dot(velocityAtContact, driveDir)
curveInput = |side| > 0.05 ? |side| / (|side| + |along| + eps) : 0
lat = curve(LAT_FRICTION, curveInput)       // 1.0 -> 0.2
long = handbrake ? curve(LONG_FRICTION) : 1.0
if (throttle == 0) lat *= curve(NON_STICKY, normal.z); long *= same
// resolveSingleBilateral uses contactDamping = 0.2:
sideImpulse = -side * effectiveMass * 0.2
impulse = (driveDir * rolling * long + axle * sideImpulse * lat)
          * (mass / 3) * dt * tire.mu
apply at contact point projected to COM height
```

The shared solver additionally clamps the combined forward+side impulse by the
friction circle: `maxImpulse = wheelLoad * dt * tire.mu`; when exceeded, scale
both components. `tire.mu` must be wired into this path (today
`rlParityWheels` never reads it).

## 9. Sticky force

`Car.cpp:485-495`: with at least one world wheel contact,

```
fullStick = throttle != 0 || |forwardSpeed| > STOPPING_FORWARD_VEL
scale = 0.5 + (fullStick ? 1 - |up.z| : 0)
applyCentralForce(up * scale * 6.5 * mass)
```

Only while wheel contact exists; no permanent glue. This is vertical adhesion,
not lateral grip.

## 10. Drive, boost, jump, dodge

- Drive force is applied through the friction-limited wheel model, not by
  directly adding `velocity`.
- Boost: creator-accepted current values; reference is `Car.cpp` boost force.
- Jump/dodge/dodge-cancel/air control: the creator accepted the current
  controls; this spec freezes them and only changes the contact/friction layer
  underneath.
- Wall/ceiling driving emerges from suspension + sticky force; remove the
  wall-drive `solverLoss` compensation (`vehicle-system.cpp:3914`) once the
  solver is warm-started and measured.

## 11. Ball

- Dynamic sphere, mass 30 kg, radius 0.9125 m, gravity 6.5 m/s².
- Linear damping 0.03; restitution 0.6; friction 0.35 against the arena.
- Angular speed cap 6 rad/s.
- Car-ball: friction 2.0, restitution 0; one contact per hit.
- Ball out of bounds resets with `arena.ball.reset`; no silent teleport.
- Ball runs at the same 120 Hz step as the car.

## 12. Car-ball contact and scoring

- The server owns the authoritative ball and contact; the client may predict,
  but `arena.ball.contact` must be emitted once on the server for a visible hit.
- A hit that the client predicts but the server misses is a bounded bad event
  with client/server tick, car/ball position, and velocity before/after.
- A goal is detected from the ball crossing the goal volume on the server,
  logged as `arena.goal.detected`, and resets the ball/kickoff. The client never
  authors a score.

## 13. Contact solver contract

Port the Bullet properties into `PhysicalEntity`:

1. persistent contact cache keyed by body + triangle/point, refreshed each tick;
2. warm start normal and tangent impulses (`m_appliedImpulse`);
3. per-point lever arm `r` and effective mass; never average points without
   recomputing `r`, `normalMass`, `tangentMass`;
4. friction clamped by accumulated normal impulse;
5. restitution only above the configured minimum bounce speed;
6. positional slop/correction with a maximum correction per tick;
7. sleep only if both linear and angular velocity are below thresholds;
8. 8–10 solver iterations, deterministic order.

## 14. Evidence and acceptance

Good events:

- `vehicle.landing`: 4 wheels, `tilt_deg <= 1`, `max_penetration_m = 0`,
  `support_plane_ok = true`, no `vehicle.physics.bounce_detected` within 10
  ticks.
- `physics.wheel.pushback`: only `into_surface > 0`; `delta_v_mps <= 0.5`.
- `vehicle.powerslide`: `lateral_speed_mps` grows and yaw rate responds while
  speed is retained.
- `arena.ball.contact`: exactly one server row per visible hit.
- `arena.goal.detected`: server row, score delta 1, ball reset.

Bad events:

- pushback with `into_surface < 0`;
- `vehicle.physics.bounce_detected` with `rebound_mps > 0.05`;
- lateral slip that cancels all sideways velocity in one tick without load;
- client-only score or ball teleport;
- ball out of bounds without `arena.ball.reset`.

Deterministic scenarios (RocketSim differential, same 120 Hz inputs):

| Scenario | Compare | Tolerance |
|---|---|---|
| flat throttle 0→5 s | car pos/vel/orientation | 1 cm, 0.01 m/s, 0.1° |
| powerslide turn | yaw, lateral slip, speed | 0.1 rad/s, 0.05 m/s |
| boost straight to supersonic | speed, distance | 0.05 m/s, 0.05 m |
| jump + dodge + cancel | pose, angular velocity, linear velocity | 0.1°, 0.05 rad/s, 0.01 m/s |
| flat/edge/one-wheel landing | rebound, wheel mask, penetration | rebound 0, mask correct, 0 |
| wall climb, ceiling traverse | contact mask, speed | 0.1 m/s |
| ball rest hit, wall bounce, goal | ball pos/vel, contact count | 1 cm, 0.01 m/s, 1 contact |

Final acceptance is the creator driving the visible run and accepting the feel;
the differential harness alone is not acceptance.

## 15. Remaining gaps (implementation order)

1. Pushback fix (approach-only / RocketSim form) and bounce evidence.
2. Wheel friction scale/circle and `tire.mu` wiring.
3. Wheel width + ray/sphere/chassis debug view.
4. 120 Hz car+ball step and §3 ordering.
5. Persistent contacts, warm start, per-point `r`, angular sleep.
6. Ball spin/contact and server authority evidence.
7. Goal detection and reset proof.
8. Remove wall-drive `solverLoss` after measurement.
9. Differential harness and gold baseline.

Items 6–7 may land in the same build as 4–5 if the solver is stable; otherwise
they are separate slices.

## 16. Decisions and non-goals

- Do not add a second physics engine as a blind fix. Implement the Bullet
  properties first; a Bullet car/ball island remains the documented fallback
  (`bullet-vs-mimita-parity-audit.md`) if the differential harness cannot match.
- Do not add cylinder colliders for wheels; RL uses rays.
- Do not add scripted righting, stickiness, or speed compensation to hide a
  contact defect.
- Keep the creator-accepted controls and the current no-wheel-bounce decision.
