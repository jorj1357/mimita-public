# RocketSim parity vehicle model (RL profiles)

**Status:** in review. This specification formalises the in-flight RocketSim
parity work and is the authority for further changes to the RL vehicle model.
**Owner:** vehicle physics (primary), collision, ball, networking (consumers).
**Reference:** RocketSim `c2baacb8f4b441dd8505e63c2aeb5a1679b60b02` (MIT),
checkout `C:\mimita-reference\rocketsim`; plan and inventory in
`external/rocketsim/PARITY-PLAN.md`.
**Supersedes for RL profiles:** the attitude-lock, wall-adhesion and scripted
settle-roll text in `docs/specs/vehicles/vehicles.md` §8/§14 and
`docs/specs/gamemodes/vehicle-arena.md` §11, where they conflict with this
document. The generic vehicle spec still owns non-RL profiles.

---

## 1. Intent

Reproduce Rocket League car and ball behavior as closely as practical inside
MiMITA's shared physical-object world. Study RocketSim and Bullet as concrete
references; implement the rules in MiMITA where practical, and consider
integration only when matched evidence shows it is the better route. Wall
driving, landing, rest and ball contact should emerge from the agreed forces,
shape contacts and recovery inputs.

The model is selected by `VehicleProfile::rocketsimModel` (JSON
`"rocketsimModel": true`). `rl_soccar` and `rl_soccar_freeplay` enable it; all
other profiles keep the legacy solver. The flag is the only switch; there is no
mode-ID branch in the vehicle system.

**Creator-approved target (2026-12-01):** reproduce Rocket League as closely
as practical first, then make intentional MiMITA changes. RocketSim and Bullet
are reference implementations for learning and comparison. Implement the
mechanisms in MiMITA where practical; integrating a library is allowed when a
measured comparison shows that it materially improves correctness or stability.
Do not treat the current MiMITA solver or an unverified RocketSim approximation
as the definition of intended behavior. Record each intentional deviation and
its human-approved reason here.

This is behavioral parity, not a claim of bit-identical retail simulation.
Every parity claim must name its reference, observable behavior, and evidence;
unknown proprietary details remain unknown rather than inferred as fact.

### 1a. Creator-approved handling contract (2026-12-01)

These choices came directly from the creator's answers and take precedence over
conflicting proposed values, event thresholds, loop scenarios, and mechanisms
elsewhere in this in-review document until those sections are reconciled.

- **Preserve:** controller camera and controls, air roll, and aerial movement
  already accepted in playtesting. Changes to ground/contact physics must not
  silently regress them.
- **Ground drive:** holding throttle or reverse on flat ground must produce
  continuous forward or backward motion without boost.
- **Wheel-first landing:** a landing supported by the wheels settles onto the
  ground with no upward bounce. Ball contacts, including a future wheel flip
  reset, are a distinct contact case and may bounce. The creator has not yet
  achieved a wheel flip reset in MiMITA; that behavior is unverified.
- **Roof-first landing and recovery:** the car remains overturned from physical
  contact. Holding throttle (R2) applies the intended recovery input and rolls
  the car back over in roughly 0.5-0.75 seconds. Boost alone does not right it.
  Do not add automatic righting unrelated to player input or contact.
- **Wall and ceiling contact:** releasing throttle while climbing a wall lets
  gravity carry the car backward/down; a sideways car slides down. A stopped
  car begins to fall when it has no supporting drive/momentum. Ceiling contact
  is brief unless continued momentum (for example, boost carried up the wall)
  supports it. Do not enforce permanent adhesion with a glue force.
- **Collision truth and inspection:** the debug view must show the exact
  collision shapes used by the solver, not render-mesh approximations, along
  with suspension rays/contact points, normals, center of mass, linear/angular
  velocity, and applied forces. Rendered body and wheel placement must be
  compared against those shapes before changing model scale.
- **Physics foundation:** vehicle work should improve the shared physical
  object foundation where the same defect exists (including boxes settling on
  edges rather than faces). Prefer general contact, inertia, friction, and
  constraint rules over vehicle-only patches.
- **Development loop:** implement one understandable behavior slice, inspect
  the mechanism and bounded event evidence, then let the creator drive it. If
  it feels right, expand to the next slice; if not, pause expansion and trace
  the first incorrect physical state. Automated math checks may diagnose
  mechanisms, but only creator playtesting establishes handling acceptance.

These are acceptance requirements, not an assertion that current code meets
them. In particular, roof recovery timing, wall adhesion, and zero-rebound
landing must be verified in the live game before numerical tuning is called
accepted.

### 1b. Engine and game physics references

This section is the reading guide for vehicle, collision and physical-object
work. The sources explain different layers; none except Psyonix's GDC material
is a first-party description of Rocket League, and that material is a talk and
slide deck rather than the game's source code.

