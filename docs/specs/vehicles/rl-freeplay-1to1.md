# RL freeplay 1:1 physics contract

**Status:** ACTIVE for the single-car freeplay slice. This is the implementation
contract; `rocketsim-parity.md` remains the creator-facing behaviour authority.
**Revision 2026-12-04:** corrected after live playtest — the 120 Hz island
already exists; the car double-steps forces at 240 Hz; the client ball currently
collides with the zero-velocity server-mirror car. See §12a/§12b.
**Issue:** [`issue-9a83c12db29a`](../../issues/capability/20261204-rl-freeplay-car-ball-1-1-physics-contract-rocket-issue-9a83c12db29a.md).
**Owners:** vehicle physics, shared contact solver, ball, networking, scoring.
**Scope:** one car vs the ball on `rl_arena`, freeplay, including scoring.
Not in scope: NPC cars, >1 player, mutators, other maps.

**Canonical test map (2026-12-06):** every Rocket League physics scenario,
baseline, and proof run uses `rl_arena`. `arena1` and `arena2` are not RL proof
maps; a pass there does not answer RL behavior and must not be reported as one.
Generic vehicle-arena probes may use another map only when the scenario states
that it is testing generic arena geometry and does not claim RL parity. The
scenario runner must reject a `rocket_*` scenario that resolves to any map other
than `rl_arena`, and the result must record the actual `run.json` map.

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
- Physics target is a **fixed 120 Hz step** (`1/120 s`). Network is 60 Hz.
  Inputs are sampled once per 120 Hz tick.
- **Current status (2026-12-04): 120 Hz already exists.** The shared
  `PhysicalEntitySystem::advanceKinematics` runs a `1/120 s` accumulator and
  increments `mSimulationTick` twice per 60 Hz world tick
  (`physical-entity.cpp:1142-1149`). `VehicleSystem::registerFixedTick`
  registers `vehicleFixedTick` inside that loop (`vehicle-system.cpp:758-760`),
  so `VehicleSystem::update` is called at 120 Hz. The arena ball is in the same
  island and is already 120 Hz. Live proof: `simulationTick` advances ~119.5
  ticks/s (run `20261204_030120`).
- **Wheel force pass status (corrected 2026-12-04):** the old double
  `rlParityWheels` call at `dt/2` is gone. The current tree calls it **once**
  with `dt = 1/120` (`vehicle-system.cpp:5782`). The remaining structural item
  is to split that single call into RocketSim's explicit first/second passes
  (§12b); this is not a 120 Hz migration.
- **60 Hz math audit:** the car's per-tick math is already 120-aware.
  `air_time_seconds` divides by 120 (`vehicle-system.cpp:4893`, `:4964`) and
  boost drain uses `tickScale = dt * 60` (`:2892`, `:3591`), which is correct at
  120 Hz. New timers must use `dt` or per-second values, not a hard-coded 60.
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

The chassis integration, world contacts, sleep, and ball already run once per
120 Hz tick in `advanceKinematics`. `rlParityWheels` is called once with
`dt = 1/120` (`vehicle-system.cpp:5782`). The open item is to split that call
into RocketSim's explicit two passes: first raycast + friction-impulse
calculation, then suspension + friction apply. The first wheel's impulse must
not change the state the next wheel uses. §12b records the tick audit.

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
| Containment | arena shell + physical goal recess | `vehicle-system.cpp` `containArenaVehicle` | clamp to the nearest valid region; never snap across the field; log region + before/after |

Restitution is per contact (2026-12-05 creator decision): car-vs-world
**0.3**, car-vs-car **0.1**, car-vs-ball **0**, ball-vs-world **0.6** with
friction 0.35. Wheel/suspension landings do **not** bounce; chassis/roof/corner
impacts do. A wheel-supported chassis contact uses zero restitution in the
shared solver; the contact is not suppressed, so the exact box/wheel geometry
and the manifold decide which part touches first.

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
- `radius` is the honest collision radius. RocketSim Octane is front
  **0.125 m** / rest **0.38755 m** and rear **0.15 m** / rest **0.37055 m**;
  both reach 0.51255 m, so the contact plane is unchanged.
- `width` is **visual only**. It must be wide enough to look like an RL wheel
  and is drawn with `vehicle-render.cpp:124-170`. It is not a cylinder collider;
  RL and RocketSim also use raycast wheels.
- The Rocket League car's render shell is the creator-supplied Nissan Skyline
  GT-R R34 GLB at
  `assets/objects/things/gamemode-objects/vehicles/nissan-skyline-gt-r-r34/source/Nissan Skyline GT-R (R34).glb`.
  It is render-only: it does not replace or silently resize the RocketSim
  chassis collider, wheel rays, mass, centre of mass, or solver values.
- In the enabled collision-debug view, draw the authoritative chassis collider
  as a wireframe from the same dimensions, offset, orientation, and transform
  used by collision. Draw every wheel query from its actual origin along its
  actual direction. An arrow tip on a hit is the exact world hit point; a miss
  ends at the actual query limit and is visibly marked as a miss, with no fake
  contact point. Show each lateral ray in the current query and visually
  distinguish any swept fallback or extended-reach query from the primary
  current-pose ray. In this view, stylized wheel meshes must not imply contact;
  hide or ghost them so only the real query/contact overlay communicates wheel
  support.

#### R-RL-COLLISION-VISUAL-01 — render shell and collision debug show separate truths

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | Rocket League vehicle rendering and opt-in collision-debug view | `src/vehicles/vehicle-render.cpp`; wheel query state from `src/vehicles/vehicle-system.cpp` | - | 2026-12-10 |

The visible vehicle shell is the Skyline GLB named above; its mesh is not a
physics collider. The hitbox wireframe is generated from the exact authoritative
chassis collision shape and current transform. The wheel overlay uses the
actual wheel-query samples and direction. A hit arrowhead terminates at that
sample's world collision point; a miss terminates at its maximum query distance
and is marked as no-hit. Swept/recovery samples are drawn separately from the
primary current-pose ray. No render-only wheel or mesh surface may be presented
as proof of physical contact.

Numbers: existing chassis dimensions/`collisionCenter` and per-wheel
`hub`/`radius`/`suspensionAxis` in `config/vehicles/octane_rl.json`; debug
thickness remains `debug.hitboxWireThicknessM` from the existing Mode 1 shape.
Arrow/query length comes from the live physics query; do not introduce a second
ray-length tuning value.

Good evidence: `vehicle.wheel.contact` for the same vehicle/tick plus a visible
capture with the overlay enabled; each hit endpoint agrees with the recorded
ray hit position within 0.01 m, the wireframe agrees with the solver box within
0.01 m, and no-hit samples have no contact marker. Bad evidence: a marker on a
miss, a rendered arrow that disagrees with its query endpoint by more than
0.01 m, fallback contact drawn as a primary ray hit, or changing the Skyline
asset changing physical mass/shape/contact behavior. Falsifier: a matched-tick
capture and journal pair shows the display cannot be mapped to the exact
authoritative collision shape and ray samples.

Evidence/context: creator request `ctx-2c5425b8af42`; parent issue
`issue-76c1a6c2ff82`, child `rl-car-hitbox-debug`.

Proof (2026-12-10, generation 1192, `code_hash cd0b09ed…`): run
`20261210_190711` captured tick 327 at
`logs/2026-12-10/20261210_190711/client-01/screenshots/327-rl-overlay-matched.png`.
The frame shows the Skyline shell inside the orange collider wireframe, wheel
radius circles, cyan in-reach arrows whose tips sit on the floor, and
`ray`/`lateral` labels; 773 cyan, 791 orange and 164 magenta pixels were
measured. The matched `vehicle.wheel.contact` row (tick 60, last query before
the car slept at tick 74) has four `primary_in_reach` wheels with hit points at
z=0.0 and max 0.46255/0.47055 m; the rendered tip uses that stored hit point
verbatim and the rest pose differs by 3.6 mm (< 0.01 m). Root-cause fix: the
global debug flush was gated on a legacy category, so the overlay never drew;
`drawDebugStuff` now also flushes when `vehiclePhysicsDebugEnabled()`.

Open gap: `DebugVis::drawLine` has no thickness parameter, so
`debug.hitboxWireThicknessM` is still unused and the current wire is 1 px.

#### R-RL-WHEEL-CONTACT-KIND-01 — only a real current-pose ray may grant ground state

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | every Rocket League wheel query, grounded decision, adhesion, drive and air-control gate | `src/vehicles/vehicle-system.cpp` (query and state); `src/vehicles/vehicle-render.cpp` (display) | - | 2026-12-10 |

A wheel query is not one truth. Every ray sample MUST record its kind:
`primary_in_reach` (the current-pose ray inside the reference reach),
`primary_extended` (a current-pose hit only inside the bounded wall envelope
beyond the reference reach), or `swept` (a previous-pose/sweep recovery
sample). Only a `primary_in_reach` hit may set `wheel.grounded`, grant
adhesion/drive/air-control-off, or satisfy the "real wheel contact" test of
R-RL-WHEEL-ADHESION-01 and R-RL-WALL-GROUND-01. `primary_extended` and `swept`
samples remain visible and journaled evidence and may keep wheel-before-chassis
precedence for a side/tilted drop, but they MUST NOT create the grounded state
by themselves.

A swept contact point is exactly `sample_origin + direction * sample_distance`;
a distance measured from the hub MUST NOT be re-applied from a sample origin.
`ray_max_distance` is per sample, never inflated for sibling rays because one
ray used the envelope.

Numbers: the reference reach is unchanged (`rest + travel + radius − 0.05`:
0.46255 m front, 0.47055 m rear); the wall envelope stays `+0.20 m`; the three
lateral rays stay at the existing `±halfWidth` offsets. This rule changes
classification, not any tuned physics value.

Good events: `vehicle.wheel.contact` with a `rays[]` array carrying per-ray
`origin`, `direction`, `distance_m`, `max_distance_m`, `kind`, `hit_point`,
`normal`, `triangle`, `solid_id`; `grounded` true only when at least one ray of
that wheel is `kind=primary_in_reach`; `vehicle.special_case` for every envelope
or sweep use. Bad events: a grounded/adhesion tick whose journal shows only
`primary_extended`/`swept` hits; a swept `hit_point` that is not
`origin + direction * distance`; an envelope hit reported as
`primary_in_reach`; a miss rendered or journaled as a contact. Falsifier: a
matched-tick journal where a grounded wheel has no `primary_in_reach` sample.

Evidence/context: run `20261210_154414_01` (116 of 197 sampled wall-speed
contact rows were envelope-only, 458 `wall_extra_reach`, 234 `wheel_sweep`);
`ctx-95fab8d211df`; `issue-76c1a6c2ff82`; creator decisions 2026-12-10 (envelope
and sweep are evidence-only; keep the reference numbers).

Proof (2026-12-10, generation 1191, `code_hash ee7715a5…`): wall climb run
`20261210_185844` (`rocket_wall_climb_speed_v1` PASS) recorded 62 wall surface
samples, 16 `wall_grounded`, and 13 `vehicle.stick` rows with **zero** grounded
wheels lacking a `primary_in_reach` ray, while 13 `wall_extra_reach` and 7
`wheel_sweep` uses stayed evidence-only. `rocket_landing_side_wheels_v1`
(`20261210_185939`) and `rocket_landing_rear_wheels_v1` (`20261210_185955`) both
PASS with 6/6 assertions.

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

### 8a. Native physics experiment selectors (2026-12-13)

Three source-difference treatments are implemented behind one profile block so
they can be measured without another build. The block is optional; every
selector defaults to `false`, and with all three `false` the code path must be
byte-for-byte the baseline operation. The block is experimental until a creator
feel review accepts it; it is not a tuning surface.

| Selector | Only operation it changes |
|---|---|
| `alignSuspensionRelativeVelocityThreshold` | `relVel` in §7 becomes `0` when `denom <= 0.1` instead of `dot(v,n)*10`. `clipInv`, spring, damping rates, the compression no-reversal cap and the `12000*dt` cap are unchanged. |
| `sampleFrictionCurveAtWheelHardpoint` | The §8 curve input is computed from the wheel-hardpoint point velocity `v_lin + w x (hardpoint - COM)` instead of the contact-point velocity. The solved side speed, `0.2`, `mass/3`, `tire.mu`, and the impulse application point stay on the contact solve. |
| `calculateFrictionEffectiveMassAtContact` | The bilateral denominator in §8 uses the lever arm to the actual contact point instead of the COM-height projected point. The impulse is still applied at the COM-height projected point. |

Evidence contract (owner diagnostics, one meaning each, all `vehicle.physics.*`
so `categories.vehicle_physics.level = trace` gates them; ordinary play stays
bounded):

| Event | Fields (minimum) |
|---|---|
| `vehicle.physics.experiment.config` | `profile`, `profile_revision`, `registry_revision`, all three selectors, `role`, `vehicle_id` |
| `vehicle.physics.suspension` | `denom`, `clip_inv`, `normal_speed_mps`, `rel_vel_mps`, `threshold_applied`, `compression_m`, `damping_branch`, `damping_rate`, `spring_force_n`, `damping_impulse`, `damping_cap`, `total_impulse_cap`, `impulse_n_s`, `load_n` |
| `vehicle.physics.friction.curve` | `sample_point`, `contact_point`, `hardpoint`, `contact_velocity`, `hardpoint_velocity`, `side_speed_mps`, `along_speed_mps`, `threshold_mps`, `curve_input`, `lateral_factor`, `longitudinal_factor`, `handbrake` |
| `vehicle.physics.friction.mass` | `contact_lever`, `projected_lever`, `selected_lever`, `axle`, `inverse_mass_term`, `angular_term`, `inverse_effective_mass`, `effective_mass_kg`, `side_speed_mps`, `lateral_factor`, `impulse_n_s`, `application_point`, `delta_v_mps`, `delta_w_rad_s` |
| `vehicle.physics.experiment.tick` | `wheel_mask`, `pre_velocity`, `post_velocity`, `pre_angular_velocity`, `post_angular_velocity`, all three selectors |

Acceptance: each treatment is accepted only when its own oracle equation holds
on live rows (`relVel` exactly `0` for `denom <= 0.1`; curve input equal to the
hardpoint expression within `1e-6`; impulse equal to the contact-denominator
expression within `1e-6 N*s`), the applicable §14 landing, wall-support and
powerslide checks still pass, and none of the other selectors' invariants
changed. A build or a scalar fixture is not runtime proof. Each treatment must
also survive its five named fault mutations (the mutation fails the owning
assertion and the restored treatment passes).

## 9. Sticky force

`Car.cpp:485-495`: with at least one world wheel contact,

```
fullStick = throttle != 0 || |forwardSpeed| > STOPPING_FORWARD_VEL
scale = 0.5 + (fullStick ? 1 - |up.z| : 0)
applyCentralForce(up * scale * 6.5 * mass)
```

Only while wheel contact exists; no permanent glue. This is vertical adhesion,
not lateral grip.

Creator decision (2026-12-05): the 1:1 default is RocketSim’s **0.5 base +
1.0 × (1 − |up.z|)** — wall `1.5 g`, floor `0.5 g`. The older 2.5 g wall
feeling is the opt-in stylish profile: base `1.0` + wall `1.5`. Live tuning:
`vehicle_sticky <base>` and `vehicle_stickywall <wall term>` (or profile
`stickyForceGravityScale` / `stickyWallGravityScale`). `vehicle.stick` records
`up_z`, `scale`, `accel_mps2`, wheel contacts, throttle, and speed at most
every 30 ticks.

### R-RL-WALL-HOLD-01 — a wall the car has touched holds like the ground

Creator decision (2026-12-14): being on a wall must feel like being on the
ground. Once at least one wheel has reported a real contact with a wall-like
normal (`|normal.z| < 0.7`), the car is held to that surface by a bounded
normal force so its wheel rays keep finding real contact while it drives,
slides or settles. It may still slide down the wall when the driver is not
throttling or boosting, and the wheel contact, friction and drive then behave
as they do on the floor.

Numbers (profile `physicsTuning`): `wallHoldEnable` (default `false`; the RL
freeplay profile enables it), `wallHoldAccelMps2` (default `40`), and
`wallHoldGraceTicks` (default `240`). The hold applies `-normal * accel * mass
* dt` while the remembered surface is wall-like and the last real wall touch is
within the grace window. It never grants `grounded` by itself and adds no force
on the floor.

Good events: `vehicle.wall.hold` with `wheel_contacts >= 1` on most rows,
`normal` wall-like, and `vehicle.state` `wall_grounded=true` with
`wheel_mask=15` while boosting straight up a wall.

Bad events: a hold row after a jump release without a new wall touch; a hold on
a floor-like normal; a `vehicle.stick` or `vehicle.wall.hold` row with
`wheel_contacts = 0` beyond the grace window; the car leaving the wall without
a jump, a chassis impact or the surface ceasing to be a wall.

## 10. Drive, boost, jump, dodge

- Drive force is applied through the friction-limited wheel model, not by
  directly adding `velocity`.
- Boost: creator-accepted current values; reference is `Car.cpp` boost force.
- Jump/dodge/dodge-cancel/air control: the creator accepted the current
  controls; this spec freezes them and only changes the contact/friction layer
  underneath.
- **Dodge rotation is time-based, not a 360° counter.** The reference applies
  torque for `FLIP_TORQUE_TIME = 0.65 s` and lets the residual angular velocity
  continue (`Car.cpp:600-795`). MiMITA's `rotationComplete` check
  (`vehicle-system.cpp:3643-3645`) and its post-flip damping stop the car at
  ~229° (run `20261204_030120`: 109 flips, rotations 228.6/229.9/142.2°).
  Remove the 360° termination and the flip-axis damping; terminate only on
  `flipTimer > torqueSeconds`.
- **Dodge cap:** RocketSim caps at `CAR_MAX_ANG_SPEED = 5.5`, but `5.5 × 0.65
  = 3.575 rad = 204.8°`. A full 360° in 0.65 s requires **9.67 rad/s**. Creator
  override: default `9.5 rad/s` so the flip completes; live
  `vehicle_dodge <radps>`. `6` is the slow reference-like end, `9.5` the full
  flip, `12` the old too-fast end. `vehicle.flip` records `applied_limit`.
- **Dodge torque axis is car-local.** Store the dodge torque in the car's local
  basis at start and apply `orientation * localTorque` each tick
  (`Car.cpp:600-679`); the current fixed world axis diverges on diagonal
  dodges. `angularAccelPitch/Roll` are live-tunable; start near RocketSim's
  224/260 rather than 70/80.
- **Dodge cancel is proportional, not a latch.** RocketSim scales pitch torque
  by `1 - |input|` while the opposing stick is held and keeps the residual
  spin (`Car.cpp:646-679`). Remove `cancelScale = 0`, the `10 × dt` spin
  removal, and the one-way latch. Log `cancel_scale` and spin before/after.
- **Cancel residual spin damping (2026-12-04).** While the opposing stick
  scales the dodge torque, damp the spin about the flip axis exponentially:
  `spin = dot(ω, axis); ω += axis * spin * (exp(-cancelDamping·dt) - 1)`.
  Default `cancelDamping = 20/s`; live `vehicle_cancel <rate>` (0 disables).
  This is a residual-spin kill, not a latch: the torque stays proportional,
  linear velocity is untouched, and the car does not stop instantly. Acceptance:
  90–95% of the dodge spin removed within 150–200 ms; `vehicle.state` (10 Hz),
  `vehicle.flip.cancel`, and `vehicle.flip` show the decay.
- **Air control/righting gate.** Air control applies when **no wheel is in
  contact**, not whenever the car is "not supported". A car resting on its roof
  or chassis can use stick pitch/yaw/roll to get back onto its wheels; wheel
  contact (floor/wall/ceiling driving) keeps the suspension/auto-roll path.
  `airControl.rollAccel` remains profile-hot-reloadable for feel tuning.
- **Actual rotation measurement:** accumulate the quaternion delta of the
  chassis, not `|ω|·dt` before the clamp; log `actual_rotation_deg_total` next
  to `reported_rotation_deg_total`.
- **Auto-roll trigger:** throttle and (`0 < wheels < 4` or world chassis
  contact), using the wheel-contact normal or last chassis normal
  (`Car.cpp:135`, `834-867`). The old roof-only trigger left 1-3 wheel edge
  poses stuck.
- **Edge recovery (opt-in, not 1:1 default):** the assist block still exists,
  but `manualRightingEnabled` is **false** in `rl_soccar*.json` and the 1:1
  default lets the car fall off a corner under its centre of mass. When enabled
  (`vehicle_edgeassist on` or a stylish profile), a supported car that is still
  rocking (speed < 2.5 m/s, angular speed < 3.0 rad/s) and is not on a common
  four-wheel plane or flat on its roof gets the bounded
  `vehicle.side.recovery` torque + small hop after 24 ticks, with a 240-tick
  cooldown. The target is the nearest stable face. It never snaps the pose and
  may not leave the car resting on an edge or corner.
- **R-RL-WHEEL-ADHESION-01 — adhesion requires current wheel contact.**
  Adhesion may be generated only while at least one wheel reports a real
  current ray contact (`wheel.grounded`) on a wall or the ceiling. Zero current
  wheel contacts means zero adhesion: no grace timer, no remembered or last
  wheel normal, no wall-support memory, no chassis-only contact, and no
  nearby-surface pull. Direction comes from the current contact normal every
  tick and the force ends on the same tick as the last contact. Jumping away
  releases the surface immediately; the profile-owned
  `jump.stickyAccelMps2` window is the only post-jump force and must not
  re-establish adhesion. Weak wheel contact is a contact/broadphase/envelope
  defect to fix at its owner (R-RL-WALL-GROUND-01), never a reason to add a
  second pull. Every `vehicle.stick` sample carries `source=wheel`, the wheel
  mask and `wheel_contacts` count, `up_z`, `scale`, `accel_mps2`, and the
  `wheels` array with ray origin, ray direction, ray distance/max distance,
  contact point, normal, hit triangle, suspension length/force, and the
  chassis-contact flag. Wheel/suspension force changes use one computed force
  set per 120 Hz tick (§12b).
- **Powerslide:** steer angle is the normal speed curve blended with
  `POWERSLIDE_STEER_ANGLE_FROM_SPEED_CURVE` by `handbrakeVal`; friction uses
  `HANDBRAKE_LAT_FRICTION_FACTOR_CURVE` (0.1) and
  `HANDBRAKE_LONG_FRICTION_FACTOR_CURVE` (0.5→0.9), and the non-sticky curve
  scales both lat and long at zero throttle. The 1:1 default no longer uses a
  constant `gripScale` for the handbrake. The analog handbrake ramps before the
  wheel friction, and drive is scaled by the longitudinal factor.
- Wall/ceiling driving emerges from suspension + sticky force; remove the
  wall-drive `solverLoss` compensation (`vehicle-system.cpp:3914`) after the
  120 Hz/solver measurement.
- **R-RL-WALL-GROUND-01 — wall contact is real contact.** While the car is
  intentionally driving or boosting on a wall or the curved floor-to-wall
  transition, at least one wheel MUST report a real ray contact and the vehicle
  MUST report grounded wheels (`wheelsWithContact`/`isOnGround` non-zero), so
  drive, jump, and air-dribble setup remain available. The wheel-ray and chassis
  broadphase MUST use exact triangle bounds
  (`appendExactTriangleCandidatesForAABB`); a chunk/tree cache miss is not an
  acceptable cause of zero contact. Adhesion alone MUST NOT substitute for
  contact. Evidence is `vehicle.wall.gap` (ray miss vs hit outside reach) and
  `vehicle.state.wall_grounded`; acceptance is
  `rocket_wall_climb_speed_v1` with at least 10 grounded wall samples. The rule
  applies to every surface, not a wall-only magnet. Mutation check: the test
  FAILS on a build without the exact broadphase (gen 1109 negative control) and
  with `wheelContact.reachScale` reduced to 0.05, and PASSES only with real
  contact.

## 11. Ball

- Dynamic sphere, mass 30 kg, radius 0.9125 m, gravity 6.5 m/s².
- Linear damping 0.03; restitution 0.6; friction 0.35 against the arena.
- Angular speed cap 6 rad/s (`BALL_MAX_ANG_SPEED`); angular damping 0
  (RocketSim sets only linear damping). Both are map-config editable.
- Linear speed: creator decision for MiMITA freeplay is **no cap**. The
  per-entity `maxLinearSpeedOverride` is 0 for the arena ball, so the global
  object cap does not apply. A positive map `maxSpeed` restores a cap.
- Collision shape is an analytic sphere, matching RocketSim's `btSphereShape`
  behavior. The ball has no local triangle soup (`collision_triangles=0`);
  world contact uses exact sphere-vs-triangle closest point, body/car contact
  uses sphere-vs-surface, and the world AABB/inertia use the radius. The old
  16x32 triangle proxy is removed.
- Car-ball: friction 2.0, restitution 0; one contact per hit.
- Ball out of bounds resets with `arena.ball.reset`; no silent teleport.
- Ball runs at the same 120 Hz step as the car.
- Ball snapshots are sent at 60 Hz while the arena ball exists; ordinary
  physical entities remain at 30 Hz.

## 12. Car-ball contact and scoring

- The server owns the authoritative ball and contact; the client may predict,
  but `arena.ball.contact` must be emitted once on the server for a visible hit.
- A hit that the client predicts but the server misses is a bounded bad event
  with client/server tick, car/ball position, and velocity before/after.
- A goal is detected from the ball crossing the goal volume on the server,
  logged as `arena.goal.detected`, and resets the ball/kickoff. The client never
  authors a score.

## 12a. Authority and prediction (freeplay now, multiplayer later)

The server remains authoritative and both sides simulate. "Client predicts the
whole time" does **not** mean client-owned state; it means the client runs the
same simulation every tick and the server is the arbiter.

| State | Server | Client | Rule |
|---|---|---|---|
| Local car | predicts/adopts | predicts | Freeplay: server accepts the trusted client pose. With others: server simulates all cars and reconciles/rolls back; client still predicts its own car. |
| Ball | simulates | predicts at 120 Hz | Server snapshots at 60 Hz. The client ball uses its dedicated `persistenceId == "arena-ball"` block, not the car branch. It must collide with the **local predicted car**, never the server mirror car. |
| Car-ball contact | authoritative | predicted for FX only | Server emits `arena.ball.contact`; client contact is not a score. |
| Goals/score | authoritative | predicted HUD | Client never authors a score. |

- **Ball collision ownership is the first bug.** The client ball must collide
  with the local predicted car entity only. The replicated server-mirror car is
  visual and must be excluded from car-ball collision
  (`collidesWithActors=false` or a pair-solve skip for serverDriven local-car
  mirrors). Evidence from `030120`: **90/90 client `arena.ball.contact` rows
  have `car_velocity_before = [0,0,0]`; 29/29 server rows are nonzero.** The
  client ball is hitting a zero-velocity mirror, so its impulses diverge from
  the server.