| Reference | What it establishes | Limits and use here |
|---|---|---|
| [Psyonix, *It IS Rocket Science: The Physics and Networking of Rocket League* (GDC 2018)](https://media.gdcvault.com/gdc2018/presentations/Cone_Jared_It_Is_Rocket.pdf) | The Psyonix lead engineer describes Rocket League using Bullet, a 120 Hz fixed physics step, vehicle forces/friction, collision-box and wheel setup separated from visuals, and client prediction/server authority. | Best first-party public guide to design intent and selected implementation decisions. It does not publish all source, constants, or every collision rule. Treat only what the talk states as confirmed. |
| [RocketSim source](https://github.com/ZealanL/RocketSim/tree/c2baacb8f4b441dd8505e63c2aeb5a1679b60b02) and [RocketSim documentation](https://zealanl.github.io/RocketSimDocs/) | A standalone, inspectable recreation; the pinned project vendors a modified Bullet core and its `btVehicleRL` implements raycast wheel support and vehicle forces. | Community reimplementation, not Psyonix code and not proof of exact retail behavior. Use it to study a coherent working model and compare traces. The repository pin and license notes are in `external/rocketsim/README.mimita.md`. |
| [Bullet user manual](https://raw.githubusercontent.com/bulletphysics/bullet3/master/docs/Bullet_User_Manual.pdf), [collision dispatcher and shape-pair algorithms](https://github.com/bulletphysics/bullet3/tree/master/src/BulletCollision), [persistent contact manifolds](https://github.com/bulletphysics/bullet3/blob/master/src/BulletCollision/CollisionDispatch/btPersistentManifold.h), [internal-edge utility](https://github.com/bulletphysics/bullet3/blob/master/src/BulletCollision/CollisionDispatch/btInternalEdgeUtility.h), [shape margin API](https://github.com/bulletphysics/bullet3/blob/master/src/BulletCollision/CollisionShapes/btCollisionShape.h), and [raycast vehicle](https://github.com/bulletphysics/bullet3/blob/master/src/BulletDynamics/Vehicle/btRaycastVehicle.cpp) | Bullet uses a broadphase, a dispatcher that selects narrow-phase algorithms for shape pairs, contact manifolds, and a constraint solver. Its vehicle layer queries suspension rays and applies vehicle forces to a chassis body. Bullet also has mesh internal-edge handling; shape margin is a geometric/narrowphase concept, not ray-normal filtering. | A model for how specialized shape tests can share one world and contact solver. Bullet is a reference/integration candidate, not itself the Rocket League handling specification. |
| [Valve Source SDK 2013 physics-prop code](https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/game/client/physpropclientside.cpp) and [VPhysics initialization interface](https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/game/client/c_baseentity.h) | Public game code parses a model collision solid and asks the engine's VPhysics interface to create a simulated physics prop. | The Source SDK exposes game-side usage, not the underlying VPhysics engine implementation. It cannot answer exactly how the proprietary solver builds contacts or settles a crate. |
| [Roblox assemblies](https://create.roblox.com/docs/physics/assemblies), [collision fidelity](https://create.roblox.com/docs/workspace/collisions), and [network ownership](https://create.roblox.com/docs/physics/network-ownership) | Roblox treats connected parts as assemblies with shared mass/center-of-mass and replication ownership; mesh collision fidelity can differ from render geometry. | Useful product/API documentation for body grouping, collision-vs-visual distinction and network authority. It does not document Roblox's full solver internals. |

#### Shared collision architecture required in MiMITA

"One physics implementation" means one authoritative world and one consistent
body/contact pipeline, **not** one mathematical collision formula for every
shape pair. Bullet, like other mature engines, dispatches shape-pair algorithms
and brings their contacts to shared solver rules. A sphere/triangle test, a
capsule/triangle sweep and a box/triangle manifold need different geometry
math; they should still agree on world transforms, units, filtering, material
properties, stable surface identity, contact normal/point conventions, and the
common response rules.

The intended ownership is:

1. Static maps and moving bodies publish authoritative collision shapes into
   the same world and broadphase. A render mesh is not implicitly the collider.
2. Shape-pair narrowphase produces a common contact record (body pair,
   feature/surface id, point(s), normal, separation/penetration, material).
3. Dynamic body contacts (crate/world, car/world, car/ball, ball/world, and
   moving-body pairs) feed one consistent impulse/friction/restitution and
   positional-stability policy. Pair-specific values may differ; solver
   ownership and units do not.
4. Shared rigid-body sleep must account for linear and angular motion, stable
   support contacts, and residual penetration. It must not freeze a box at a
   visibly unsettled angle merely because its center stopped translating; a
   box resting on a flat floor should be supported by its face before sleep.
5. Raycasts, sphere/capsule sweeps, and vehicle suspension queries use the same
   shape database, transforms, filters, and surface identity. Their query
   geometry differs by purpose, but they must not invent a second copy of the
   arena or silently use a different seam/material rule.
6. A vehicle controller applies suspension, tire, drive, boost and recovery
   forces to its chassis body before that same body is integrated and solved.
   It does not separately teleport, depenetrate, or impulse-resolve the car.
7. A responsive character may remain kinematic capsule-versus-world with
   sweep-and-slide. It can share the world's geometry/query and seam policy
   without pretending that a kinematic capsule is a dynamic crate.

The same geometry must answer "what supports this wheel ray?", "what blocks the
chassis?", and "what did the map author place?" A visible edge with no matching
collision feature, or a contact correction whose normal disagrees with the
suspension support, is an observable geometry/contact defect. Debug view and
events must expose the exact solver shapes and support/contact records so
developers can compare those answers directly.

#### Raycast suspension versus physical wheel shapes

RocketSim's public recreation uses raycast suspension. A wheel ray is a line
query from the suspension hub along its travel; the wheel radius and suspension
length turn the hit distance into wheel compression. Spring/damper and tire
forces are applied to the chassis at a contact point. The rendered/derived
wheel position can then be placed from the suspension result. This is not the
same as a zero-radius wheel, and it is not a rigid spherical tire.

Four physical spheres are not the default parity choice. Spheres are simple to
collide but roll in every direction, so they need extra constraints/steering
and can create support or rolling behavior unlike a tire. Full wheel rigid
bodies add rotational inertia, hubs/constraints and more contact pairs. Start
with the referenced raycast suspension and a separate exact chassis hitbox;
compare wheel spheres only if a measured missing behavior requires them.

#### Ray support at mesh seams and contact consistency

Ray suspension is a support query followed by vehicle-specific spring, damper,
and tire-force calculation. It is not a persistent rigid-body contact
manifold. It must nevertheless use the same authoritative collision surface,
filtering, material, and feature identity as chassis/world and ball/world
contacts. The resulting support normal and point must be stable across adjacent
triangles that represent one continuous surface.

For an internal edge between coplanar or intentionally smooth triangles, the
query must not switch support normals merely because candidate ordering or a
small movement changed which triangle won. Use welded adjacency/feature data
and an internal-edge response normal, or an equivalent deterministic
neighborhood rule. Preserve a genuine sharp edge (for example floor-to-wall):
do not average across a real corner or blend unrelated surfaces. If multiple
nearby ray hits are considered, group only hits belonging to the same smooth
support surface and keep the selected hit, feature, normal, and force point
consistent. Diagnostics must expose the raw triangle, smoothed support normal,
surface/feature id, ray distance, and per-wheel force.

A collision skin/margin is not a substitute for this rule. A margin changes
the effective geometric boundary or tolerance of a shape/query and can change
ride height, suspension compression, resting gap, or overlap. It does not make
adjacent triangle normals agree. Do not add a blanket 0.01 m vehicle/world
skin to hide seam jitter. If a measured shape-pair defect needs a margin,
specify it for that shape pair and demonstrate the intended contact offset;
solve ray-edge normal discontinuity with topology/feature-aware smoothing.

The response contract is shared even when narrowphase is specialized: chassis,
ball, and moving-body rigid contacts use the common contact solver; wheel rays
feed vehicle forces into that same chassis body's integration. Do not apply a
second independent depenetration or support impulse for the same wheel contact.
Where both a wheel support ray and chassis contact are active, their debug
evidence must show which path owns the normal force so the car cannot be
artificially lifted, stopped, or snapped by duplicate/conflicting responses.

**Current-code audit (diagnostic, not acceptance evidence):** RL wheel rays
currently select the nearest triangle and retain its raw normal; equal-distance
ties retain whichever candidate is visited first. The arcade capsule sweep has
a separate seam-normal helper. This means the two paths can answer differently
at the same mesh seam. It is a concrete architectural mismatch to investigate;
it does not by itself prove the cause of any particular landing or wall snag.

---

## 2. Scope

In scope:

- the RL car force model: raycast wheels, suspension, drive, brake, coast,
  steering, lateral friction, sticky force, boost, jump, dodge, air control,
  auto-roll, auto-flip, clamps;
- the car/ball and car/world contact response where the RL pair values differ;
- the evidence contract for those behaviours.

Out of scope (separate specs/owners): rendering, HUD, audio, menus, netcode
rollback, replays, match rules, arena authoring beyond the collision surface.

---

## 2a. Spec as a magic wand

This spec states what must be true and how it is seen. The mechanism (raycast
wheels, substep, friction point) may change; the event contract and acceptance
may not. If the model is implemented 1:1 and every good event is observed with
no bad event outside the defined failure path, the behaviour must be visible
and felt; if it is not, this spec is wrong and must be amended.

## 2b. Evidence contract

Normal gameplay diagnostics are bounded: change-edge, sampled, or aggregated.
When the dedicated `vehicle_physics` category is set to `trace`, the explicit
vehicle trace exception records one complete row for every fixed physics tick
of every active Rocket League profile vehicle in that process. The common event
envelope is supplied by `StructuredLogger`; trace-specific identity and fields
are defined below. A missing or dropped tick makes that trace incomplete, not
evidence that no contact occurred.

### Existing vehicle events: what they do today

These are current source behaviors, not the future per-tick contract. Their
names and rates must not be mistaken for complete tick traces.

| Existing event | Current behavior | Current gap |
|---|---|---|
| `vehicle.state` | Periodic state snapshot with velocity, orientation, inputs, wheel mask and per-wheel grounded/compression/spin values. | Not emitted every physics tick; no complete ray/contact/force record. In the inspected live run, samples were about 0.1 seconds apart. The earlier 30 Hz description was inaccurate. |
| `vehicle.telemetry` | Slower state summary including position, velocity, attitude, support and inputs. | Aggregate only; cannot expose a one-tick stop or identify an individual ray hit. |
| `vehicle.bounce` | Periodic numerical chassis/wheel snapshot containing wheel hubs, ray distance, triangle ID, contact point/normal, compression, load and grounded state. | Despite its name it is not a detected bounce event, and it is not every tick. On a ray miss, `contactPoint` can remain from the previous hit; consumers must currently trust `rayHit`/`triangleId`, not that point. Rename this sample to `vehicle.wheel.sample` when migrated. |
| `vehicle.landing` | Emits after a previously unsupported vehicle becomes supported for several consecutive ticks; includes impact speed, tilt, wheel mask and an averaged support-normal Z. | It is delayed from first contact and does not include each wheel's ray query or every chassis contact. |
| `vehicle.contact.dump` | Emits only for deep chassis/world penetration, with position, velocity and a bounded list of triangle, point, normal and penetration records. | Not ordinary contact history; does not identify the source asset/collider for each triangle. |
| `vehicle.camera.follow` | Low-rate camera-follow configuration sample. | Does not record the camera pose on each render frame and cannot prove camera smoothness. |
| `vehicle.render.local` | Low-rate local car render/body and camera-position sample. | Does not record rendered wheel centers or per-frame suspension presentation. |
| `vehicle.jitter` / `jitter_probe` | A thresholded support-normal event and a separately enabled aggregate probe exist. | Neither is a full per-physics-tick wheel/contact trace; the camera probe is also aggregate evidence. |

The current `vehicle.bounce` snapshot also demonstrates why every field needs
an explicit validity flag: in its miss branch, the RL wheel update resets
`rayHit`, `contactTriangleId`, distance and compression, but does not clear the
old `contactPoint`. The new trace must write `contact_point: null` (or an
equivalent invalid marker) when `ray_hit` is false.

### Opt-in per-tick trace

**Toggle:** add a dedicated `vehicle_physics` structured-log category, default
`off`, to `config/debuglogger.json`. Setting only that category to `trace`
enables this trace; setting it to `off` stops it. Keep the general `physics`
category at its prior level. Do not put trace rows in a second vehicle log
file. Write them to each process's canonical `events.jsonl`.

**Scope:** on the server, trace every active RL-profile vehicle that the server
simulates authoritatively. On a client, trace its locally predicted/controlled
RL vehicle. Include `simulation_role` (`server_authoritative`,
`client_predicted`, or `client_mirror`) so a mirror sample cannot be mistaken
for a second authoritative solve. Do not emit these records for non-RL vehicle
profiles. A vehicle-ID filter may narrow a capture, but the unfiltered mode
means all RL vehicles in the process.

**Frequency and event:** emit exactly one `vehicle.physics.tick` event per
vehicle per fixed vehicle physics tick. If that tick performs internal vehicle
substeps, include their ordered results in a `substeps` array inside that row;
do not mistake an internal force substep for another fixed world tick. Do not
call a 10/30 Hz sample “per tick.” The event carries the complete ordered
wheel and rigid-contact arrays for the tick. One row keeps that tick's causal
chain together.

Each event must include:

- Identity: `vehicle_id`, physical `entity_id`, `network_id` when present,
  `simulation_role`, profile/model, local `physics_tick`, `substep_index`,
  `substep_count`, `dt_seconds`, and `trace_session_id`. Include the server
  tick or mapped server tick only when known; never synthesize one.
- Inputs and pose: throttle, brake, steer, handbrake/powerslide, boost input and
  charge, jump/air-control inputs, world position, orientation quaternion,
  forward/up/right vectors, center of mass, linear velocity, angular velocity,
  and sleep/kinematic/authority state. Preserve units in field names.
- **Each wheel ray:** wheel index; ray origin, direction and maximum length;
  candidate count; hit/miss and a reason code (`hit`, `no_candidates`,
  `no_triangle_intersection`, or a specific later rejection); hit distance;
  hit point or null; raw triangle normal and response normal; stable surface,
  collider/asset, triangle and feature IDs; ray filter/mask; suspension length,
  compression and compression velocity; grounded state; spring/damper impulse
  or force; tire/drive/friction impulse; slip ratio/angle; and wheel load.
- **Each chassis/dynamic contact:** contact owner and pair, surface/collider or
  other-body identity, shape/feature/triangle IDs, point, raw and response
  normal, separation/penetration, material/friction/restitution values,
  relative velocity, normal and tangent impulses, and positional correction.
  Record every contact actually submitted to the solver; if a bounded contact
  limit is exceeded, mark the trace incomplete rather than silently truncating.
- Response phases: linear/angular velocity and pose before wheel forces, after
  wheel forces, after chassis/world and dynamic contacts, and at the end of the
  fixed step. Include force/impulse totals by owner so a sudden speed loss can
  be attributed to suspension, tire force, chassis contact, containment, or an
  explicit gameplay correction.
- Completeness: monotonic per-process `physics_tick`, `trace_session_id`, and
  any capture gap/drop/overflow status. The logger's standard `run_id`,
  `instance_id`, `pid`, `process`, `event_id`, `seq`, `wall_time`, source and
  line fields remain authoritative.

`event_id` is already generated by `StructuredLogger` and is unique only within
its process/category counter. Consumers identify one row by
`(run_id, instance_id, event_id)` and compare server/client traces by shared
vehicle/network identity plus real tick mappings. Do not invent a globally
unique event ID by concatenating process-local counters.

**Presentation is separate:** physics rows are per physics step. To explain a
one-render-frame wheel pop or camera jitter, a separately bounded
`vehicle.presentation.frame` trace may record render frame ID, interpolation
alpha, previous/current physics poses, rendered chassis pose, each rendered
wheel center and suspension value, and camera position/orientation. Do not
pretend the 120 Hz physics trace is a 240 Hz render trace.

**Delivery and cost:** the fixed-tick path must enqueue a compact typed record;
it must not serialize JSON, wait on a journal mutex, flush, or write to disk on
the physics thread. Use the canonical logger's bounded asynchronous writer.
Required trace rows bypass sampling and throttling. If the queue, payload,
segment quota or journal write cannot preserve every row, emit a visible
`vehicle.physics.trace.incomplete` record with the first/last missing tick and
reason, stop claiming a complete capture, and expose the failure in the run
summary. Starting/stopping a trace records
`vehicle.physics.trace.started` / `vehicle.physics.trace.stopped`, including
scope, role, vehicle IDs, tick range, row count and completeness. Bound the
capture by configured duration and journal quotas; report logging overhead so
trace-induced tick degradation cannot be mistaken for ordinary physics.

**Implementation status (2026-12-01): v1 is partial.** The live code now has
the default-off `vehicle_physics` toggle and writes `vehicle.physics.tick`
once per RocketSim-profile vehicle fixed tick. Its snapshot phase is after
vehicle force calculation and before shared entity integration. The row
includes authority role, chassis pose/linear and angular velocity, inputs,
  powertrain/support flags, and each wheel's ray origin/direction/range,
  hit/miss, hit distance, contact point/normal as retained by wheel state, response normal (null on a miss), triangle ID,
suspension/compression/load/slip and point velocity. When the shared solver
finds vehicle chassis contacts, `vehicle.physics.chassis_contacts` records the
contact points/normals/penetration/triangle labels and before/after chassis
position and velocity plus positional correction. Vehicle dynamic-pair
narrowphase results (including car/ball) produce
`vehicle.physics.dynamic_contacts` with both entity identities, up to 32
manifold candidates, the aggregate solver contact, and before/after position
and velocities. Those rows share the standard process-local `event_id`;
correlate using entity/network IDs and `physics_tick`.

The current implementation uses the logger's nonblocking `tryWriteEvent()` path
and has no per-tick worker queue. It constructs JSON on the physics thread;
write cost and drop rate have not been measured. Vehicle event IDs use a
monotonic process-local sequence, so gaps can indicate dropped writes, but v1
does not emit a loss reason or exact missing-tick range. Duration/vehicle
filtering, force-stage snapshots after integration, pair material and impulse
details, per-triangle ray rejection, stable surface/feature IDs, and the
render-frame presentation trace remain unimplemented. The ray row reports the
wheel state's retained hit/contact data, not broadphase candidates or a raw
pre-response normal. Pair narrowphase candidates are capped at 32 and carry an
explicit truncation flag. Do not interpret v1 as a complete capture when tick
sequences have gaps.

### Transition and summary events

The per-tick row is the detailed source of truth. Keep these compact, useful
episode markers in addition to it:

| Event | Emit when | Key fields |
|---|---|---|
| `vehicle.physics.support.changed` | Wheel-ray mask or chassis support owner changes. | old/new wheel masks, old/new support owner, per-wheel hit IDs/normals, physics tick |
| `vehicle.physics.speed_collapse` | Speed sharply falls within adjacent physics ticks. | before/after velocity and speed, delta, held inputs, contact/impulse IDs, correction owner |
| `vehicle.physics.landing` | First wheel/chassis contact after unsupported motion; later settle is a separate transition. | first-contact tick, each wheel hit, chassis contacts, impact velocities, tilt, normal and settlement result |
| `vehicle.physics.surface.transition` | The supporting surface identity or surface class changes. | old/new surface/collider/feature IDs, normals, wheel mask and tick |
| `vehicle.physics.trace.incomplete` | Any required tick row is lost or truncated. | missing tick range, expected/accepted counts, queue/quota/write reason |

These event names and fields are required future work; their existence in this
table is not a claim that current code emits them.

### Good events

| Event | When | Fields | Proves |
|---|---|---|---|
| `vehicle.wall_drive.server` | server test armed/disarmed | vehicle_id, enabled, seed | the authoritative test actually ran |
| `vehicle.surface.transition` | surface kind changes | from, to, normal, contact_part, point, speed, boost, tick | the wall/ceiling/fall sequence happened |
| `vehicle.state` | existing periodic sample; not per tick | surface_kind, wheel_mask, velocity, speed_mps, boost_input, up | low-rate state only; see opt-in `vehicle.physics.tick` for full trace |
| `vehicle.rest` | body sleeps | up_dot_world_up, wheel_mask, settled_on_wheels | legal rest on wheels or roof |
| `arena.ball.reset` | reset command | network_id, position | ball returned to spawn |
| `arena.ball.pass` | pass command | distance, speed, lead, car_speed, target, spin | predictive pass |
| `arena.ball.contact` | car-ball contact | velocity before/after, car velocity/angular before/after, contact point | ball weight and car angular reaction |
| `vehicle.flip.reset` | four wheels touch the ball | vehicle_id, flip_resets, height | flip reset armed |
| `map.surface.materials` | map load | batches, untextured_batches, materials | arena is textured |
| `vehicle.camera.applied` | first vehicle frame | fov_deg, distance, height | 110 FOV configured |
| `vehicle.supersonic` | 22/21 m/s hysteresis | enter/exit, speed, ticks | boost-only top speed |
| `vehicle.reconcile` | client correction | dpos, dvel, cause, accepted | every correction is explained |
| `vehicle.loop.phase` | each loop segment ends | phase, duration, min_speed, max_penetration, bounce, corrections. **Rows are per `vehicle_id`** — a server with two RL cars emits two rows per tick, so filter to the driven car before counting loops | one row per wall/ceiling/fall/roof/opposite-wall segment |
| `vehicle.contact.dump` | current event; deep chassis/world penetration only | entity_id, position, velocity, bounded contacts with triangle, point, normal, penetration | a deep world contact was captured; it is not a complete contact history |

### Bad events

| Event | When | Fields | Means |
|---|---|---|---|
| `vehicle.penetration` | deep chassis contact | max_penetration_m, part | geometry/contact defect |
| `vehicle.out_of_world` | containment project | position, correction | escaped the field |
| `vehicle.jitter` | raw support normal step >20 deg | normal_dot, step_deg | seam/solver jitter |
| `vehicle.rest.tilted` | sleep out of the accepted band | up_dot, wheel_mask | illegal rest pose |
| `vehicle.physics.bounce_detected` | required future transition event; any positive wheel-ground rebound at logged precision | contact_part, support_transition, vz_before, vz_after, apex | wheel-supported touchdown bounced |
| `vehicle.loop.phase` | `min_speed` below supersonic on a straight or loop duration > 20 s | phase, min_speed, duration | the loop slowed or stalled |
| `vehicle.reconcile` | dpos > 0.03 m or dvel > 0.3 m/s | dpos, dvel, cause | unexplained divergence |
| `arena.ball.extra_impulse` | more than once per 2 ticks | tick, car id | extra-impulse spam |
| `arena.prediction.divergence` | client/server ball mismatch | magnitude, tick | ghost-ball condition |
| `map.surface.materials` | `untextured_batches > 0` | count | black/invisible arena |
| `vehicle.wall_drive.server` with 0 wall samples | run end | samples | the test never reached the wall |

### Accuracy indicators

| Indicator | Bound |
|---|---|
| loop speed while boosting | supersonic (22 m/s) on straights; peak 23; no zero speed longer than 0.2 s |
| loop period / count | ≤ 20 s per loop; ≥ 2 full loops in 60 s |
| random turn | ±10 deg heading, every 300-900 ticks, after wall/ceiling contact |
| wall run ceiling height / samples | z ≥ 19 m with contact `normal_z ≤ -0.5`, ≥ 10 samples; the rounded top fillet counts, so `surface_kind` alone is not the test |
| wheel-ground landing rebound | 0 m at logged precision; four-wheel rest within 1.5 s |
| server/client correction | dpos ≤ 0.03 m, dvel ≤ 0.3 m/s |
| steady camera angular acceleration | ≤ 2.0 deg |
| steady rendered raw lag / vehicle accel | ≤ 0.05 m / ≤ 0.05 m |
| car angular change on a clean ball hit | > 0.05 rad/s |
| ball pass lead / speed | 0.45 s, 10-45 m/s |
| jitter probe rate | ≥ 30 samples/s |

### Human-established behavior before automated gates

Passing the events below proves that a path ran and that its measured fields
met their bounds; it does not prove that the car feels or behaves like Rocket
League. No AI-authored scenario, synthetic test, or event-only report may
declare a new driving behavior correct before the user has driven and accepted
that behavior in the live game.

For each unfamiliar or disputed behavior, the order is:

1. Record the human-observed failure and exact control/surface situation.
2. Agree on the intended observable result here before implementation.
3. Run the real game with the user driving; adjust one owner or parameter
   group at a time until the user accepts the result.
4. Repeat the accepted behavior in at least three separate human play sessions
   across launches/builds, recording run identities and the user's verdict.
5. Only then derive a focused automated regression from the accepted behavior.
   It may guard that case and report diagnostics; it cannot replace later
   hands-on acceptance of novel changes or establish general handling by
   passing alone.

Human acceptance covers these cases separately, with the expected result
beside each action:

| Human action | Expected observable result |
|---|---|
| Hold throttle alone on flat ground | Car accelerates forward without requiring boost. |
| Hold boost alone while level on flat ground | Car travels nose-forward; boost does not add yaw, pitch, or roll input. |
| Steer/turn on flat ground and across ordinary seams | Four-wheel support remains stable; an ordinary seam does not arbitrarily flip the car. |
| Drop onto level ground wheels-first | One contact transition to stable support, zero wheel-ground rebound, then rest on all four wheels. |
| Drop onto roof | Rest fully on roof; no partial roof/edge/corner pose. |
| Drive toward a wall with throttle/boost | Wheel adhesion carries the car up the wall without requiring an air-launch. |
| Jump, dodge, and air-roll | Human reviews input timing, axes, rotation, and landing separately; no automated pass is accepted as feel approval. |
| Inspect car while supported | All four wheels can contact the ground; compare apparent wheel/body dimensions before proposing a scale change. |

Mark a case `NOT_COVERED` when the human did not exercise it. The current
`vehicle.*` events remain diagnostics, not a substitute.

### Performance gate

Rocket League work shares `docs/specs/performance/performance.md`: every
accepted client frame is at or below 4.167 ms (240 FPS), and at least 99.99%
of authoritative fixed ticks complete within 16.667 ms (60 Hz). Report actual
workload, percentiles, outliers, pinned artifacts, and client/server journals
separately. A healthy vehicle test with an idle server does not prove NPC-heavy
server performance; an NPC scenario does not prove vehicle handling. Do not
attribute a regression to the vehicle model until a matched workload
identifies the first over-budget owner.

## 2c. Reference-derived hypotheses and intentional deviations

RocketSim values and behaviors are comparison hypotheses, not requirements by
default. Measure them against MiMITA's units, contact geometry, and observed
play before adopting them. A deviation needs a reason, measurement, and entry
in the Decision log. The creator-approved contract in §1a wins when older
reference-derived proposals below disagree with the intended handling.

| Tweak | Why | Observable |
|---|---|---|
| Wheel colliders enabled | RocketSim's wheels are raycasts; emergent wheel/face/corner hit strength needs real contact geometry | a ball hit on a wheel transfers less than a face hit, which transfers less than a corner hit |
| Steering response/deadzone/return tuned | RocketSim curve is the base; the input response is tuned for feel | the car turns as fast as the curve allows; no snap or dead zone |
| Chassis/world restitution | compare with RocketSim after separating chassis contacts from wheel suspension support | chassis impacts are measured separately; wheel-first landing has no upward rebound |
| Random-turn test driver | the loop needs controlled randomization | ±10 deg every 300-900 ticks |
| 120 Hz entity step | current implementation uses 120 Hz entity substeps; verify against the reference and measure stability before treating this as an invariant | stable rest and landing without duplicate force application |

**Wall/ceiling acceptance:** use the behavior in §1a. Older boost-only loop
requirements below are diagnostic proposals only; they do not authorize a
dedicated wall/roof adhesion rule or override the creator's gravity and
momentum expectations.

## 3. Tick and ordering contract

The world fixed tick stays 60 Hz. For a `rocketsimModel` vehicle inside one
60 Hz vehicle update the order is:

1. mirror branch (`serverMirror && !clientPredicted`) returns, unchanged;
2. `tickVehicleWallRun(state, simulationTick)` sets `pendingInput` **before**
   decoding. This ordering is mandatory: setting it after the force layers let
   the network write overwrite it and the server test car never steered;
2a. pose authorship: while a scripted test driver owns a vehicle
   (`isVehicleTestDriverActive`), the server refuses client pose adoption for
   that vehicle (`vehicle.pose.rejected`, reason `scripted_test`, rate-limited).
   The server must own the car for the test's duration. Measured without this
   rule on gen 910/911: `vehicle.pose.accepted` teleported the driven car from
   8.5-9.8 m back to the client's asleep kickoff pose about once per second;
3. input decode and `inputOverride` expiry, then per-field `state.*` input;
4. `rlParityWheels(state, spec, profile, dt/2, world, candidates)` **twice**
   (120 Hz force substep);
5. `updateArcadeControls` with the legacy drive, wall assist, attitude lock,
   settle-roll and lateral bleed gated off for this profile; jump, dodge, air
   control, boost, sticky and telemetry remain;
6. anti-roll, differential and aero (anti-roll is zero for the RL template);
7. rest latch and state/telemetry;
8. the shared fixed physics step (`advanceKinematics`) runs once.

The substep is two force evaluations of one car inside one tick, not a second
world and not a render-rate change. It is the documented exception in
`docs/architecture/collision/collision.md`; other actors, damage and weapon
collision remain 60 Hz.

### 3a. Car contact substep (corrected 2026-11-30)

The entity island **already** advances at a fixed 120 Hz
(`PhysicalEntitySystem::advanceKinematics`, `kFixedDt = 1/120`, two steps per
60 Hz tick, vehicle chassis included). So the car's kinematic/contact step is
not 60 Hz and no further substep is required. What the gen 918 measurement
actually shows is the **discrete bound of a 120 Hz step**:

- 23 m/s is 0.19 m per 120 Hz step, which matches the measured
  0.15-0.24 m `vehicle.penetration` on wall impacts. That is the floor of what
  a discrete step can do, not a 60 Hz defect.
- The 0.44 m `vehicle.penetration` in the top corner happens at 0.3 m/s, so it
  is a **resolution** failure (sustained overlap in a curved corner), not a
  step-rate failure.

Contract for the next mechanism:

- Add a swept chassis check for `rocketsimModel` cars: segment sweep along
  `velocity * dt` from the pre-step transform, clamp to the first hit, then let
  the normal contact resolve. Expected effect: impact penetration ≤ 0.05 m at
  23 m/s instead of the 0.19 m discrete bound.
- Resolve the sustained corner overlap separately (projection out of the
  manifold that the resolver leaves at 0.3 m/s), so a car resting in the top
  corner does not stay 0.44 m inside geometry.
- Both are `source=chassis_contact` improvements and must keep
  `vehicle.penetration` emitted so the gain is measured, not assumed.
- The step stays 120 Hz for the entity island; no second world, no render-rate
  change, no per-frame collision work.

---

## 4. Data shape

All new per-vehicle state is DLL-local and keyed by `VehicleState::id`; the
pinned `VehicleSystem`/`VehicleState` layout does not change.

```
struct RlParityContact {
    bool      contact;
    glm::vec3 point;      // world contact point
    glm::vec3 normal;     // surface normal toward the car
};
gRlParityContacts: unordered_map<uint32_t, array<RlParityContact, 4>>
```

Per wheel the existing `VehicleWheelState` carries `grounded`, `contactPoint`,
`contactNormal`, `load`, `compression`, `suspensionLength`, `steerAngle`,
`spinVelocity`, `spinAngle`; no new layout.

Constants live in `src/vehicles/rl-constants.h`, each with a RocketSim source
tag. The JSON profile owns the runtime surface; the header is the compile-time
contract and the parity harness reads it.

The contact pair shape is a `(friction, restitution)` override at the
entity-pair contact, selected by the two `PhysicalEntity::persistenceId`
values. No new entity fields.

---

## 5. Model contract

### 5.1 Ray and suspension

- Ray direction is the chassis local down (`wheel.suspensionAxis`), length
  `rest + travel + radius - 0.05`, where
  `rest = templateRestLength - 0.12` (RocketSim subtracts
  `MAX_SUSPENSION_TRAVEL` before adding the wheel).
- Contact normal is flipped toward the car; suspension length is
  `dot(hub - point, chassisUp) - radius`, clamped to `rest ± travel`.
- Force is applied at the **contact point** along the normal. The spring is
  `500 * front/back force scale (35.75 / 54.265)`, damping is
  `2.5 * critical` for the direct-impulse port, and compression damping is
  clamped so it cannot reverse the approach in one tick. The clamp is a
  deliberate port adaptation; Bullet's 25/40 coefficients assume its own solver.
- A fixed 120 Hz substep is required; a single 60 Hz step pogoed the car
  (measured z 0.17 ↔ 0.31 on gen 901).

### 5.2 Drive, brake, steer, friction

- Throttle alone on the ground MUST produce forward acceleration without boost.
  Boost MUST contribute forward thrust along the car nose and MUST NOT itself
  add yaw, pitch, or roll input. Contact forces may still rotate the car when
  an actual collision occurs.
- `realThrottle = throttle`, or `1` while boosting with charge.
- Drive is per contact wheel along the surface tangent:
  `4.0 m/s^2 * DRIVE_SPEED_TORQUE_CURVE(|forwardSpeed|) * |realThrottle|`,
  quartered below three contacts. Brake is `brakingDecel/4`, coast is
  `coastingDecel/4`, both per contact wheel.
- Front wheels rotate their drive/axle by
  `state.steer * spec.steering.directionSign *
  STEER_ANGLE_FROM_SPEED_CURVE(|speed|)`. Yaw is produced by the resulting
  lateral friction, not by the legacy scripted yaw rate.
- Lateral friction is applied at the contact point projected to the
  centre-of-mass height (no rolling torque). Its scale is
  `LAT_FRICTION_CURVE(side/(side+forward))`, multiplied by
  `NON_STICKY_FRICTION_CURVE(normal.z)` when not driving.

### 5.3 Sticky, boost, jump, dodge, air

- Sticky: at least one world wheel contact; scale
  `0.5 + (1 - |up.z|)` when throttle, speed > 0.25 m/s, or boost; force into
  the surface at `6.5 m/s^2 * mass`. **No speed gate for RL profiles**.
  Wheel-supported ground landings have zero rebound, while wheel-to-ball
  contact remains governed by the car-ball contract.
- Boost: ground `9.91667`, air `10.58333 m/s^2`, `100` in `3 s`, minimum
  `0.1 s`, force along the nose; boost implies throttle.
- Jump/dodge/air control keep the profile values, but the dodge cancel is
  latched one-way for the rest of the flip (user decision; deviation from
  RocketSim, which resumes on release).
- Supersonic: enter at `22 m/s`, maintain at `21` for `1 s`, clamp `23`.

### 5.4 Contact pairs

| Pair | Friction | Restitution |
|---|---|---|
| car-ball | 2.0 | 0.0 |
| car chassis-world | 0.3 | 0.3 (body-impact baseline; does not authorize wheel-ground rebound) |
| ball-world | 0.35 | 0.6 |
| car-car | 0.09 | 0.1 |

Wheel-supported ground landings have no rebound. Restitution for that support
transition is zero: the car settles onto its wheel suspension without repeated
hops or a visible bounce. This is distinct from a wheel contact with the ball,
which belongs to the car-ball pair, and from chassis impacts, whose 0.3
baseline remains. The current entity-pair table cannot by itself express this
contact-part distinction; the implementation owner must choose one coherent
response that satisfies the observable contract.

### 5.5 Ball

- Sphere radius `0.9125`, mass `30`, drag `0.03/s`, max speed `60`.
- Car-to-ball intent impulse: z scale `0.35`, forward scale `0.65`, max delta
  `46 m/s`, at most once every two ticks.
- `va_ball_reset` returns the ball to the authored spawn with zero velocity
  and spin. `va_ball_pass` leads the car by `0.45 s` of velocity and scales
  speed with distance and car speed.
- Spin is physical rolling: `omega = v / r`, capped near 66 rad/s (RocketSim's
  `6` is recorded as a source conflict; a rolling 30 m/s ball needs ~33).
- Rest height follows the authored collision radius on our floor
  (`0.9025 m` for the 0.9125 m Soccar ball); RocketSim's `0.9315` includes a
  mesh margin this floor does not have. The difference is recorded, not
  silently rounded.

---

## 6. Budgets and diagnostics

- Two force evaluations per vehicle per 60 Hz tick; four cached ray queries
  against one broadphase gather; no per-frame collision work.
- No allocation in the force path (the contact map is looked up by id once per
  tick; it may be pre-sized if profiling shows cost).
- New events are bounded and rate-limited: `vehicle.surface.transition`,
  `vehicle.bounce`, `vehicle.reconcile`, `vehicle.supersonic`,
  `arena.ball.contact` (car angular before/after),
  `vehicle.wall_drive.server`.
- Build/run evidence is separate from source evidence; a build proves compile
  and link only.

---

## 7. Failure modes (observed or expected)

| Failure | Evidence | Mitigation in this spec |
|---|---|---|
| Spawn ejection | z 0.35 → 1.36, gen 898 | correct rest length (−0.12) |
| Suspension pogo | z 0.17 ↔ 0.31, gen 901 | 120 Hz substep + damping clamp |
| Scripted input lost | server car drove straight, y=0, gen 904/905 | driver input before decode |
| Test car snapped to kickoff | `vehicle.pose.accepted` 8.5-9.8 m once per second, gen 910/911 | server refuses client pose while a scripted driver owns the car |
| Steering absent | yaw block inside disabled attitude lock | steer-angle curve + COM friction |
| Profile split | client `rl_soccar`, server `rl_soccar_freeplay` | both enable the model; one owner is a TODO |
| Ball bounce off car | restitution max(a,b) = 0.6 | car-ball pair 0.0 |
| Pogo on a client mirror | mirror does not simulate | evidence must name the process |

---

## 8. Open decisions

The 2026-11-29 values below were prior decisions, not all verified handling
requirements. The 2026-12-01 creator contract in §1a now controls: ball spin
and chassis restitution still need comparison/acceptance; wheel collision
geometry and suspension support need exact debug visualization; and the old
roof-first boost climb is not required. The 60 s loop is instrumentation
coverage only until the creator accepts its behavior.

Still open:

1. **Car angular clamp:** RocketSim `5.5 rad/s`; our 360° dodge uses `24`.
   Decide with a dodge-rotation measurement.
2. **Geometry fit:** the user reports that all four wheels do not appear to
   reach the floor and suspects wheel/car scale. Measure authored Octane
   dimensions, suspension rays, and support mask in live play before deciding
   whether geometry or collision dimensions are wrong. Do not guess by scaling
   the car or wheels.
3. **Side rest / recovery:** RocketSim allows a zero-input side rest. The
   creator requires recovery to come from player input and physical contact,
   with throttle recovering a roof-first car in about 0.5-0.75 s. Whether a
   stationary side pose is a valid rest state remains for human playtest.
4. **Physics-library comparison:** compare the in-house solver with Bullet and
   RocketSim on matched contact/rest scenarios. Consider integration only if
   measured results show a clear benefit and the shared-world boundary can be
   preserved; do not vendor a Bullet island as an automatic next step.
5. **Automation maturity threshold:** §2b proposes three separate human
   acceptance sessions across launches/builds before deriving regression
   scenarios. Confirm or revise that count with the user and vehicle owners
   before this spec leaves review.

---

## 9. Acceptance

### 9.1 Server-authoritative wall

`va_wall_drive 7` on `rl_arena`, full rate, server journal:
`vehicle.wall_drive.server`, zmax ≥ 19 m with contact `normal_z ≤ -0.5`,
ceiling samples counted from z + normal (the rounded fillet counts even when
`surface_kind` reads `transition`), wall/ceiling
speed at or near supersonic (22-23 m/s) whenever geometry allows, zero
`vehicle.penetration` and `vehicle.out_of_world`, no `vehicle.pose.accepted`
for the driven car, and `vehicle.pose.rejected` with reason `scripted_test`
while the driver is armed.

### 9.2 Rest and landing

Server car rests at the new ride height with four wheels and `asleep=true` for
≥ 10 s. A wheel-first 3 m drop must show no wheel-ground rebound
(`rebound_apex_m=0` at logged precision) and settle on exactly four wheel
contacts. Repeated wheel lift or partial edge/corner rest fails. The older
1.5 s settle threshold is a measurement proposal, not an approved feel target;
establish timing with creator playtesting.
Measure chassis impact restitution separately.

### 9.3 Ball

`va_ball_reset` returns the ball to the authored spawn; a moving
`va_ball_pass` targets ahead of the car; a car-ball contact shows a non-zero
car angular change and no 0.6 world bounce. Wheel/face/corner strength emerges
from the wheel colliders; no per-part multiplier is added.

### 9.4 Legacy loop diagnostic proposal (not a handling acceptance test)

This scenario records an earlier test proposal. Its boost-only roof climb,
supersonic wall/ceiling targets, random turns, and 60-second loop are not
creator-approved requirements. Do not tune code to satisfy them until the
creator reviews the scenario against §1a. Use it only as instrumentation
coverage if it does not steer implementation away from the accepted behavior.

Earlier proposal: one continuous 60 s run, **boost held, no throttle**, with a ±10° random
heading burst every 300-900 ticks after wall/ceiling contact:

1. cross the field and climb any wall;
2. drive onto the arena ceiling **on the wheels**;
3. fall off naturally (no scripted release);
4. land on the **car's roof**;
5. keep boosting roof-down, reach the opposite wall, climb it **roof-first**
   (boost alone, no wheel drive, no dedicated rule);
6. reach the ceiling again and repeat.

Pass requires **≥ 2 full loops in 60 s** with loop period ≤ 20 s, supersonic
speed on straights, peak 23 m/s, no zero speed longer than 0.2 s, no
`vehicle.penetration`, no `vehicle.out_of_world`, no `vehicle.jitter`, no
`vehicle.rest.tilted`, no unexplained `vehicle.contact.dump`, and every client
correction named. "Indefinitely" is 60 s of full loops, not infinite proof.

---

## 10. Review against existing specs

- `docs/specs/vehicles/vehicles.md` §8/§14 requires attitude lock and no
  righting; this spec **supersedes that for `rocketsimModel` only**. The
  generic vehicle path is unchanged.
- `docs/specs/gamemodes/vehicle-arena.md` §11 says wall adhesion is
  data-driven and ceilings do not adhere; RocketSim adheres on any wheel
  contact and the model overrides that for RL profiles.
- `docs/architecture/collision/collision.md` now records the 120 Hz substep as
  an approved exception; the world remains 60 Hz.
- `docs/specs/gamemodes/vehicle-arena.md` §17.7 describes RocketSim settling;
  the actual model is the one in this document (raycast wheels, COM-height
  friction), not the legacy auto-roll-only description.

Open review questions are tracked in §8; no implementation beyond the current
branch should be treated as agreed until they are resolved.

---

## 10a. Terms

- **Substep:** two force evaluations of one car inside one 60 Hz world tick.
- **COM-height friction:** lateral friction applied at the contact point
  projected to the centre-of-mass height, so it creates no rolling torque.
- **Effective mass:** `1 / (1/m + (r x n) . I^-1 (r x n))` at a contact.
- **Drive scale:** `DRIVE_SPEED_TORQUE_CURVE(|forward speed|)`, quartered below
  three wheel contacts.
- **Mirror:** a server-driven client copy (`serverMirror && !clientPredicted`)
  that does not simulate and must not be used as physics evidence.
- **Sticky:** the adhesion force into the contacted surface, present while any
  wheel has world contact.

## 10b. History

| Generation | What happened | Lesson |
|---|---|---|
| 884 | parked car pogo: 2-4 m/s spring kicks | sleeping bodies must skip force layers |
| 898 | new model ejected the car on spawn | RocketSim subtracts suspension travel from rest |
| 901 | 0.17 <-> 0.31 pogo | explicit spring needs a substep and a damping clamp |
| 904 | server wall drive stayed on the floor | legacy yaw block was inside the disabled attitude lock |
| 905 | server car drove straight, y=0 | scripted input was set after decode and lost |
| 902 | rest 0.19, wall climb 20.46, drop no bounce | the model works when ordered correctly |
| 913/914 | `vehicle.pose.accepted` was teleporting the driven car 8.5-9.8 m back to the client's kickoff pose about once per second; the server now refuses client pose adoption while a scripted driver owns the car | the "reset" was ownership, not physics |
| 915 | steering fixed (steer -1 yaws +Y; the driver's controller had the wrong sign); a perpendicular 23 m/s wall hit lost 19 m/s in one tick | a head-on hit is a wall splat in RL too; the test needs a shallow approach |
| 917/918 | long shallow approach (47 m run-up, ~29 deg incidence) produced three wall -> ceiling -> fall -> roof -> opposite-wall cycles in 60 s: 80 `surface_kind=ceiling` samples, 11 ceiling-on-wheels, 52 wall-on-wheels, max speed 23.0 m/s | the loop is emergent; the driver, not the model, was the blocker |
| 918 | first failing step is now contact depth: `vehicle.penetration` 0.15-0.24 m on impacts and up to 0.45 m while the car wedges in the arena's rounded top corner at z~16, then stalls there with boost held | the chassis contact step is still 60 Hz; the car substep covers forces only |
| 938 | **boost-only loop runs continuously**: 49 surface transitions, 4 wall climbs, 2 ceiling contacts, zmax 20.30, 10 samples at z>=19, longest run under 1.2 m/s = 7 ticks (0.12 s), zero penetration/out_of_world/jitter/tilted rest | the stall was the driver's recovery, not the model: reverse does not exist here, so the unstick is a jump plus boost toward the centre |
| 939 | spec evidence events now emitted: 31 `vehicle.surface.transition`, 421 `vehicle.loop.phase` rows, one 1.08 s ceiling segment, wall->ceiling transitions counted from events instead of hand-derived state samples | the loop is now assertable from the journal; 3 containment corrections at the +Y wall and one 0.335 m impact sample remain |
| 945 | swept chassis clamp (raycastCandidates along velocity, speed capped to the free gap) plus continuous driver heading hold: **3 ceiling segments**, last two **12.9 s apart**, 16 samples at z>=19, longest stall 8 ticks, **0 out_of_world** | the sweep closes the wall-plane crossing; re-aiming after every landing is what makes the period <=20 s |
| 945 | remaining defect: six 0.34-0.47 m penetration samples at low speed with `wheel_mask 0`, while the recovery was boosting into geometry | booster recovery must be gated on wheel contact; hop instead |

## 10c. Review checklist

- `docs/specs/vehicles/vehicles.md` (generic vehicle owner; superseded sections)
- `docs/specs/gamemodes/vehicle-arena.md` (mode rules, wall/ceiling, ball)
- `docs/architecture/collision/collision.md` (60 Hz world, 120 Hz exception)
- `docs/specs/networking/network-event-contract.md` (event envelope)
- `docs/specs/dev-loop/agent-proof-and-verification.md` (proof rules)
- `external/rocketsim/PARITY-PLAN.md` (inventory and constants)
- `src/vehicles/vehicle-system.cpp`, `rl-constants.h`, `vehicle-profile.*`
- `src/physics/physical-entity.cpp` (pair matrix)
- `src/network/server-packet-chat.cpp` (server test commands)

## 10d. Migration phases

1. **Phase 0 — visibility:** arena material/UV fallback; `map.surface.materials`.
2. **Phase 1a — safe rules:** boost implies throttle, supersonic, FOV, dodge
   latch, km/h.
3. **Phase 1b — model:** expose exact collision and suspension geometry, then
   compare raycast suspension, COM/friction, steering, drive, wall support, and
   fixed-step behavior against references and human playtests.
4. **Phase 1c — ball:** car-ball response, angular transfer, ball reset/pass.
5. **Phase 2 — contact:** repair shared face/edge resting and arena seam
   continuity from measured contact evidence; review the next behavior with the
   creator before expanding scope.
6. **Phase 3 — comparison:** run matched diagnostic inputs against reference
   models; choose in-house fixes or integration based on measured contact
   stability and behavior, then preserve the human-accepted baseline.

## 11. Decision log (promoted from chat)

The user's requirements and design decisions from the 2026-11-29 sessions are
promoted here so they are not left only in conversation. The verbatim messages
are in the shared brain; the issue reference owns the discussion.

| Date | Decision | Rationale | Reference |
|---|---|---|---|
| 2026-11-29 | Work from RocketSim as the 1:1 behavioural reference; the repo is cloned as a read-only reference outside the build | RL itself is Bullet + custom forces; RocketSim is the closest public model | `issue-e5a086b0a441`; `external/rocketsim/README.mimita.md` |
| 2026-11-29 | Adopt the RocketSim car model on the existing solver first; a prebuilt Bullet island is the fallback only if parity fails | Keeps one world/broadphase and is reversible; Bullet is the documented Gate B | §8.6, `external/rocketsim/PARITY-PLAN.md` |
| 2026-11-29 | 120 Hz vehicle substep approved; the world stays 60 Hz | RL and RocketSim run 120 Hz; 60 Hz pogoed the suspension | `docs/architecture/collision/collision.md` |
| 2026-11-29 | Boost alone (no throttle, no wheels) must reach supersonic/max speed | RocketSim sets `realThrottle = 1` while boosting | §5.3 |
| 2026-11-29 | No bounce when landing on the wheels; the car must come to rest | Repeated user report; the parked-car pogo and landing spring were measured | §7, gen 884/902 evidence |
| 2026-11-29 | A car may tilt on two wheels while moving, but cannot rest on two wheels; the result must be natural physics | User: "it must be moving and this is a result of the natural physics" | §5.1, §8.4 |
| 2026-11-29 | No side rest; a resting car is on wheels or roof | User: never rests on the side in RL | §8.4 |
| 2026-11-29 | Dodge cancel is one-way: once cancelled, the car cannot go back in the dodged direction | User requirement; RocketSim resumes on release | §5.3 |
| 2026-11-29 | FOV 110 always in Rocket League mode | User; the combat aim-FOV was overwriting the vehicle camera | gen 897 |
| 2026-11-29 | Wall → ceiling → fall → roof rest → opposite wall roof-down → ceiling → wheels, repeated, 100% smooth | User's loop goal; no jitter, bounce, penetration or snag | §9.4 |
| 2026-11-29 | Ball has weight: the car needs angular momentum to keep orientation, and hits back | User requirement; car-ball contact must transfer torque | §5.4, §9.3 |
| 2026-11-29 | Wheel hit = weakest ball hit; corner = strongest | User; RL box geometry | open (no wheel colliders yet) |
| 2026-11-29 | Show a ghost ball when the client predicts a hit the server rejects | User requirement | open, §8 |
| 2026-11-29 | `va_ball_reset` returns the ball to its initial position | User requirement | §5.5, implemented |
| 2026-11-29 | `va_ball_pass` on left d-pad, 1-tick cooldown, predicts the car's future position; faster/farther = harder | User requirement | §5.5, implemented |
| 2026-11-29 | Turquoise flip-reset sphere + new sound when all four wheels touch the ball; engine pitch rises with speed; km/h HUD in this mode | User requirements | open presentation batch |
| 2026-11-29 | Arena must be visibly textured; materials editable in-game without Blender; GLB editing should behave like block editing | User requirement | Pass 0 (fallback material/UVs); deeper GLB authoring is a separate owner |
| 2026-11-29 | Reduce special rules; behaviour must come from the model | User: "we have too much special rules" | §1, §10 |
| 2026-11-29 | RocketSim is the base; every deviation is listed in a Fun Tweaks table | User: "RocketSim is the base and then use that to make tweaks" | §2c |
| 2026-11-29 | Car-world restitution 0.3, rebound apex ≤ 0.05 m, damping owns the bound | User selected RocketSim 0.3 with a 5 cm rebound; supersedes the earlier zero-restitution choice | §5.4, §9.2 |
| 2026-11-29 | Ball spin is physical rolling, cap ~66 rad/s | User: physical rolling; RocketSim's 6 is a source conflict | §5.5 |
| 2026-11-29 | Wheel colliders enabled; hit strength emerges from geometry, no per-part multipliers | User: emergent from geometry | §2c, §5.4 |
| 2026-11-29 | Roof-first boost climb must emerge with no dedicated rule | User: boost alone must climb; "no rule, must emerge" | §2c, §9.4 |
| 2026-11-29 | Steering uses the RocketSim curve; tune only response/deadzone/return | User: RocketSim curve, tune response | §5.2 |
| 2026-11-29 | Loop proof is 60 s continuous boost-only, ≥2 full loops, period ≤20 s | User: "60 sec straight", ≥2 loops | §9.4 |
| 2026-11-29 | Random turn is ±10° every 300-900 ticks after wall/ceiling contact | User | §9.4 |
| 2026-11-30 | The 120 Hz exception extends to the **car's kinematic/contact step** (superseded same hour: `advanceKinematics` already runs the entity island at a fixed 120 Hz, so no substep change is needed). Next mechanism is a swept chassis check plus corner-overlap resolution | Gen 918 measured 0.15-0.24 m on 23 m/s impacts (= 0.19 m per 120 Hz step, the discrete bound) and 0.44 m in the top corner **at 0.3 m/s**, which is a resolution failure | §3a, §10d |
| 2026-11-30 | Establish unfamiliar RL handling through repeated human live-play review before deriving automated pass/fail scenarios; wheel-supported landings have zero rebound; boost input itself does not add rotation | Automated events have passed while the user reports ground drive, landing, and wall adhesion remain wrong. A test pass proves its route/fields, not that modeled behavior is correct. Supersedes the 2026-11-29 wheel-landing damping/rebound choice. | `ctx-fad7dc9bef01`; `issue-e5a086b0a441` |
| 2026-12-01 | Target Rocket League as closely as practical, use RocketSim/Bullet as learning and comparison references, implement most mechanisms in MiMITA, and consider library integration only when measured comparison supports it. Wheel-first landings do not rebound; throttle input recovers a roof-first car in about 0.5-0.75 s; boost alone does not right it; wall/ceiling support must respect gravity and carried momentum. Show exact solver shapes and contact/force debug data. Improve shared object physics when defects are shared. | Creator's answers to the Vehicle Arena Physics Specification interview. Supersedes conflicting implementation assumptions and loop requirements above; no numeric claim is runtime-proven by this decision. | §1a; pasted creator answers, 2026-12-01 |

These decisions are the durable record. If a later change contradicts one,
update this table with the new date and rationale instead of relying on chat.