- Reconciliation uses the dedicated `arena-ball` block and is
  **position-only**. The old velocity-preserving correction capped
  `serverVelocity + errorVector * 2.5` at 10 m/s, so every fast ball was
  braked toward 10 m/s at 20% per 30 Hz snapshot. Run `20261207_190347_01`
  measured 1558 `arena.ball.soft_correct` rows (p50 0.455 m, p90 7.385 m,
  max 24.771 m), 28 hard resyncs (max 51.14 m), and a 21.98/39.25 -> 18.56/33.15
  m/s cut in one snapshot with an identical server velocity. That is the
  reported beach-ball behavior.
- Current contract: age-compensate the server state
  (`serverPosition + serverVelocity * age + 0.5 g age^2`), correct position by
  a bounded 0.05 m per snapshot when the error is 0.05-1.0 m, and adopt the
  authoritative server velocity/spin on the snapshot boundary when the
  position error is <=1.0 m and the velocity or angular delta is >0.01. This
  is a state reset, not a velocity spring: the client does not derive speed
  from the snapshot rate. Snap pose + velocity for a detected server reset pose
  or an error over 1.0 m, and record `correction_mode`, `velocity_adopted`,
  `velocity_delta_mps` and `angular_delta_rps`.
- Age is estimated from the measured inter-snapshot interval (half interval,
  capped at 50 ms), not from an assumed 60 Hz server tick. Proof run
  `20261207_205533` showed the old tick assumption pinning every sample at
  `snapshot_age_ms=100` because the server tick advanced at ~54 Hz, which
  created a false ~0.8 m extrapolation error. A server timestamp is the WAN
  follow-up; localhost freeplay is the current proof target.
- A snapshot that arrives after a client main-thread freeze is **stale**, not a
  contact phase. The client MUST reject a ball snapshot older than the measured
  client/server tick offset plus a bounded age (0.5 s), record
  `arena.ball.snapshot.stale`, and label a post-freeze catch-up as
  `correction_mode=resync_stall` (distinct from `snap_divergence`). Rationale:
  gen1158 handoff runs `20261210_010036`, `010056`, `010115` each froze for
  3.7-4.7 s in a blocking main-thread file open
  (`NtCreateFile -> CreateFileA -> _sopen_s -> fsopen -> basic_filebuf::open ->
  basic_ifstream`), queued ~4 s of snapshots, drained them at one local tick,
  and then snapped 4.281/4.339/5.665 m to the fresh snapshot while client and
  server velocities were nearly identical (`-0.36,1.11` vs `-0.33,1.02`). A
  missed contact cannot leave velocity identical while position jumps metres;
  the server ball moved smoothly through the same window. The 1152 PASS run
  `20261210_001949` had only the 1.58 s startup stall. The freeze is owned by
  the host/game file-read path, not by the ball-contact delivery.
- The client contact request sends a **delta velocity** (`after - before`),
  not the absolute after-velocity. The server validates ball proximity (5 m),
  delta size (<= 46 m/s), and same-contact dedupe, then adds the delta to its
  ball. For a recent single-client freeplay contact whose request-time ball
  position is within 0.75 m and whose before-velocity error is within 5 m/s,
  the server MAY adopt the client's validated after-velocity instead of adding
  the delta; it still never adopts the client pose. This was added on
  2026-12-09 after the fresh run showed the server state already diverged by
  more than 1 m before the delta was applied. Every request records
  `adopted_client_velocity` and the fallback delta path remains for mismatch.
- `arena.ball.handoff` is a 1 Hz sample; `arena.ball.soft_correct` is emitted
  only when a correction is applied (<= 4 Hz). Both carry snapshot age, error,
  correction mode, and client/server velocity.
- Every `arena.ball.contact` row now records the local `tick`, `network_tick`,
  ball/car position, car orientation, ball angular velocity before/after, and
  whether the ball is `server_simulated`/`client_predicted`. This is the
  per-contact diagnostic for comparing the two simulations; it does not replace
  the server-authoritative contact.
- Freeplay pass (D-pad left): kept as an assist, not a 1:1 contact. The server
  sets the ball velocity toward the predicted car target; it must never move the
  ball pose. `arena.ball.pass` records position, velocity before/after, target,
  speed, lift, and spin. A single localhost client must be smooth; multi-client
  and NPC pass validation follows after ball parity.
- **Freeplay car-ball contact request (2026-12-06).** The client predicts the
  car-ball pair and sends one bounded contact request per hit: request tick,
  request-time ball/car pose and velocity, contact point/normal, and the ball
  velocity it applied. The server validates ball position, speed, and
  same-contact tick (raw client/server tick age is recorded but not used: their
  origins can differ by hundreds of ticks), applies the same ball velocity/spin
  to its authoritative ball (never the pose), emits `arena.ball.contact` with
  `source=client_request`, and acks. If
  the server already resolved that pair within two ticks, it acks without
  double-applying. This is the freeplay form of the same contract; multiplayer
  keeps server validation and rewind, not client-owned state. Live evidence for
  why it exists: run `20261206_002739` had 68 client contacts vs 13 server
  contacts and 87 `arena.ball.soft_correct` rows with median 4.52 m error.
- Single client on localhost should be effectively exact: there is no network
  delay, so the client and server use the same 120 Hz car and ball. Once the
  ball hits the local car and resets are server-only, a visible divergence is a
  bug, not an accepted freeplay cost.
- With N players, the same contract holds: server simulates all cars and the
  ball; each client predicts its own car and the ball, interpolates remote cars,
  and reconciles at the snapshot boundary. Rollback is optional; input delay is
  not a substitute for deterministic agreement.

## 12b. 120 Hz full car+ball step

**Current: 120 Hz is already running.** `advanceKinematics` uses a `1/120 s`
accumulator and increments `mSimulationTick` twice per 60 Hz world tick
(`physical-entity.cpp:1142-1149`). The vehicle callback is inside that loop
(`vehicle-system.cpp:758-760`), and the ball is a `PhysicalEntity` in the same
island. Live `simulationTick` slope is ~119.5/s. `rlParityWheels` now runs one
call with explicit compute/apply phases: every wheel's raycast, suspension,
friction and drive impulse is computed from the same pre-force chassis state,
then the set is applied. No per-tick heap allocation. The old double `dt/2`
call and the 60 Hz airtime/boost math are already fixed.

**Target:** one full car step and one ball step per 120 Hz tick. Network
snapshots stay 60 Hz (every second tick). No new substep architecture is
needed; this is a unification/cleanup of the existing 120 loop.

Design:
- One `simulationTick` at 120 Hz; `networkTick = simulationTick / 2`. Events
  carry the 120 tick and, where relevant, `network_tick`. Render interpolates
  between 120 Hz states.
- Per 120 tick: latch input → wheel raycasts and friction calculation (first
  pass) → suspension (second pass) → friction apply → drive/boost/jump/dodge/air
  torque → integrate chassis and ball → solve world/car-ball contacts → sleep.
- One `rlParityWheels` call at `dt = 1/120`, compute-then-apply: first every
  raycast/friction/suspension/drive impulse, then one apply phase. Do not call
  it twice and do not apply one wheel's impulse before the next wheel is
  computed.
- The static world collision mesh and broadphase are unchanged. Contact cache
  is keyed by 120 tick and warm-starts across ticks.
- Server and client run the same 120 sequence with the same constants; snapshots
  are taken on even ticks and applied at the same boundary. The client predicts
  the next 120 tick from the snapshot.

Migration:
1. `rlParityWheels` is compute-then-apply (2026-12-04): all wheel state is read
   before any wheel impulse is written. The old double call is gone.
2. Audit every per-60 constant/tick. Audited 2026-12-04: `air_time_seconds`
   divides by 120 and boost drain `tickScale = dt * 60` is correct; keep new
   timers 120-aware.
3. Keep `networkTick = simulationTick / 2`; update events/analytics that divide
   by 60.
4. Fix the client ball collision owner and dedicated reconciliation path
   (§12a); the ball is already in the 120 island.
5. Prove determinism with the RocketSim differential harness at 120 Hz.
6. Measure the 240 FPS client / 60 Hz network budgets; the car/ball island is
   already 120, so the marginal cost is removing the extra 240 Hz force pass.

**Do we need 120?** It is already there. The old spec framed this as a
migration, which was wrong. The remaining work is to keep the car's per-tick
math 120-aware and the network at 60; the wheel force is one computed set per
120 tick. For "fun but not exact" the current 120 island is enough; for 1:1 it
must be consistent, one pass, and deterministic.

## 12c. Camera

### R-RL-CAMERA-LIVE-TUNING-01 - Live safety and airborne framing

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | Rocket League seated chase and ball camera | `rl-freeplay-1to1.md`; `vehicleCameraSettings()` in `src/engine/engine-tick-camera.cpp`, collision query in `src/camera.cpp` | - | 2026-12-08 |

Numbers: `collisionPushbackM`=0.30, `collisionMinDistanceM`=0.90, `collisionResponseInPerSec`=12, `collisionResponseOutPerSec`=7, `distanceResponsePerSec`=18, `surfaceUpResponsePerSec`=12, `surfaceUpMaxStepDegPerSec`=120, `airPitchFollow`=0.35, `airPitchMaxDeg`=45, `minCarDistanceM`=1.40, `ballCam.minCarDistanceM`=1.40, `maxRelativeSpeedMps`=6, `maxAngularSpeedDegPerSec`=360, `distanceM`=2.20, and `ballCam.distanceM`=2.60 (`config/cameras/vehicle-camera.json`).

Good events: `vehicle.camera.applied` is emitted on each accepted config revision; `vehicle.camera.state` reports the current config values, `airborne=true` with `surface_up_from_world_up_deg` within 1° of world up during flips, a non-zero `air_pitch_applied_deg` and changing `car_pitch_deg` during an airborne flip, `collision_pushback_m`, `collision_budget_bypass`, and `collision_clearance_conflict=false` while a safe camera pose exists.
Bad events: stale values after an edit, camera penetration into the car or arena shell, airborne `surface_up` following car roll, a flip that leaves `air_pitch_applied_deg` at zero, a support-normal switch that moves `surface_up` more than `surfaceUpMaxStepDegPerSec` in one frame, or `relative_speed_mps` reported as zero on a collision/teleport frame when the rendered pose actually moved.
Falsifier: a live JSON edit is not reflected on the next camera update, or an airborne full flip rotates the camera roll with the chassis, or produces no pitch change at all.

The local seated Rocket League camera MUST read its presentation and safety
settings from `config/cameras/vehicle-camera.json` and apply a valid edit during
the current run without restarting or rebuilding. A change MUST take effect on
the next camera update and MUST NOT require leaving the vehicle mode.

The config owns the chase/ball-cam distance, minimum car clearance, world
collision margin and minimum collision distance, camera-distance response
rate, and surface-up response rate. These fields MUST be observable in
`vehicle.camera.state` alongside the effective distance, camera distance,
support/airborne state, collision result, and `snap_reason`.

When the vehicle is supported by the floor, wall, curved transition, or
ceiling, the camera up direction MUST follow the contacted support normal so
the camera stays on the arena-interior side of that surface. While unsupported
or airborne, camera up MUST remain world-up and MUST NOT follow the car's roll;
the chase camera pitch MAY follow a bounded fraction (`airPitchFollow`, clamped
to `airPitchMaxDeg`) of the car's pitch so an airborne flip reads as up/down
motion instead of a frozen horizon. This airborne rule is not changed by
collision or distance response tuning.

Support-normal transitions MUST rotate the up vector along the actual shortest
arc and MUST NOT interpolate the vector components through zero (opposing
normals). The per-frame up rotation is capped at `surfaceUpMaxStepDegPerSec`, so
a seam or support switch cannot snap the view. `surface_up_from_world_up_deg`
records the transition for evidence.

The collision path MUST preserve the configured world margin and maintain the
car-clearance floor whenever a pose satisfying both is available. Collision
safety has priority over the configured camera response speed. If a requested
pose cannot satisfy both clearances, the camera MUST choose a collision-free
pose and report the limiting condition in `snap_reason`; it MUST NOT silently
move through the arena shell.

Good evidence: `vehicle.camera.state` reports a live-edited value on the next
camera update; during an airborne full flip its up vector remains within 1° of
world up while `air_pitch_applied_deg` is non-zero and the view pitches with the
car; on floor, wall, and ceiling samples the camera has no car/world penetration
and records the configured collision margin. Bad evidence: stale configured
values after an edit, any camera point inside the car or arena collision shell,
airborne camera up following car roll, or a collision/teleport frame reporting
zero motion. The live scenario uses `rl_arena` and records
build/run identity; human visual acceptance remains separate.

- The chase camera must stay inside the arena collision shell while the car is
  on the floor, walls, curved transitions, or ceiling.
- `Camera::smoothCollision` samples the desired camera point and four offset
  probes (≈0.28 m radius), takes the nearest hit, and records it.
- The vehicle minimum-distance floor (1.4 m) must be clamped by the probe hit
  distance. The old order pulled the camera in and then pushed it back through
  the wall, which is why the camera left the ring.
- `vehicle.camera.follow` records `collision_hit`, `collision_distance_m`, and
  `camera_distance_m`. The accepted camera controls and responsiveness do not
  change.

## 12d. Arena containment and the goal recess

`containArenaVehicle` is a safety net, not a collision solver. It must clamp to
the **nearest valid region** (field or goal recess), never snap the car 7–9 m
across the field because it is a few centimetres outside the goal mouth.

- Field: `|x| <= 50.83`, `|y| <= 40.54`, `0 <= z <= 20.6`.
- Goal recess valid centre: `|x| <= 60 - carHalf + slop`,
  `|y| <= goalHalf - carHalf + slop`, `0 <= z <= goalHeight + 0.2`. The recess
  is behind the goal line. The goal *detection* volume in
  `config/maps/rl_arena.json` (`halfExtents.x = 1.0`) is a separate thing.
- Region selection may consider `|y| <= goalHalf + carHalf + slop` so a car
  just outside the post is pushed into the mouth instead of across the field.
  The clamp target remains the valid-centre bound above.
- Choose the region whose clamped point is closest to the unclamped point.
  Push a car that is behind the goal line but just outside the mouth into the
  mouth (small `y` correction), not across the field.
- Log `vehicle.out_of_world` with `region` (`field`/`goal_recess`), `was`,
  `now`, `correction_m`, `last_contact_normal`, and `goal_half`/`goal_height`.
  Gate the log at a real correction (>0.05 m), rate-limited.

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
8. 8–10 solver iterations, deterministic order;
9. bounded `vehicle.contact.torque` evidence every 30 ticks: per-cluster `r`,
   impulse `J`, `r × J`, the resulting angular-velocity delta, and triangle id,
   so an edge/goal contact's torque is auditable rather than inferred.

Slice status (2026-12-05): a **4-point persistent manifold** keyed by
body/triangle/local point, warm-started normal/tangent impulses, per-point
`r`/effective mass, friction clamp, restitution threshold, and
`btInternalEdgeUtility`-style shared-edge normal blending are implemented in
the shared solver. Car-world (0.3), car-car (0.1), car-ball (0), and ball-world
(0.6/0.35) materials are applied per pair; a wheel-supported chassis contact
uses zero restitution so wheel landings do not bounce, but the contact stays in
the manifold. The full persistent manifold set across all pairs remains the
next parity step.

## 14. Evidence and acceptance

Good events:

- `vehicle.landing`: 4 wheels, `tilt_deg <= 1`, `max_penetration_m = 0`,
  `support_plane_ok = true`, no `vehicle.physics.bounce_detected` within 10
  ticks. Also `flip_actual_rotation_deg_total` (quaternion delta accumulated
  from flip start through touchdown), `flip_reported_rotation_deg_total`, and
  `flip_cancelled`; actual is truth.
- `physics.wheel.pushback`: only `into_surface > 0` and
  `delta_v_mps <= into_surface_mps`; no separating row.
- `vehicle.flip`: `applied_limit` equals the live/profile cap (default 9.5);
  `actual_rotation_deg_total >= 350` for a completed forward/side dodge and no
  post-flip damping that stops the residual spin.
- `vehicle.flip.cancel`: `cancel_scale` decreases smoothly as the opposing
  stick is held; no instant zero and no `10 × dt` spin removal. The event
  records `damping_rate`, `spin_before`, and `spin_after`, and `vehicle.state`
  shows 90–95% of the flip spin gone within 150–200 ms.
- `vehicle.airroll`/`vehicle.state`: a roof- or chassis-supported car with stick
  input changes angular velocity and returns to wheels; no wheel contact is
  required for the stick righting path.
- `vehicle.out_of_world`: `region` is `goal_recess` or `field`; a near-post
  recovery is a small `goal_recess` clamp or no event, never a 7–9 m snap.
- `vehicle.stick`: `scale` matches the live override/profile and
  `accel_mps2 = scale × 6.5`; `source=wheel` and `wheel_contacts >= 1` on every
  row; the `wheels` array carries each ray origin, direction, distance/max
  distance, contact point/normal, triangle, suspension length/force, and
  `chassis_contact`; a boosted wall/ceiling run holds real wheel-ray contact
  continuously and adhesion ends on the first tick with zero contacts.
- `vehicle.side.recovery`: `target_roof`/`wheels_dot`/`roof_dot` show the nearest
  stable face, `rest_ticks = 24`, and `cooldown_until_tick` is 240 ticks later;
  the car ends on wheels or roof.
- `vehicle.camera.follow`: `collision_hit` true near a wall/ceiling and
  `camera_distance_m <= collision_distance_m - 0.3`.
- `vehicle.landing`: `first_contact` records chassis vs wheels.
- `vehicle.powerslide`: `lateral_speed_mps` grows, yaw rate responds, and the
  powerslide steering curve is blended by `handbrakeVal`; a medium-speed
  180° turn is tighter than normal steering.
- `arena.ball.contact`: exactly one authoritative server row per visible hit.
  Client rows record the **local predicted car** velocity, not the zero-velocity
  mirror. Rows carry `network_tick`, ball/car position, car orientation, ball
  angular before/after, and `server_simulated`/`client_predicted`.
- `arena.ball.dribble`: 10 Hz while the ball is above the car; carries
  `relative_position`, `relative_velocity`, `relative_vertical_speed_mps`,
  `ball_roof_clearance_m`, `bounce_count`, and the contact point/normal. A
  roof dribble must not grow `bounce_count`; the deterministic case is
  `rocket_dribble_v1` on launch mode 80.
- `vehicle.camera.state`: 10 Hz camera motion sample with position, target,
  distance, configured distance/height, yaw/pitch, linear/relative/angular
  speed, surface up, collision state, and `snap_reason`. `rocket_camera_rate_v1`
  caps relative motion and angular turn during sustained turns.
- `arena.ball.soft_correct`: `error_vector`, `correction_velocity`, and the
  local/server positions; a >0.25 m error is reduced over time without moving
  the pose.
- `vehicle.contact.torque`: every 30 ticks, per-cluster `r`, `J`, `r × J`, and
  the resulting angular-velocity delta for chassis contacts.
- Client ball prediction: in single-client freeplay, client/server ball
  position delta < 1 cm and velocity delta < 0.05 m/s during normal play; no
  silent > 0.25 m correction without a reset/goal reason.
- Tick math: `simulationTick` 120, `network_tick` 60; `air_time_seconds`,
  phase timers, boost drain, and pad display use 120 or per-second values and
  match wall time.
- `arena.goal.detected`: server row, score delta 1, ball reset.

Bad events:

- pushback with `into_surface < 0` or `delta_v_mps > into_surface_mps`;
- `vehicle.flip` angular speed above the live cap, or a completed dodge under
  ~350° when no cancel was requested;
- `vehicle.rest.edge` (an edge/corner is not an accepted rest);
- containment correction that moves a car from the goal recess to `|x| < 51.2`
  without a server reset/goal;
- a no-input full dodge whose actual landing rotation is outside 340–370°;
- `vehicle.side.recovery` that fires before `cooldown_until_tick`, does not
  choose the nearest face, or does not end on wheels/roof within 0.5 s;
- `vehicle.stick` with `wheel_contacts = 0`, a `source` other than `wheel`, or
  any applied adhesion while zero wheels report real contact
  (R-RL-WHEEL-ADHESION-01);
- `vehicle.physics.bounce_detected` with `rebound_mps > 0.05`;
- lateral slip that cancels all sideways velocity in one tick without load;
- client-only score or ball teleport;
- client ball contact with `car_velocity_before = [0,0,0]` (the mirror car);
- `arena.ball.hard_resync` without a `reason`, or at < 0.25 m without a server
  reset/goal;
- client/server ball divergence > 0.25 m without a reset/goal reason;
- car event airtime/phase timers that are 2× wall time (60 Hz math on a 120 tick);
- ball out of bounds without `arena.ball.reset`.

### 14a. Scenario assertion and result contract (2026-12-06)

`rocket_*` scenarios use explicit numeric assertion modes; the legacy
`event_field_at_least` / `event_field_at_most` aliases are rejected because
their any/all meaning was ambiguous:

| Mode | Meaning |
|---|---|
| `event_field_any_at_least` / `event_field_any_at_most` | at least one matching sample satisfies the bound |
| `event_field_all_at_least` / `event_field_all_at_most` | every matching sample satisfies the bound; zero samples fail |
| `event_field_last_at_least` / `event_field_last_at_most` | the last matching sample satisfies the bound |
| `event_field_any_between` / `event_field_all_between` / `event_field_last_between` | inclusive `minimum`/`maximum` range with the corresponding mode |

Scenario load also rejects a `rocket_*` event name or `wait_for_event` that is
not emitted by source, and rejects a non-`rl_arena` launch map. The runner
records both the requested and actual run map; a `rocket_*` result on any other
map is `INCONCLUSIVE`.

The compact result is a JSON file under the run's `scenario-results/`
directory. It must include:

- `test_id`, `build_id`, `game_generation`, `source_revision`, `run_id`, `map`;
- `seed`, `initial_state` (configured and observed);
- `expected`, `observed`, `result` (`PASS`/`FAIL`/`INCONCLUSIVE`);
- `first_divergence` with the first failed assertion/step and journal refs;
- `evidence` journal references;
- `reproduction` command/scenario/run/map;
- `expected_behavior` and the full assertion results.

The baseline on 2026-12-06 used generation 1067 and `rl_arena`:

- `rocket_settle_fuzz_v1`: FAIL (33 kicks, 14 reports, side/tilted rest
  observed, 19 timeouts).
- `rocket_rigidbody_settle_v1`: FAIL; the exact-45° edge box remains on an
  edge, and the flat control is face-supported but not sleeping at tick 1200.
- `rocket_rigidbody_settle_perturbed_v1`: FAIL; a 47.3° edge with 0.2 rad/s
  roll spin falls back to a ~44.6° edge and never reaches a face.
- `rocket_ball_hit_v1`: FAIL/INCONCLUSIVE because isolated command delivery
  did not execute (no `arena.ball.contact`).
- `rocket_goal_curve_v1`: FAIL on two `vehicle.out_of_world` rows after the
  map retarget.
- The other 11 command-driven scenarios were `INCONCLUSIVE` because the
  isolated `agent-command-file` was not consumed by the current client frame
  owner. A game-owned-frame command reader is now queued for build; see the
  2026-12-06 handoff.
- No command-driven pass is accepted until the command is delivered and the
  required event is observed.

### R-RL-SCENARIO-01 - Isolated RL scenario command and evidence contract

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | `rocket_*` scenarios on `rl_arena` | dev-loop scenario runner; `devscripts/dev-loop.py`, `devscripts/dev_loop/parallel_test_runs.py`, `src/engine/whole-game-entry.cpp` | - | 2026-12-06 |

Every isolated `rocket_*` scenario MUST deliver its queued command to the
game-owned frame that executes the scenario, MUST record the actual
`run.json` map, and MUST emit a compact result even when a command or wait
fails. A missing command delivery or a missing observation is
`INCONCLUSIVE`, never `PASS`.

Numbers: none; assertion modes and result fields are fixed, not tuned.

Good events: `dev-loop.command.delivered`; `scenario.finished` with
`verdict=PASS`; `physics.rigidbody.settle` with `stage=complete` and
`verdict=PASS` for the box control; a `scenario-results/*.json` file containing
`test_id`, `build_id`, `game_generation`, `run_id`, `map`, `seed`,
`initial_state`, `expected`, `observed`, `result`, `first_divergence`,
`evidence`, and `reproduction`.

Bad events: `scenario.step` with `result=failed` and a command timeout;
`scenario.finished` with `failure_kind=step`; `dev-loop.command.invalid`;
`physics.rigidbody.settle` with `verdict=FAIL`; a compact result whose `map` is
not `rl_arena`.

Falsifier: a command-driven `rocket_*` scenario reaches its required event
without `dev-loop.command.delivered`, or a result has no actual run map and
still reports `PASS`.

Baseline run `20261204_030120` (gen 1017, visible, client+server):

- 109 `vehicle.flip`; completed rotations 228.6°, 229.9°, 142.2° at cap 5.5 —
  no full flip.
- 47 dodges; 9 `vehicle.landing.edge`; 9 rests (all on wheels); 7
  `vehicle.side.recovery` (up 0.36 → 0.96 → 0.99), so edge assist fires but the
  target is world up, not the contact normal.
- 151 `vehicle.stick` samples at scale 2.5; wheel contacts fall 4 → 1, then
  adhesion is zero.
- 90 client `arena.ball.contact` vs 29 server. **All 90 client rows have
  `car_velocity_before = [0,0,0]`; all 29 server rows are nonzero** — the client
  ball is hitting the server-mirror car.
- Repeated `arena.ball.hard_resync` at ~4.3 m, one at **50.34 m** (`t=483.49`);
  52 m client/server ball position divergence at `t=483.57` (client at spawn,
  server at `(-50.2, 13.7, 1.33)`); client ball acceleration spikes
  50.4/50.3 m/s² at `t=483.5`.
- `simulationTick` slope ~119.5/s, confirming the physics island is already
  120 Hz.
- 16 `vehicle.camera.follow` samples with `collision_hit` (the camera probe is
  working).

Deterministic scenarios (RocketSim differential, same 120 Hz inputs):

| Scenario | Compare | Tolerance |
|---|---|---|
| flat throttle 0→5 s | car pos/vel/orientation | 1 cm, 0.01 m/s, 0.1° |
| powerslide turn | yaw, lateral slip, speed | 0.1 rad/s, 0.05 m/s |
| boost straight to supersonic | speed, distance | 0.05 m/s, 0.05 m |
| jump + dodge (no cancel) | actual rotation, cap, linear velocity | >=350°, cap ±0.1, 0.01 m/s |
| jump + dodge + cancel | `cancel_scale` trace, spin, orientation, linear velocity | smooth, no instant zero, 0.1°/0.05 rad/s |
| powerslide 180° at 10/15/20 m/s | time, radius, yaw | tighter than normal, 0.1 rad/s |
| wall/ceiling run | wheel contacts, stick scale, zero-contact rows | real contact on every adhesion row; no zero-contact drop |
| freeplay ball hit/dribble | client/server position/velocity delta | 1 cm, 0.01 m/s |
| flat/edge/one-wheel landing | rebound, wheel mask, penetration | rebound 0, mask correct, 0 |
| wall climb, ceiling traverse | contact mask, speed | 0.1 m/s |
| ball rest hit, wall bounce, goal | ball pos/vel, contact count | 1 cm, 0.01 m/s, 1 contact |

Final acceptance is the creator driving the visible run and accepting the feel;
the differential harness alone is not acceptance.

## 15. Remaining gaps (implementation order)

1. **Dodge rotation and cancel (P0).** Time-based torque, car-local axis,
   proportional cancel, actual rotation evidence, and residual-spin damping are
   in. Remaining: tune the 9.5 cap and `vehicle_cancel` rate against the
   creator's full-flip feel and prove actual landing rotation.
2. **Ball authority and prediction (P0).** Server authority, local-predicted
   ball, mirror-car exclusion, per-contact pose diagnostics, and the
   velocity-preserving correction are in. Hard snap is limited to a detected
   server reset pose or a >25 m safety divergence and records `reason`.
   Remaining: prove client/server convergence in single-client freeplay and
   decide whether replay is still needed. Baseline: 90/90 client contacts with
   zero car velocity, 29/29 server nonzero, 52 m divergence.
3. **120 Hz unification (P0).** The 120 island, vehicle callback, and ball
   already run at 120; the old double `rlParityWheels` call is gone and the
   remaining call is compute-then-apply. The 60 Hz math audit is done
   (`air_time_seconds`/120, boost `tickScale = dt*60`). Remaining: the
   differential proof.
4. **Edge recovery (P1).** Rocking threshold, 24-tick debounce, 240-tick
   cooldown, and nearest-face target are in; no `vehicle.rest.edge`.
   Remaining: prove the car ends on wheels or roof.
5. **Powerslide steering curve (P1).** Blend RocketSim's
   `POWERSLIDE_STEER_ANGLE_FROM_SPEED_CURVE` by `handbrakeVal`; add the
   handbrake long/lat friction factors. Baseline: only the normal curve is used.
6. **Wheel-contact adhesion (P0, R-RL-WHEEL-ADHESION-01).** Adhesion exists
   only while a real wheel ray contacts a wall or ceiling; zero current wheel
   contacts means zero adhesion (no grace, remembered normal, or chassis pull).
   Per-wheel ray/normal/suspension logging. Baseline: contacts fall 4 → 1 →
   zero at the floor-to-wall transition and the old grace pull hid the gap
   (`issue-3a955ae11568`).
7. **Friction circle cap (P2).** Bullet's `maximp = load × dt × frictionSlip`
   on the shared solver path.
8. **Goal detection and reset proof (P2).** Server-only score; harness proof.
9. **Remove wall-drive `solverLoss`** after 3/6 measurement.
10. **Differential harness and gold baseline (P2).**

Completed (2026-12-04 batch A gen 1024; batch B gen 1026, runtime proof
pending): air-control cap is 5.5 in both profiles (dodge stays 9.5);
`vehicle.landing` carries actual rotation through touchdown; cancel has
exponential residual-spin damping with `vehicle_cancel`; roof/chassis stick
righting is allowed without wheel contact; `containArenaVehicle` clamps to the
nearest valid region; `vehicle.stick` carries per-wheel ray data (the old
16-tick full-strength grace is superseded by R-RL-WHEEL-ADHESION-01); edge
recovery runs while rocking with a 240-tick cooldown and a
nearest-face target; `vehicle.contact.torque` logs `r`/`J`/`r × J`;
`arena.ball.contact` carries the per-contact poses/ticks and the ball uses a
velocity-preserving position correction; `rlParityWheels` is compute-then-apply;
and the build worker fails closed on live-source drift. Remaining: creator feel
proof, the controlled save-during-build failure-path proof, the persistent
manifold set, and the differential harness.

Completed earlier: pushback `min(into_surface, …)`, RocketSim lateral friction scale,
wheel width/debug view, persistent warm-started contacts, per-point lever arms,
linear+angular sleep. These already run inside the 120 Hz island; the
"60 Hz" wording in the earlier draft was wrong.

## 16. Decisions and non-goals

- Do not add a second physics engine as a blind fix. Implement the Bullet
  properties first; a Bullet car/ball island remains the documented fallback
  (`bullet-vs-mimita-parity-audit.md`) if the differential harness cannot match.
- Do not add cylinder colliders for wheels; RL uses rays.
- Bounded edge recovery is an explicit creator decision, not a substitute for
  contact physics: it applies only while rocking (speed < 2.5 m/s, angular
  < 3.0 rad/s) on a supported pose that is not a common four-wheel plane and not
  flat on the roof, after 24 ticks, with a 240-tick cooldown, and applies a
  torque + small hop toward the nearest stable face — never a pose snap. The
  trigger lives in the profile (`manualRightingEnabled`) and every application
  logs
  `vehicle.side.recovery`.
- Do not use speed compensation or pose snapping to hide a contact defect.
- Keep the creator-accepted controls and the current no-wheel-bounce decision.

### 2026-12-09 recovery rules (creator-approved)

#### R-RL-PROFILE-PARITY-01 — client and server use the same vehicle profile

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | single-client `rl_arena` free play and every RL test run | client mode/profile application; server vehicle spawn | - | 2026-12-09 |

The client local car MUST resolve the same `vehicle_profile` as the server for the active gamemode
before client prediction is compared with the server. `GamemodeRuntimeResolver::applyClient` applies
the mode's `vehicleProfile`; the deterministic `rl_soccar` fallback remains only for missing bindings.
Good events: `vehicle.profile.resolved` with the same `resolved_profile` on client and server, and
`client.vehicle.profile.applied` when the mode is applied. Bad events: client resolves the fallback
`rl_soccar` while the server resolves `rl_soccar_freeplay`, or any client/server profile mismatch in a
pinned run. Acceptance: a fresh `rl_arena` run shows `rl_soccar_freeplay` on both sides before any
ball or landing parity claim. Evidence/context: `ctx-23b023df2b46`; `issue-dbff2cfc9a6c`;
`issue-76c1a6c2ff82`.

#### R-RL-LANDING-EVIDENCE-01 — one landing event per fixed-tick touchdown

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | every RL vehicle landing | `src/vehicles/vehicle-system.cpp` landing detector | telemetry-gated detector | 2026-12-09 |

Landing detection runs every fixed tick, not only on the 30-tick telemetry sample. A supported run of
four real fixed ticks emits exactly one `vehicle.landing` for that airborne period; a subsequent
unsupported tick re-arms it. Good events: rear-first, front-first, roof and flat landings each emit
one event with `first_contact`, `impact_vz`, wheel mask and `settled_on_wheels`. Bad events: a landing
that stays supported but emits zero events, duplicate events for one touchdown, or an event whose
`first_contact`/wheel mask does not match the visible contact order. Acceptance: the three landing
scenarios each emit one event on the pinned generation. Evidence/context: `issue-8dae6f73881c`.

#### R-RL-BALL-CORRECTION-01 — every correction is attributable

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | client prediction and server authority for `arena-ball` | `src/network/multiplayer-physical-entities.cpp`; `src/network/server-packet-chat.cpp`; `src/vehicles/vehicle-system.cpp` | 4 Hz correction sample | 2026-12-09 |

Every applied ball correction is recorded with local tick, server tick, request tick, correction mode,
cause, contact/reset identity when present, client/server pose and velocity, correction size, render
offset and visible step. The client sends every car-ball contact impulse, either immediately or as a
bounded accumulated delta; the server dedupes by a mapped tick or contact identity, not by comparing
the raw client tick to the server tick. A correction above 0.25 m without a recorded reset/goal reason
is a bad event. Good events: one `arena.ball.soft_correct` row per applied correction (the existing
event name is reused; the row now carries local tick, last interaction tick and cause), matching
client/server contact counts, and the §14 `<1 cm / <0.05 m/s` normal-play delta. Bad events: a missing
correction row, an unattributed >0.25 m step, a dropped sustained contact, or a dedupe that never fires
across tick origins. Evidence/context: `ctx-e2a98978485b`, `ctx-acaa88771f13`; `issue-2beb0d13af90`.

A stale-snapshot replay is a separate bad event from a contact divergence. When the client's main
thread freezes, snapshots queue and are applied later in one frame; the resulting jump is not the server
contact phase and MUST NOT be diagnosed as one. The client rejects snapshots older than the measured
client/server offset plus 0.5 s, emits `arena.ball.snapshot.stale` with the rejected age, and records a
post-freeze catch-up as `resync_stall`. A `resync_stall` is still a visible jump and remains a bad event;
it is attributable to the freeze, not to ball authority. The freeze itself is fixed at its file-read
owner. Gen1158 evidence: `20261210_010036`, `010056`, `010115` (3.7-4.7 s stall, then a 4-5 m
`snap_divergence` with matching velocities).

#### R-RL-NO-ACTOR-DAMAGE-01 — vehicle-mode bodies are physics, not damage parts

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | `vehicle_freeplay` and `vehicle_arena` on `rl_arena` | `src/network/server-body-contact.cpp`; the mode config gates the mode scope | - | 2026-12-10 |

In these two modes the vehicle chassis and the `arena-ball` are rule-owned
gameplay bodies: their contact is physics only and they MUST NOT apply actor
body-contact damage. A seated driver MUST NOT receive actor body-contact
damage in these modes, because the driver's actor position is the seat anchor
inside the chassis and proximity there is containment, not a hit. The guard is
**mode-scoped**: on-foot victims and every other mode keep the existing
part-contact damage formula, and a seated actor remains damageable by hazards
that the mode defines. Blood/decals follow the mode's presentation flags.

Numbers: no tuned values; the existing per-part feature/angle damage formula is
unchanged for on-foot victims and other modes.

Good events: a driving `vehicle_freeplay` run emits `vehicle.attitude` /
`vehicle.state` / `vehicle.landing` with zero `impact.body_contact.applied` and
zero `server.damage.applied` for the seated driver; the positive control (an
on-foot actor struck by a moving physical part) still emits
`impact.body_contact.applied`; a non-vehicle mode keeps its damage behavior.
Bad events: any `impact.body_contact.applied` or `server.damage.applied` that
names a seated driver in these modes; a guard that also suppresses on-foot or
non-vehicle-mode damage; blood feedback at the seat. Falsifier:
`rocket_freeplay_no_damage_v1` fails, or the on-foot positive control stops
emitting damage.

Evidence/context: pre-fix run `20261210_154414_01` logged 2,478
`impact.body_contact.applied` (first t=10.19 / tick 361 at 3.2637 m/s, 80
damage; last t=564.36 / tick 33188); gen1177 added the rule-owned-body and
seated gates; `ctx-2d019bbbfa25`, `ctx-95fab8d211df`;
`issue-d1f8fbc9e984`, `issue-76c1a6c2ff82`.

Proof (2026-12-10, generation 1191, `code_hash ee7715a5…`): first driven run —
`rocket_freeplay_no_damage_v1` PASS on `20261210_185750` with 0
`impact.body_contact.applied`, 0 `server.damage.applied`, 137
`vehicle.attitude` and 10 `vehicle.state` rows at full throttle. The positive
control is still open: the generic non-vehicle scenario could not pin the
generation (`host load path does not match pinned DLL`) and a sandbox crate
probe stalled before active mode. Do not claim the mode-scope regression guard
proven until one non-vehicle body-contact damage row is recorded.

#### R-RL-WALL-SEAM-01 — seam contact exposes its real surface source

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | `rl_arena` shell/authored-block/ceiling seams | wheel ray/contact owner; map collision geometry | - | 2026-12-09 |

Every wall/ceiling wheel contact used for adhesion or grounded state records the surface source
(`glb` or authored block), solid id, triangle, normal, normal step, ray distance, suspension load and
the first loss tick. Adhesion still requires a current real wheel ray contact; a seam is fixed at the
geometry/normal owner, never by increasing the extra-reach envelope or sticky force. The
authored-block/GLB seam at y=+42 is normal-aligned (`normal_dot 0.9991`) and keeps 1-4 current wheel
contacts in `rocket_wall_seam_block_v1`; the remaining `wall_extra_reach` use (factor up to 1.41)
belongs to the wheel-hub-to-shell distance and the GLB bow, not to the seam. Do not remove or reduce the
envelope as a seam fix; the seam owner is the visual block/shell boundary and the GLB shell collision
face. Good events:
`vehicle.wall.seam` with a real source and 10+ grounded wall samples across the seam; `vehicle.special_case`
for every extended-reach, sweep-recovery or containment activation. Bad events: a stick row with zero
current wheel contacts, a seam loss with no ray miss or normal step, or a hidden envelope use with no
special-case row. Evidence/context: `ctx-e2a98978485b`; `issue-3a955ae11568`.

#### R-RL-BALL-TRAIL-01 — always-on 10-tick ball trail

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | `rl_arena` free play presentation | ball render owner | - | 2026-12-09 |

The arena ball draws its last 10 fixed-tick positions, always on in free play, with opacity linearly
decreasing from 0.5 at the newest sample to 0.0 at the oldest. The trail uses a fixed-size history and
must not allocate per render frame. Good events: `arena.ball.trail` at 1 Hz with sample count, alpha
start/end and the current speed; a static framebuffer shows 10 readable samples. Bad events: a
render-frame history, per-frame allocation, alpha outside 0.5→0.0, or a trail that hides the ball.
Evidence/context: `ctx-e2a98978485b`; creator approval 2026-12-09 (10 physics ticks, 0.5→0).

#### R-RL-CAMERA-NEAR-BALL-01 — ball-cam near-ball framing

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | seated RL ball cam | `src/engine/engine-tick-camera.cpp`; `config/cameras/vehicle-camera.json` | - | 2026-12-09 |

When ball cam sees the ball, the configured `ballCam.pitchDeg` base (creator-selected -7) is applied
and a bounded extra downward pitch increases smoothly as the ball gets close, so the car stays in the
bottom third and the ball toward the top third. All distance, height, pitch, FOV, near-ball distance,
falloff, extra pitch and response values are live JSON fields. `vehicle.camera.state` reports the
configured pitch, target pitch, extra pitch, ball distance and car screen margin. Good events: a live
edit changes the next camera update; near-ball framing keeps the car visible and the ball readable.
Bad events: the configured pitch ignored while the ball is visible, a hardcoded angle, or the car
leaving the frame. Evidence/context: `ctx-e2a98978485b`; creator approval 2026-12-09.

#### R-RL-ARENA-BOOSTPAD-ALPHA-01 — boost pads and car boost have separate alpha owners

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | `rl_arena` boost pads and car boost flame | map `boost_pads`; `config/effects/vehicle-boost.json` | - | 2026-12-09 |

Arena boost pads use a map-owned `alpha` (creator-selected 0.3, clamped 0..1, default 0.3) and are
drawn translucent. The car boost flame uses its own `config/effects/vehicle-boost.json` alpha
(creator-selected 0.2). The two values are independent and both live-reload. Good events: a pad JSON
edit changes the next rendered frame; the car flame keeps its own value. Bad events: changing the car
effect to fix the pads, an opaque pad after the edit, or a pad alpha outside 0..1.
Evidence/context: `ctx-667268510dd9`, `ctx-e2a98978485b`; creator approval 2026-12-09.

### Decision log

- **2026-12-13 — Three native physics source differences are measured behind
  one profile block, default off.** Decision: implement (A) the low-dot
  suspension relative-velocity zero branch, (B) hardpoint-velocity sampling for
  the friction curve input, and (C) contact-lever bilateral effective mass, each
  behind an independent `physicsExperiment` selector whose default is `false`;
  no other constant changes and no engine is imported. Rationale: the pinned
  source reduction (`docs/research/physics-parity/source-differential-2026-12-13.md`)
  shows three localised formula differences with exact scalar consequences
  (A: `relVel -40 -> 0 m/s`, impulse `100 -> 59.5833 N*s` at `denom=.05`;
  B: curve input `.1111098766 -> .1824285656`; C: front impulse
  `-18.4446307 -> -14.2772831 N*s`), while the reported gameplay symptoms are
  still unproven runtime defects. Independent selectors allow baseline,
  one-factor, pairwise and all-on trials from JSON hot reload after one build.
  Rejected alternatives: import RocketSim/Bullet (no evidence requires it and
  the native owner is the subject); change the values directly with no selector
  (loses the baseline and the creator review gate); remove MiMITA's
  anti-reversal damping or `12000*dt` caps (deliberate safety operations with no
  run evidence). Evidence/context: `ctx-5eb4237071f1`,
  `issue-9fcd3d35c0bc`. Falsifiable check: with all three selectors `false` the
  live per-tick trace satisfies the baseline equations and the applicable §14
  scenarios match the recorded baseline; with one selector on, only that
  treatment's oracle equation changes.

- **2026-12-10 — Use the Skyline as a render shell and expose the authoritative
  collision geometry.** Decision: the Nissan Skyline GLB is presentation only;
  the configured RocketSim-compatible chassis box and wheel queries remain the
  physics truth. The debug view must draw that box and actual wheel query rays,
  with arrow tips at the measured contact point (or the query limit on a miss),
  so decorative geometry cannot imply false contact. Rationale: the user needs
  to see exactly what the solver collides with while keeping reference physics
  values intact. Evidence/context: `ctx-2c5425b8af42`,
  `issue-76c1a6c2ff82`. Falsifiable check: on a pinned live `rl_arena` run,
  overlay box matches the transformed collider and every ray endpoint matches
  the journaled query/contact within 0.01 m; misses show no contact marker.

- **2026-12-10 — Contact kind is separate from contact geometry; envelope and
  sweep are evidence-only.** Decision: only a current-pose in-reach ray may set
  `grounded`, adhesion, drive, or air-control-off; the +0.20 m wall envelope and
  swept recovery stay visible/journaled and may keep side-drop
  wheel-before-chassis precedence, but cannot create the grounded state. The
  reference reach and all wheel numbers stay unchanged. Rationale: live run
  `20261210_154414_01` had 116 of 197 sampled wall-speed contact rows sustained
  only by the envelope (plus 458 `wall_extra_reach` and 234 `wheel_sweep` cases),
  so "grounded" was granted up to 0.2 m from the surface with zero suspension
  load, which explains wall-contact loss and side/tilted snags without any
  tuning. Rejected alternative: keep the envelope as grounded (hides the real
  contact gap and violates R-RL-WHEEL-ADHESION-01's real-contact requirement).
  Evidence/context: `ctx-95fab8d211df`; `issue-76c1a6c2ff82`.

- **2026-12-10 — The no-actor-damage guard is mode-scoped, not global.** Decision:
  chassis/`arena-ball` and seated drivers are exempt from actor body-contact
  damage only in `vehicle_freeplay`/`vehicle_arena`; on-foot victims and other
  modes keep the existing formula, and the positive control must keep emitting
  damage. Rationale: gen1177's blanket `seatedVehicleId != 0` skip made every
  seated player immune to every moving part in every mode, which is broader than
  the reported Rocket League symptom. Rejected alternative: leave the global
  skip (removes unrelated behavior outside the vehicle modes without evidence).
  Evidence/context: `ctx-2d019bbbfa25`, `ctx-95fab8d211df`;
  `issue-d1f8fbc9e984`.

- **2026-12-10 — Keep the two-gate debug activation, but make it observable.**
  Decision: the collision-debug view still requires the debug master plus
  `vehicle_wheels`, and the command logs an explicit "debug master off" notice
  when the overlay is requested without it. Rationale: the creator chose the
  existing two-gate behavior, but the silent no-op made `vehicle_wheels on` look
  broken. Evidence/context: `ctx-95fab8d211df`; `issue-76c1a6c2ff82`.

- **2026-12-10 — Profile parity at spawn is proven harmless; no packet field.**
  Decision: keep the deterministic `rl_soccar` fallback only for the short
  pre-mode spawn window and do not add a mode field to Welcome/Join packets.
  Rationale: gen1159 run `20261210_023305` resolved the client fallback at
  6.140 s, applied `rl_soccar_freeplay` at 6.912 s, and the first throttle input
  was at 8.489 s (first input at 6.115 s was neutral). No local prediction with
  driver input used the fallback profile, and the server had resolved
  `rl_soccar_freeplay` from 2.874 s. The remaining window is a stationary spawn
  with no ball contact. Evidence/context: `ctx-93de6f53d168`;
  `issue-76c1a6c2ff82`. Rejected alternative: a Welcome/Join mode field, which
  would cost a protocol/header fanout for no observed behavior change.

- **2026-12-10 — The gen1158 ball snap is a client-freeze/stale-snapshot
  replay, not a missing contact phase.**
  Decision: fix the blocking main-thread file open and reject stale ball
  snapshots by age before considering a server ball-contact event. Rationale:
  runs `20261210_010036`, `010056`, `010115` each froze 3.7-4.7 s in
  `basic_ifstream::open`, applied queued `server_tick` 608-640 snapshots at
  `local_tick` 868-880 with `snapshot_age_ms=0.5`, then snapped 4.281/4.339/
  5.665 m to the fresh snapshot while client/server velocities matched
  (`-0.36,1.11` vs `-0.33,1.02`). The server ball moved smoothly through the
  window. A contact event cannot explain identical velocity with a metre-scale
  position jump and would still require the same jump when the client resumes.
  The 1152 PASS run `20261210_001949` had only the 1.58 s startup stall.
  Evidence/context: `ctx-93de6f53d168`; `issue-2beb0d13af90`.
  Gen1159 proof: five consecutive handoff runs `20261210_023305`, `023402`,
  `023426`, `023452`, `023516` all have 0 `snap_divergence`, 0 visible step and
  0 stale-snapshot rows; the 1 Hz handoff p95 is 0.0435-0.0455 m. Car-hit
  `20261210_023539` is also 0 snaps. The remaining 1.5-2.6 s stalls are
  startup-only map/render loads, not the mid-run command-file freeze.
  Rejected alternatives: a reliable ball-contact event (does not fix a freeze
  and costs a ~192-source packet-header fanout); a larger position cap or more
  smoothing (hides a bad state and violates the guardrail).

- **2026-12-09 — Velocity/spin reset on the ball snapshot boundary.**
  Decision: the position correction stays bounded and smoothed, but when the
  position error is <=1.0 m (the snap threshold) and the server velocity or
  angular velocity differs by >0.01, the client adopts the server velocity/spin
  on that snapshot. This is a reset, not a spring; it is recorded as
  `velocity_adopted`. Rationale: handoff run `20261209_233446` showed the
  server ball rolling at (-0.39,1.21) while the client kept (0.25,0.86) after
  the position snap, growing a 5.481 m visible step even though both had floor
  contact. Position-only reconciliation fixed the pose but left the rolling
  state wrong. Evidence/context: `ctx-23b023df2b46`; `issue-2beb0d13af90`.
  Agreed by: creator (approved ball contact/rolling fix).

- **2026-12-09 — Validated client after-velocity adoption.**
  Decision: when a recent freeplay client contact request has a request-time
  ball position within 0.75 m and a before-velocity error within 5 m/s, the
  server adopts the client's after-velocity instead of adding a delta to an
  already-diverged server state. The server never adopts the client pose; the
  delta path remains the fallback and every row records
  `adopted_client_velocity`. Rationale: fresh run `20261209_231249` showed
  server before-state errors up to 2.38 m/s and four >1 m snaps; adding a delta
  to a different trajectory preserved the gap. Evidence/context:
  `ctx-23b023df2b46`; `issue-2beb0d13af90`; `issue-76c1a6c2ff82`.
  Agreed by: creator (approved handoff end to end).

- **2026-12-09 — Recovery values and owners approved.**
  Decision: apply the mode's vehicle profile on the client; move landing detection off the 30-tick
  telemetry gate; record every ball correction and send every contact impulse; add seam source
  evidence and fix the geometry/normal owner instead of increasing adhesion; set the front/rear wheel
  hub Y to 0.36/0.38 via `config/vehicles/octane_rl.json`; set arena boost pads alpha 0.3 and car boost
  flame alpha 0.2; make the ball-cam base -7 and add near-ball downward pitch/framing through
  `config/cameras/vehicle-camera.json`; add a 10-physics-tick ball trail from alpha 0.5 to 0.0.
  Rationale: the creator approved the recovery handoff and asked that the values be JSON-editable so
  they or an AI can tune them live. Evidence/context: `ctx-23b023df2b46`; creator approval in the
  2026-12-09 implementation session; `issue-76c1a6c2ff82`.
  Agreed by: creator.

- **2026-12-08 — Flip availability indicator follows the actual window.**

Decision: the dark-green flip marker is present only while the same
eligibility predicate that accepts the second jump/dodge is true, including
`airTimeSinceJump <= profile.jump.doubleJumpWindowSeconds`. As the remaining
window approaches zero, the marker darkens toward RGB `(1,1,1)`; when eligibility
expires by timeout, it clears/explodes and plays a dedicated expiry sound once.
Timeout expiry emits `vehicle.flip.expired`; using the flip remains the separate
`vehicle.flip.used` path. The current profile window is
`jump.doubleJumpWindowSeconds = 1.25` seconds. The user's ~1.5-second estimate is
not a replacement value. Keep fade timing/curve and the final sound asset
profile-owned and reversible; exact fade parameters remain open for visible
review. This is a desired-behavior record, not evidence that runtime behavior
already complies.

Good events: `vehicle.flip.available` only while eligible;
`vehicle.flip.expired` exactly once with `source=timeout`,
`window_seconds`, `elapsed_seconds`, `remaining_seconds=0`, and `sound_id`; the
marker clears after expiry. `vehicle.flip.used` remains the used path and must
not also emit timeout expiry.
Bad events: the marker remains after the configured window, expiry sound/effect
is absent or repeated, or timeout expiry is emitted when the player used the
flip. Falsifier: `flipAvailable` remains true after
`airTimeSinceJump > doubleJumpWindowSeconds`, or the visible marker does not
match the logged eligibility state.
Numbers: `jump.doubleJumpWindowSeconds` in
`config/vehicle-profiles/rl_soccar_freeplay.json`; a new profile-owned fade
setting must be selected during review before implementation.
Evidence/context: `ctx-acaa88771f13`; `issue-76c1a6c2ff82`.

- **2026-12-08 — Reversible Rocket League tuning stays profile-owned.**

Decision: use the existing vehicle-profile JSON owner for reversible wheel
envelope, contact-radius, and reach tuning, and make an edit directly when its
single canonical value and rollback are clear. Report the exact JSON key and
prior/new values. Do not add a duplicate setting or claim live tuning until a
profile reload is observed. The request that the wheels extend visibly beyond
the chassis still needs a measured render/collider comparison; no width value
was selected in this report.
Rationale: repeated hardcoded edits slow down simple calibration and obscure
which wheel shape the solver and renderer consume. A reversible config change
is safe only when its owner and reload path are known.
Good evidence: the profile key is read by both the relevant contact/render
owners, and a live profile reload updates the same wheel envelope in the
debug view. Bad evidence: a visual-only edit, a second source of truth, or a
restart-only value described as live.
Evidence/context: `ctx-acaa88771f13`; `issue-76c1a6c2ff82`.

- **2026-12-08 — Local freeplay ball corrections are all attributable.**

Decision: in one-client/local-server freeplay with no injected network
impairment, the ball follows one continuous trajectory with no visible snap.
The server remains authoritative. Every correction must have a recorded,
explainable cause tied to its input/contact identity and authoritative tick;
the local host is not assumed to have mathematically zero RTT. Preserve the
existing single-source pose and prediction owners while diagnosing the first
divergent state.
Rationale: the creator observed a ball whose client-predicted direction was
reversed by a server correction near a wall. This report does not identify the
first divergent owner or prove the symptom on the current generation.
Good evidence: matching client/server car-ball contact outcomes and continuous
rendered motion; every applied correction has a corresponding diagnostic with
reason, contact/tick identity, state delta, and visible-step measurement.
Bad evidence: a visible reversal/snap without a matching reason, an
unaccounted correction, or a correction hidden by diagnostic sampling.
Use the existing accuracy indicators in §2b (position delta `< 0.01 m`,
velocity delta `< 0.05 m/s`) in a pinned `rl_arena` run; measure local RTT and
keep runtime proof separate from human acceptance.
Evidence/context: `ctx-acaa88771f13`; `issue-76c1a6c2ff82`.

- **2026-12-05 — flip/dodge effects.** A normal dodge flashes bright red
  `(255,1,1)` for about one tick and plays the dodge sound at dodge start. The
  dark green `(1,123,1)` flip-available indicator lives at the base of the car
  between the wheels while a flip is available, refreshes a one-tick sphere
  each tick, and explodes when the flip is used. Bright green `(1,255,1)` is
  only the four-wheel ball flip reset and has its own sound. (Creator context
  `ctx-1092768b1e25`, `ctx-ad053253ae66`; issue `issue-9a83c12db29a`.)
- **2026-12-05 — RocketSim first, visuals equal collider.** Use RocketSim's ray
  plus collision radius and box chassis exactly. A wider beam or longer ray is
  a larger collision radius or reach, never a visual-only change. Remove
  MiMITA-only physics unless it is networking/authority or a safety boundary;
  every remaining exception emits `vehicle.special_case`. (Creator context
  `ctx-c67c0334ee10`, `ctx-ad053253ae66`.)
- **2026-12-05 — pass is 1:1 and server-authoritative.** The client sends its
  request-time car pose/velocity; the server plans from that state plus the
  current ball and prediction/speed, applies a ball velocity/spin, and acks.
  The client predicts the same plan locally. No pose teleport. (Creator context
  `ctx-c67c0334ee10`.)
- **2026-12-05 — geometry correction.** The chassis box already matched
  RocketSim `CarConfig` (`1.20507 × 0.866994 × 0.386591`, offset
  `0.138757 / 0.20755`); do not shrink it. The real mismatch was the front
  wheel: RocketSim is `0.125 m / 0.38755 m`, not `0.15 m / 0.36255 m`.
- **2026-12-05 — evidence-gated special-case removal.** Chassis contact
  suppression and the swept normal velocity cap are removed only with a
  pinned run proving no penetration/bounce. The sweep ray remains as
  `vehicle.sweep.near` evidence. If a RocketSim-identical car still tips on a
  2–3-wheel wall landing, keep one explicit, logged wheel-priority deviation.
- **2026-12-06 — ball contact request/replay.** The client may predict a
  car-ball hit; the server must see the same hit through a bounded contact
  request rather than a pose correction. Chosen because run `20261206_002739`
  proved the server missed 55/68 predicted hits and the resulting soft
  corrections (median 4.52 m) caused the beach-ball feel. Rejected
  client-authoritative freeplay ball because it would break the multiplayer
  authority contract; rejected server-only ball because it adds localhost
  latency and loses the responsive prediction. Falsifiable check: a pinned
  single-client run has comparable client/server `arena.ball.contact` counts
  and no `arena.ball.soft_correct` above 0.25 m outside a reset.
- **2026-12-06 — three-ray wheel envelope + profile scales.** A wheel is a
  ray plus collision radius; one center ray cannot represent the 0.22 m visual
  wheel width. Chosen: inner/center/outer rays across the width, plus
  `wheelContactWidthScale` / `wheelContactRadiusScale` /
  `wheelContactReachScale` profile knobs defaulting to 1.0, with the overlay
  drawing the real scaled envelope. Two wheels on a wall or ceiling count as
  support. Rejected changing RocketSim raw radius/rest because those are the
  reference numbers; rejected a sphere proxy because the reference is a ray.
  Falsifiable check: 2–3 wheel wall/ceiling landings count, all-four visual
  roof contact arms the flip, and wall driving keeps contact.
- **2026-12-06 — corner evidence before removing the last suppression.** Add
  `vehicle.contact.manifold` per-point `r`/impulse/`r×J`, then remove
  `wheel_floor_support_yield` in the same build. The debug chassis box must
  draw the actual collision shape, not a centered `halfExtents` box. Rejected
  adding recovery torque because the spec forbids hiding a contact defect.
  Falsifiable check: a car/box dropped on a corner tips under COM;
  `vehicle.rest.edge` stays 0; the overlay matches the resolved collision
  center/half extents.
- **2026-12-06 — journal visibility, not trace reduction.** Leave
  `vehicle_physics` trace on by creator choice; add a read-only journal-status
  tool instead. Evidence: run `20261206_002739` was 846 MB in 22 min, 523 MB
  from `vehicle.physics.tick`, and total logs were 9.69 GB against the 7 GB
  tree cap. Rejected silently lowering the trace level because the creator
  wants the detailed evidence available. Falsifiable check: the status tool
  reports per-run bytes, segment count, total vs cap, free disk, and top
  events without changing the journal.
- **2026-12-06 — canonical RL test map is `rl_arena`.** Every RL physics
  scenario, baseline, and proof run uses `rl_arena`; `arena1`/`arena2` results
  are not RL proof. Generic vehicle-arena probes may use another map only when
  they state that they test generic arena geometry and do not claim RL parity.
  The dev-loop scenario path rejects a `rocket_*` scenario that resolves to any
  other map, and the result records the actual run map. Falsifiable check: a
  `rocket_*` scenario launched on `arena2` is rejected; every accepted result
  has `map=rl_arena` from `run.json`. Context: user request 2026-12-06.
- **2026-12-07 — settling replay owns the authoritative body and is passive.**
  An explicit seeded settling initial state is a natural rigid-body drop: no
  randomized air-control, recovery throttle, or client pose/input may modify
  the server-authoritative probe vehicle until classification. Record the
  configured state and the first authoritative post-drop physics sample; a
  `vehicle.drop.fuzz` event alone proves only that a reset was requested. Scope
  the scenario verdict to `simulation_role=server_authoritative`. Evidence:
  DLL1092 runs `20261206_232117` and `20261206_232346` used identical seed/state
  but returned FAIL/PASS; in the failing run, server `vehicle.drop.fuzz`
  `PHYSICS_910` tick270 set `[0,0,3]`, `vehicle.physics.tick` `PHYSICS_915`
  tick270 observed it, then `PHYSICS_926` tick271 returned to the prior pose
  `[0.3445277,-7.8113732,0.1705532]`. The same tick in the passing run remained
  at `[0,0,2.9995489]`. The server had accepted a client pose at
  `NETWORK_108` tick255; packet adoption is therefore an uncontrolled input to
  this probe. Falsifiable check: two isolated runs on identical EXE/DLL, seed,
  and state produce matching server-authoritative traces through the first
  settle; any stable rest outside four wheels or roof fails. Issue:
  `issue-dad84e4e7c50`.

## 17. Path to accepted 1:1

**Phase 1 — dodge (P0).** Remove the 360° termination, make torque time-based,
apply it in the car-local frame, remove post-flip damping, make cancel
proportional, default cap 9.5 and live-tunable. Acceptance: `vehicle.flip`
actual rotation ≥350° for a full dodge, cap matches the live value, cancel
`cancel_scale` is smooth, linear dodge speed unchanged. This is independent of
networking and can land first.

**Phase 2 — ball prediction (P0).** Keep the server authoritative and the
client predicting. Make the client ball collide with the local predicted car,
not the server mirror. Replace the 0.15 position mix and 4 m hard snap with a
replay or velocity-preserving correction; snap only on a server reset/goal.
Acceptance: single-client freeplay client/server ball delta <1 cm / 0.05 m/s
during normal play; no >0.25 m correction without a reset/goal; one server
contact per hit; roof dribble is stable. This is not client-owned state; it is
a deterministic prediction of the same 120 Hz ball.

**Phase 3 — 120 Hz unification (P0).** The island, vehicle callback, and ball
already run at 120. Remove the 240 Hz double `rlParityWheels` call, split the
remaining call into RocketSim's two passes, and audit the 60 Hz math. Acceptance:
one car step per 120 tick, `simulationTick` 120/network 60, deterministic
differential against RocketSim, flat throttle/dodge/landing/wall/ball within
§14 tolerances, tick budget measured.

**Phase 4 — edge, wall, powerslide (P1).** Contact-normal edge recovery
(no `vehicle.rest.edge`), wheel-contact-only adhesion with per-wheel evidence
(`R-RL-WHEEL-ADHESION-01`), and the powerslide steering curve. Acceptance: no
stuck corner; wall/ceiling drive keeps contact; medium-speed powerslide U-turn
is tighter than normal steering.

**Phase 5 — N players and goals (P1/P2).** The same authority table with remote
cars; server-only score; goal reset proof. Freeplay is the single-client case of
the same contract, not a special architecture.

**Definition of done.** Every §14 scenario is green at 120 Hz, the client/server
ball delta is within tolerance in freeplay, no bad event fires outside a
documented failure path, the creator drives freeplay (including a roof dribble
and a goal) and accepts the feel, and the gold run is pinned.

**Why single-client freeplay should be exact.** With one client there is no
network latency: the server and client both run the same 120 Hz car and ball,
the server adopts the client car pose, and the client predicts from the same
constants. Any visible difference is a bug (ownership/reconciliation/order),
not an inherent cost of server authority. The 90/90 client ball contacts with
`car_velocity_before = [0,0,0]` (vs 29/29 nonzero on the server), the 52 m
divergence, and the repeated 4.3 m resyncs are exactly such bugs, not a reason
to make the client authoritative.

## 17. 2026-12-07 implementation decisions

- **Ball handoff is position-only.** Removed the total-velocity cap and the
  0.20 velocity mix from the `arena-ball` reconciliation. The server snapshot
  is age-compensated (`serverPosition + serverVelocity*age + 0.5*g*age^2`) and
  only the pose is corrected, by at most 0.05 m per snapshot. Velocity/spin
  change only on a reset or a >1 m divergence. Evidence: live run
  `20261207_190347_01` had 1558 corrections (p50 0.455 m, max 24.771 m), 28
  resyncs up to 51.14 m, and a 21.98/39.25 -> 18.56/33.15 m/s cut in one
  snapshot. Rejected keeping the spring with a smaller cap: any velocity spring
  ties ball speed to snapshot rate.
- **Ball snapshots are 60 Hz while the arena ball exists.** Ordinary
  entities remain 30 Hz. The client contact request now carries a delta
  velocity, not an absolute after-velocity; the server validates proximity
  (5 m), delta size (<=46 m/s), and same-contact dedupe before adding it.
- **Ball cap.** Creator decision: no linear ball cap in MiMITA. The per-entity
  `maxLinearSpeedOverride=0` bypasses the global 60 m/s object cap; a positive
  map `maxSpeed` restores one. This intentionally differs from RocketSim's
  60 m/s `BALL_MAX_SPEED`.
- **Ball spin.** Use RocketSim `BALL_MAX_ANG_SPEED=6 rad/s` and Bullet's zero
  angular damping, both map-config editable. The old 66 rad/s cap and 0.03
  angular damping were MiMITA rolling workarounds.
- **Wall adhesion (2026-12-08, supersedes the 16-tick grace).** Adhesion is
  generated only by current real wheel contacts on walls/ceilings
  (`R-RL-WHEEL-ADHESION-01`); zero current wheel contacts means zero adhesion.
  The 16-tick full-strength grace and the chassis-contact fallback are removed.
  The creator reported being stuck to the wall without wheel contact, and the
  pinned evidence in `issue-3a955ae11568` shows the car held ~0.5 m off the wall
  with `ray_hit=false`, so the grace masked a contact defect instead of fixing
  it. Boosted wall climbs must keep real wheel-ray contact; that failure is
  fixed at the contact/broadphase/envelope owner, not with a stronger pull. A
  temporary wall-drive regression while contact is repaired was accepted by the
  creator on 2026-12-08.
- **Jump hold.** Creator-selected 60 Hz tick model: 1-5 ticks minimum, 6-15
  linear ramp to maximum, above 15 maximum; release applies the current ramp
  value once and never latches. `immediateDeltaVelMps` stays the minimum and
  `extraJumpDeltaVelMps` is the additional delta-v at maximum.
- **Side dodge cancel.** Store the dodge input channels separately and compare
  only those channels. A deliberate opposite input (cosine magnitude >= 0.5)
  latches a full cancel: dodge torque 0 and flip-axis spin damped until
  landing. The old proportional `opposing` value was 0.15-0.37 in the live
  run, so `cancel_scale` stayed 0.63-0.85 and the spin stayed at the 9.5 rad/s
  cap.
- **Camera.** Vehicle chase position is built in a surface frame:
  distance along the look-back tangent, height along the support normal. On a
  wall this pushes into the arena; on a ceiling it pushes down. Ball cam has
  its own distance/height/pitch/FOV/stiffness and a 1.4 m car-distance floor,
  and the ball-cam pitch is clamped so the chassis stays in frame.
- **Camera live behavior.** Make car/world clearance and camera-distance/surface-up
  response settings live JSON controls. While airborne, keep camera up aligned
  with world up so a car flip does not lower or roll the view; retain support-
  normal framing while grounded on any arena surface. Collision safety remains
  authoritative over smoothing. Rationale: the hardcoded airborne 0.65 car-up
  blend makes the view follow flips, and the hardcoded collision/response values
  cannot be tuned in the active game. Evidence/context: user clarification in
  `issue-76c1a6c2ff82`; `R-RL-CAMERA-LIVE-TUNING-01`.
- **Analytic sphere (P1).** The ball no longer authors a 512-triangle proxy.
  `PhysicalEntityShape::Sphere` now has an analytic world contact path, an
  analytic sphere-vs-body/car pair path, a centre±radius world AABB, and the
  RocketSim `2/5 m r²` inertia. The spawn event records
  `collision_shape=analytic_sphere` and `collision_triangles=0`. A player-on-foot
  sphere contact remains outside the car/ball proof scope but the ball is not a
  mesh anywhere in the world or vehicle pair path.

- **2026-12-08 — airborne camera pitch follow.** The chase view keeps roll
  locked to world up, but pitches with a bounded fraction of the car's pitch
  (`airPitchFollow` 0.35, clamp `airPitchMaxDeg` 45) so an airborne flip reads
  as up/down motion; the previous fixed horizon was reported as "the camera does
  not move at all when you flip". Ball cam keeps its ball aim. The support-up
  blend is now an angle rotation capped at `surfaceUpMaxStepDegPerSec` (120),
  because `normalize(mix(upA, upB))` through opposing normals was the snap/jitter
  source. `vehicle.camera.state` adds `air_pitch_applied_deg`,
  `car_pitch_deg`, `surface_up_from_world_up_deg`, and
  `collision_budget_bypass`; collision/teleport frames now report the motion
  that actually rendered instead of zero. (Creator context
  `ctx-9ae3e1e34749`; issue `issue-76c1a6c2ff82`.)

### Playtest decisions 2026-12-08 (goal, seat, dribble practice, arena audit)

- **Goal crossing and render.** A goal scores only when the whole ball sphere has
  crossed the goal-mouth plane and fits inside the mouth
  (`depth <= halfExtents.x - radius`, `side + radius <= halfExtents.y`,
  `vertical + radius <= halfExtents.z`). The old surface-overlap box test scored
  ~1.8 m early. The client renders the part of the ball past the plane inside
  the mouth near-black `(1/255)` via `uGoalTintEnabled`/`uGoalPlaneX`; scoring
  stays server-authoritative. (`ctx-9ae3e1e34749`; issue `issue-76c1a6c2ff82`.)
- **Manual seat entry policy.** RL profiles keep `manualSeatEnter=true` (the F
  key enters and exits cars by default) but set `exitPrompt=false`, so the
  in-world "press F" prompt is off by default. The effective policy is emitted as
  `vehicle.seat.policy` (profile apply and blocked attempt): toggling only the
  JSON prompt or the default did not change the actual key path.
- **Air-dribble practice reset.** D-pad down (new `airDribble` binding, raw
  button 13) sends `va_air_dribble`; the server places the ball on the +Y wall
  rolling up at 5.5 m/s with matching spin and the car on the same wall at 5 m/s
  with full boost, at a fixed position every press. This is a practice placement
  (`arena.air_dribble.setup`), not a physics special case; the ball keeps its own
  contact solve afterwards.
- **Arena audit before fill.** Walls come from `assets/maps/rl_arena.glb`, not
  the authored block list. A "missing wall / no texture / ball escapes" report is
  first answered by `map.load-success.collision_normals` (wall_x/wall_y/floor_z/
  slope counts) and the material coverage event; only a missing shell or a hole
  is filled with flush geometry.
- **Reconciliation is not visible.** A small authoritative correction is applied
  to the physics pose and subtracted from `PhysicalEntity::renderOffset`, which
  decays to zero over 80 ms and is added only by
  `physicalEntityRenderTransform`. Physics, contact, and scoring keep the exact
  pose; the rendered ball/car eases instead of jumping. Resets/divergence clear
  the offset so a real teleport still snaps. `arena.ball.soft_correct` records
  `render_offset_m` and `visible_step_m` (0 for a smoothed position correction).
- **Fast wall climb.** The contact-loss window grows with speed (16 ticks at
  rest, up to 40) and, while a recent wall contact is bridged under
  throttle/boost, `wall.climbAssistScale` (0.45) cancels part of the outward
  normal velocity (capped at 4 g). This keeps a boosted floor-to-wall curve
  contact instead of leaving the wall ballistically; 0 disables it.

### Dribble and camera rate contracts (2026-12-07)**Roof dribble.** A ball resting on the car roof MUST move with the car and
MUST NOT accumulate repeated vertical bounces. Evidence is `arena.ball.dribble`
at 10 Hz: `ball_roof_clearance_m` near the ball radius (0.9125 m), stable
`relative_vertical_speed_mps`, and `bounce_count` not increasing after the ball
settles. The deterministic case is `rocket_dribble_v1` (launch mode 80). Bad
events: `bounce_count` keeps growing while the car holds still, or the ball
leaves the roof with no car input. Falsifier: a 2 s stationary hold with more
than one vertical sign flip.
The car-to-ball extra intent impulse is gated to `>= 3 m/s` relative speed
(`extraImpulseMinRelativeSpeedMps`) so a resting roof contact cannot feed
itself; the curve starts at 0.65 even at zero speed. Real hits remain above
3 m/s and still emit `arena.ball.extra_impulse`.

**Camera motion budget.** The chase camera MUST stay within the configured
`maxRelativeSpeedMps` (6.0) for its own motion around the target and
`maxAngularSpeedDegPerSec` (360) for yaw/pitch easing, except when
`snap_reason=respawn|teleport|collision`. Evidence is `vehicle.camera.state` at
10 Hz. The deterministic case is `rocket_camera_rate_v1`: sustained right and
left turns. Bad events: a sample above the relative or angular budget without a
snap reason, or a visible per-frame camera jump. Falsifier: a constant turn
produces a camera angular sample above 360 deg/s without a snap.

**Live camera safety tuning.** Rule `R-RL-CAMERA-LIVE-TUNING-01` owns the
camera's live clearance/response settings and airborne framing. Config edits
are presentation-only and take effect on the next camera update. Airborne
camera up remains world-aligned through a flip; supported wall/ceiling camera
up follows the surface normal. Collision safety cannot be relaxed into car or
arena penetration by changing response settings.

### 2026-12-15 presentation decisions (context `ctx-5694f72aee45`)

- **Camera.** Positional stiffness, rotational stiffness, velocity influence,
  distance, height, FOV, swivel speed, transition speed, collision behavior and
  world-up/surface-up blend are independent live JSON values in
  `config/cameras/vehicle-camera.json`. Positional stiffness `1.0` removes
  target lag. Camera roll stays world/support based and never inherits chassis
  roll. Minimum clearance never replaces configured framing distance.
- **Skyline.** `config/vehicles/skyline_rl.json` is the dedicated presentation
  preset and preserves the manually tuned shell scale/offset/rotation. The
  reference `octane_rl`/`rl_soccar` physics remains immutable. Native RocketGPU
  geometry is opt-in through `nativePhysicsOverride`; unsupported native
  properties are reported rather than silently accepted. Visual wheel
  transforms/dimensions are independent from physical hub/radius/suspension.
- **Debug.** `config/debug/rocket-league-debug.json` is the single persisted
  owner. The overlay uses effective solver/template geometry, gold hitbox, cyan
  rays, configurable thickness, origin sphere and endpoint arrowhead.
- **Ball.** Appearance remains the existing sphere by default. Visual radius,
  texture/model/material (where supported by the shader), trail, color,
  opacity and ground indicator are live presentation data in
  `config/effects/ball-trail.json`; physical radius remains in map physics.
- **Audio/effects.** Existing assets are reused. Authoritative RocketGPU state
  transitions emit cues; ordinary flip availability and airborne ball-derived
  flip restoration are separate events. `config/presentation/rocket-league-presentation.json`
  owns assets, pitch/volume curves, ranges and cooldowns. The shared pure curve
  evaluator is `PresentationCurve`/`evaluatePresentationCurve` in
  `src/audio/audio-map.h`; JSON owns parameters and Lua may subscribe later.
- **Invalid edits.** All presentation loaders retain the last known-good
  configuration on malformed JSON or missing files.

### 2026-12-15 input delivery, controller curves, and training rules

Context: `ctx-7d227e4d206f`, `ctx-e5c1d0f34a2b`, `ctx-e0abcd717956`,
`ctx-235b726efbe5`; handoff `docs/handoffs/2026-12-15-rl-gameplay-continuation-handoff.md`.

#### R-RL-INPUT-DELIVERY-01 — tick-indexed send/receive/solver/release trace

Every physical press and release of a player vehicle input must be attributable
through independent wall timestamps and physics ticks. Record, on transitions
only (never per frame for unchanged input):

- `vehicle.input.send` (client): `client_tick`, `client_time_ms`, `sequence`,
  `vehicle_id`, current and previous channel values, `changed` channel list,
  physical input magnitudes (raw stick/trigger/button values), and physical
  press duration in milliseconds and physics ticks for released channels.
- `vehicle.input.receive` (server): `server_tick`, `server_time_ms`,
  `client_tick`, `sequence`, `player_id`, `vehicle_id`, current and previous
  values, `changed`, `all_zero`, and `jump_held`.
- `vehicle.input.solver` (server fixed tick): `solver_tick`, `physics_tick`,
  `vehicle_id`, `phase` (`press`/`release`/`change`), applied and previous
  values, `first_input_tick`, `last_input_tick`, `first_release_tick`, press
  duration ticks, and the resulting velocity and angular velocity after the
  solver step.

An all-zero input packet is never suppressed when any channel was previously
nonzero. A release must be received by the authoritative server and applied by
the native solver on the first solver tick after receipt; a press and release
within the same tick window must not leave a latched nonzero control. Good
events: one send, receive, and solver row for each transition, with the first
solver tick receiving release and post-step velocity/angular velocity recorded.
Bad events: a pressed channel with no release trace, a release that produces no
server receipt, or a solver row whose native control remains nonzero after the
recorded release. Accuracy: engine input state and native RocketGPU
`lastControls` agree on the first release tick.

#### R-RL-INPUT-CURVE-01 — one live controller curve owner

`config/input/controller-curves.json` is the single owner for controller input
shaping and live per-player overrides. It is hot-reloaded while the process is
running; malformed JSON or non-finite values retain the last known-good
configuration. The shared numerical evaluator is
`evaluatePresentationCurve()` in `src/audio/audio-map.h` (presentation curve
owner); controller shaping reuses it rather than adding another interpolator.

Each shaped channel (`throttle`, `brake`, `steer`, `pitch`, `analogAirRoll`)
exposes: `lowerDeadzone`, `upperSaturation`, `responseCurve` (piecewise linear
points), `sensitivity`, and `releaseSnap`. Defaults preserve the accepted
response exactly: throttle/brake lower deadzone `0.02`, upper saturation
`0.85`, release snap `0.03`, linear curve, sensitivity `1.0`; steer/pitch lower
deadzone `0.10`, upper saturation `1.0`, linear curve, sensitivity `1.0`.
`players.<playerId>` entries override any subset of channels for that local
player id; all other players use the default profile.

`analogAirRoll` controls the R1/powerslide modifier's analog horizontal-stick
rolling, with `enabled`, source selection and its own curve parameters.
Square/Circle directional air roll remains binary `±1` and is never passed
through an analog curve or sensitivity multiplier. Good events:
`input.controller_curve.loaded` records source, profile, and effective values
on first load or live change; `input.controller_curve.applied` records the
player id, raw and shaped values for active channel transitions. Bad events:
binary roll magnitude other than `1.0`, deadzone leakage, non-finite output,
or a malformed reload replacing the last known-good config. Accuracy: at and
below the lower deadzone output is exactly zero; at full travel output reaches
`min(1, sensitivity)` along the configured curve; default profile output is
identical to the previously accepted linear response.

#### R-RL-INPUT-REFERENCE-01 — tick-duration matrices and RocketGPU reference

`rl_input_timing_probe` runs isolated temporary RocketGPU simulations and never
mutates live gameplay. It covers:

- throttle and brake magnitudes `0.01`, `0.05`, `0.10`, `0.25`, `0.50`, `1.0`
  for durations `1`, `2`, `3`, `6`, `12` physics ticks;
- binary directional air roll holds for `1`, `2`, `3`, `6`, `12` ticks,
  followed by release and verification that subsequent native controls are
  zero;
- each sequence is applied through the production input-to-control mapping to
  one instance and the exact same control sequence is stepped on an
  independently created RocketGPU reference instance from the same initial
  state. No momentum or angular velocity is artificially cancelled.

Good event: `vehicle.physics.backend.input_timing_probe` with `ok`, per-case
counts, `release_zero_ok`, `trajectory_match_ok`, maximum position/velocity/
angular-velocity deltas, and one row per matrix case. Trajectory match is
`<= 1e-4` in position (m), linear velocity (m/s), and angular velocity (rad/s).
Bad events: any mismatch, any nonzero control after release, or any case
omitted. This proves whether native physics is the source of an input
integration discrepancy separately from the input delivery trace.

#### R-RL-TRAINING-PERMISSIONS-01 — host-approved training actions

Training permissions are server-owned and default enabled. Host commands
`training on|off`, `training status`, `training allow|deny <playerId>
[once|session]`, and `training revoke <playerId>` never grant admin authority.
A host executes recognized training actions immediately. A non-host action is
queued (latest pending per player) with a chat notice and `training.request.queued`
until a host grants `once` or `session`; denied players are rejected. Every
host-approved action mutates authoritative RocketGPU ball/car state at the next
tick and emits `arena.training.*` or `arena.air_dribble.setup` evidence without
rebuilding the arena or changing solver constants. Good events: host command
ack, queued non-host request, approval application, and surviving authoritative
pose. Bad events: non-host training action applied without approval, approval
granting admin commands, or action lost on the next solver tick. D-pad bindings
are left pass, right wall air-dribble setup, down possession, and up defend
shot, one edge per press (`vehicle.input.local`, `arena.training.request`).
