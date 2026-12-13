# Rocket League vehicle behavior contract and reference model

**Status:** DRAFT — creator-approved handling is in §1a; this full reorganization is under review. The behavior contract is authoritative for RL profiles once this draft is agreed.
**Owner:** vehicle physics (primary), collision, ball, networking (consumers).
**Reference:** RocketSim `c2baacb8f4b441dd8505e63c2aeb5a1679b60b02` (MIT), checkout `C:\mimita-reference\rocketsim`; inventory in `external/rocketsim/PARITY-PLAN.md`. RocketSim is a comparison reference; creator driving judgment decides acceptable feel. Consider library integration only when matched evidence supports it.
**Scope:** RL vehicle behavior. The generic vehicle spec remains the authority for non-RL profiles. Conflicting older proposals are preserved as history in §10c, not as active requirements.

---

---

## Read this contract first

1. **Desired behavior:** §1a is the creator-approved handling contract.
2. **Proof:** §2b names diagnostic events; they prove only the paths/fields they capture. Creator driving acceptance remains separate.
3. **Mechanism and measurements:** §§3–7 describe fixed-tick ordering, data, reference values, and failure evidence. Values not explicitly approved in §1a or the current decision log are proposals, not hard handling limits.
4. **Acceptance and history:** §§8–10c separate open choices, human review, legacy experiments, and the review checklist.
5. **Agent workflow:** [`rocket-league-recovery-plan.md`](rocket-league-recovery-plan.md) defines the human-first investigation/fix sequence.
6. **Solver comparison:** [`bullet-vs-mimita-parity-audit.md`](bullet-vs-mimita-parity-audit.md) compares Bullet/RocketSim contact and suspension ownership with MiMITA and lists the first parity tests.
7. **Freeplay implementation contract:** [`rl-freeplay-1to1.md`](rl-freeplay-1to1.md) maps every RocketSim/Bullet rule to a MiMITA owner, tick order, and acceptance scenario for the single-car freeplay slice.

The 240 FPS client and 60 Hz authoritative server budgets must be measured on every behavior pass. A build or event-only pass does not establish that the driving feels right.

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

### 1a. Creator-approved handling contract (2026-12-01; reaffirmed 2026-12-02)

These choices came directly from the creator and define desired behavior. They
take precedence over older proposals; those proposals are moved to §10c. RocketSim
can inform comparisons, but the creator's live driving judgment decides feel.
Every additional physics limit must be reviewed with the creator before it is
made a hard requirement.

- **Preserve:** controller camera and controls, air roll, and aerial movement
  already accepted in playtesting. Changes to ground/contact physics must not
  silently regress them.
- **Device-independent commands:** gameplay consumes semantic vehicle commands;
  controllers, keyboard/mouse, and mobile controls map to the same commands and
  never select different vehicle physics. The creator's current controller
  mapping is throttle=R2, reverse=L2, powerslide+air roll=R1, air roll left=
  Square, air roll right=Circle, jump=X, and boost=L1. Exact keyboard/mouse and
  mobile layouts are presentation mappings, not separate gameplay actions.
- **Jump height and air-jump eligibility:** holding jump (X) longer produces a
  higher initial jump. A new air-jump opportunity requires all four wheels to
  touch a supporting surface and then leave it. The eligible surface classes
  (floor, wall, ceiling, or other contacts) still need creator clarification.
- **No visible jitter:** the car must have no perceptible jitter from any
  supported viewpoint or anywhere in the arena. A thresholded telemetry event
  is diagnostic evidence, not a substitute for checking the rendered vehicle
  and camera from supported views. No camera-specific exception is intended.
- **Boost and continuous motion:** boost supplies forward thrust without adding
  an angular impulse or automatically righting an overturned car. With boost
  held, the creator expects sustained motion on the roof and smooth ground,
  wall, ceiling, falling, and roof transitions, without snagging or resting on
  an edge, front, or rear. Supersonic ground speed is the qualitative target;
  numeric speed limits require creator review. This should emerge from the
  shared physical/contact rules, not a vehicle-only loop or adhesion shortcut.
- **Two-wheel motion and rest:** the car may balance and drive on two wheels
  while moving, but a settled rest pose is accepted only on all four wheels or
  on the roof. Any stable side, edge, or corner rest fails. A transition from
  rocking to rest must emerge from ordinary shared wheel/contact and rigid-body
  physics with no scripted pose correction or vehicle-specific righting force.
  The exact measurement window and velocity threshold remain subject to creator
  review.
- **Ground drive:** holding throttle or reverse on flat ground must produce
  continuous forward or backward motion without boost.
- **Wheel-first landing:** a landing supported by the wheels settles onto the
  ground with no upward wheel-ground bounce. A rear-wheel-first landing uses
  the same ordinary rigid-body and wheel-support rules; it must not be slowed by
  a rear-wheel-only settle delay or left to creep into support artificially.
  Measure the ticks from first rear-wheel contact to stable support, and review
  the visible result with the creator before choosing a numeric limit.
- **Four-wheel ball contact:** the creator describes a slight bounce when all
  four wheels touch the ball as the sole wheel-contact bounce exception. Keep
  this distinct from ordinary wheel-ground landing. Clarify whether “bounce”
  means physical rebound or the jump/flip reset becoming available; do not
  assign a restitution number until that meaning is agreed.
- **Roof-first landing and recovery:** the car remains overturned from physical
  contact. Holding throttle (R2) applies the intended recovery input and rolls
  the car back over in roughly 0.5-0.75 seconds. Boost alone does not right it.
  Do not add automatic righting unrelated to player input or contact.
- **Wheel-contact adhesion:** if an adhesion force is needed, it is generated
  only by current real wheel contacts on walls or the ceiling. Zero current
  wheel contacts means zero adhesion: no grace timer, remembered wheel normal,
  chassis-only contact, or nearby-surface pull may keep drawing the car toward
  the surface. Floor support uses ordinary wheel/suspension contact without
  this wall/ceiling adhesion term. A boosted wall climb keeps real wheel-ray
  contact continuously; adhesion must not hide a ray/contact gap. Jumping away
  releases the surface pull immediately. Before changing its strength, trace
  the existing force owner and record its source, direction, magnitude, wheel
  mask, contact normal, profile inputs, and tick timing. RocketSim is a
  comparison model, not authority for a MiMITA value.
- **Wall and ceiling contact:** gravity, wheel support, throttle, boost, and
  carried momentum govern climbing, sliding, and falling. Release from a wall
  or ceiling must follow the creator-approved surface-force behavior. Do not
  add a second or permanent adhesion force to mask a contact defect.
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
- **No one-off vehicle physics patches:** prefer the shared physical-object/
  contact owner for common defects. The reference-backed, wheel-contact
  stickiness force is part of the desired Rocket League vehicle behavior; keep
  it centralized, inspectable, bounded to contact, and creator-reviewed rather
  than duplicating it as surface-specific hacks.
- **Reference and implementation:** RocketSim is a guide and comparison model,
  not the authority over feel. Consider integrating its library only when a
  matched comparison shows a material benefit and the creator reviews the
  tradeoff.
- **Repeat testing:** the creator drives first. After repeated creator
  acceptance, an agent may replay the same human-recorded case. Fixed
  automated routes do not establish unfamiliar behavior or replace human
  review.
- **Performance on every pass:** record the client frame budget (240 FPS) and
  authoritative server tick budget (60 Hz) for every vehicle behavior pass,
  using pinned, comparable workloads. A handling pass cannot claim either
  target from an idle or unmatched run.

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

### Truth-layer landing, rest, bounce, and ball events (2026-12-03)

- `vehicle.landing` now carries the full `wheels` contact records,
  `wheel_contact_z_spread_m`, `support_plane_ok`, `roof_landing`,
  `edge_contact`, and `contact_parts` (`wheels`, `partial_wheels`, `chassis`).
- `vehicle.landing.edge` is the bad event for any landing that is not a roof
  landing and does not have all four wheels on one common contact plane.
  Contact-height spread is evidence, not the classifier; a ramp can have
  different contact heights while still sharing one plane.
- `vehicle.rest` now carries `rest_pose` (`wheels`, `roof`, `edge`), the
  `wheels` records, the contact spread, and `support_plane_ok`.
  `vehicle.rest.edge` is the bad event for any rest that is neither stable
  wheels nor roof.
- `vehicle.physics.bounce_detected` is the real wheel-ground rebound event:
  `vz_before`, `vz_after`, `rebound_mps`, `contact_part`, and `apex_height_m`.
  `vehicle.bounce` remains the periodic wheel sample and is not a bounce event.
- `arena.ball.reset` with `reason=out_of_bounds` returns the authored ball to
  its spawn when it leaves the arena bounds or crosses the kill plane. It
  records the position and velocity before the reset.
- The evidence is only valid when the client/server journals contain the event
  for the pinned build and run; a source change alone is not proof.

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

**Implementation status (2026-12-02): v1, verified live.** The code has the
default-off `vehicle_physics` toggle and writes `vehicle.physics.tick` once per
RocketSim-profile vehicle fixed tick while that chassis is awake. Its snapshot
phase is after vehicle force calculation and before shared entity integration.
The row includes `simulation_role` (`server_authoritative`, `client_predicted`,
`client_mirror`, or `local_simulation`), chassis pose/linear and angular
velocity, inputs, powertrain/support flags, and each wheel's ray
origin/direction/range, hit/miss, hit distance, contact point/normal as retained
by wheel state, response normal (null on a miss), triangle ID,
suspension/compression/load/slip and point velocity. When the shared solver
finds vehicle chassis contacts, `vehicle.physics.chassis_contacts` records the
contact points/normals/penetration/triangle labels and before/after chassis
position and velocity plus positional correction. Vehicle dynamic-pair
narrowphase results (including car/ball) produce
`vehicle.physics.dynamic_contacts` with both entity identities, up to 32
manifold candidates, the aggregate solver contact, and before/after position
and velocities. Those rows share the standard process-local `event_id`;
correlate using entity/network IDs and `physics_tick`.

Live evidence (2026-12-02): isolated `vehicle-freeplay` runs pinned to EXE
`2026-12-02T05:43:34Z` and game generation 953, one wall-run car driven for 44 s
on `rl_arena`. Server wrote 2543 tick rows (99.5% adjacent-tick), 341
`chassis_contacts`; the client wrote 4168 tick rows (99.9% adjacent-tick), 910
`chassis_contacts`, all labelled `client_predicted` while the server's were
`server_authoritative`. A separate run produced 13 car/ball
`dynamic_contacts` rows with a real solver contact and 15 manifold candidates.
Rows averaged 4.2 KB; the client journal grew 32.5 MB in 44 s (about
0.7 MB/s per traced car). Setting the toggle to `off` stopped both processes
within 20 ms, each writing a `trace.stopped` marker, with no tick rows after it.
Persisted summary: `.dev/measurements/2026-12-02-vehicle-trace-proof.json`.

The implementation uses the logger's nonblocking `tryWriteEvent()` /
`writeEvent()` paths and has no per-tick worker queue. It builds JSON on the
physics thread. Vehicle event IDs share one monotonic process-local sequence
with the contact events, so a gap is ambiguous between a dropped write and
another vehicle event; v1 does not emit a loss reason or exact missing-tick
range. A sleeping chassis returns early in `VehicleSystem::update`, so a parked
car emits no rows and its tick gaps are not lost writes. The
`trace.stopped` marker is a single nonblocking write and can itself be dropped
under journal pressure. Duration/vehicle filtering, force-stage snapshots after
integration, pair material and impulse details, per-triangle ray rejection,
stable surface/feature IDs, and the render-frame presentation trace remain
unimplemented. The ray row reports the wheel state's retained hit/contact data,
not broadphase candidates or a raw pre-response normal. Pair narrowphase
candidates are capped at 32 and carry an explicit truncation flag. Do not
interpret v1 as a complete capture when tick sequences have gaps while the car
is awake.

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
| `vehicle.reconcile` | dpos > 0.03 m or dvel > 0.3 m/s | dpos, dvel, cause | unexplained divergence |
| `arena.ball.extra_impulse` | more than once per 2 ticks | tick, car id | extra-impulse spam |
| `arena.prediction.divergence` | client/server ball mismatch | magnitude, tick | ghost-ball condition |
| `map.surface.materials` | `untextured_batches > 0` | count | black/invisible arena |
| `vehicle.wall_drive.server` with 0 wall samples | run end | samples | the test never reached the wall |

### Accuracy indicators

The remaining numeric thresholds in this section are diagnostic/reference values
until the creator reviews them. The current creator-approved performance gates
are 240 FPS client and 60 Hz authoritative server, measured on every behavior
pass. The retired loop thresholds are preserved in §10c only.

| Indicator | Bound |
|---|---|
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
| Drive toward a wall, then release throttle or lose support/momentum | The car climbs only when propulsion/momentum supports it; gravity carries it down/back when support ends, and a sideways car slides down. No permanent glue force. |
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

## 2d. Full-state replay comparison and accuracy target (2026-12-10)

### Reuse map

- MiMITA live evidence already flows through `devscripts/scenarios/rocket_landing_rear_wheels_v1.json`, the `rl_gold_baseline_v1` suite, the root dev-loop, and the owning vehicle events. Extend these rather than creating a second physics runtime or journal.
- The [RocketGPU Full-State Suite](https://github.com/thecosmicskye/RocketGPU-fullstate-suite) is an external recorded-reference dataset. Its private state uses RocketGPU's layout; use a field/unit adapter and pin the upstream data separately.
- [catSim](https://github.com/adventure-gpt/catsim-public) is a current comparison engine with a RocketSim-style API and a published benchmark adapter for this suite. Its benchmark reports 100% exact body-ticks from full state, but 90.73% exact / 92.82% within tolerance from public state. These are upstream-published results, not a MiMITA measurement.
- RocketSim v3 remains the inspectable independent comparison engine and reports 86.514% segment pass in the suite's public-state test. These external simulators help identify what state/solver differences matter; they do not replace MiMITA's shared solver owner or creator handling acceptance.

### Two different accuracy claims

1. **MiMITA replay repeatability:** for identical executable, game-DLL generation, configuration, assets, seed, initial MiMITA state, and ticked inputs, the goal is **100% bit-for-bit identical canonical physics state** on the same supported machine/toolchain. Compare every tick and report the first differing field. Cross-machine bitwise identity is a separately measured portability result.
2. **Rocket League full-state reference fidelity:** bitwise equality is a valid target when the replay starts from the game's full state and maps it into the candidate simulator. The suite's exact body-state score covers position, velocity, angular velocity, and rotation; it does not claim every hidden field is itself byte-identical. catSim's published suite-v2 benchmark reports 100% exact body-ticks from full state, demonstrating that exact matching is possible, but this remains upstream evidence until reproduced here. MiMITA's selected aggregate goal is at least **99.99999% of scored body-ticks within tolerance**, with the exact body-tick rate reported separately and each scenario/held-out split reported separately. This allows at most one failing body-tick per 10,000,000 scored body-ticks; always report raw numerator and denominator.

The requested `0.001` tolerance is interpreted as absolute SI-space bounds per continuous field: position error ≤0.001 m, linear-velocity error ≤0.001 m/s, angular-velocity error ≤0.001 rad/s, and orientation geodesic error ≤0.001 rad. Discrete states (jump/dodge/contact/support/pad/demo/goal outcomes) must match exactly at the mapped simulation tick. Any source-unit conversion or field that cannot be mapped is reported as unsupported, never silently dropped.

The aggregate percentage cannot mask critical failures: any wrong discrete transition, missing body, invalid contact/support state, NaN/Inf, or error above the declared catastrophic bound fails the affected scenario even if the global rate exceeds 99.99999%. Report exact-state rate, within-tolerance body-tick rate, mean/p50/p95/p99/max error per field, first divergence tick, longest consecutive divergence, scenario coverage, and unsupported fields. Do not claim five-nines accuracy until the held-out evaluation has at least 10,000,000 scored body-ticks and all data/manifests/meshes pass their published hashes.

### First comparison: rear-wheel-first landing

Start with existing `rocket_landing_rear_wheels_v1` on `rl_arena`, which drops the car from 4 m with the nose 25 degrees up. First inspect the RocketGPU manifest/recordings for a comparable rear-wheel-first segment. If none exists, label suite coverage `NOT_COVERED` and run the same authored initial pose, gravity, body shape, surface, tick rate, and controls in RocketGPU/RocketSim, catSim (once pinned), and MiMITA as a controlled experiment. Record first-contact wheel mask/tick, impact velocity, support/contact state, pose, linear/angular velocity, settle tick, rebound apex, and solver units. The existing event-presence assertion alone does not prove settle accuracy.

The suite README reports 144 recordings and 13,930,650 body-ticks in v3, plus three tick1 recordings and 967,122 body-ticks in v4; full-state starts contain bodies, broadphase, manifolds and timers, and the release has SHA-256 manifests. Its published 100% exact RocketGPU result and 86.514% RocketSim v3 segment pass, and catSim's 100% exact body-tick result on suite v2, are upstream evidence, not MiMITA measurements. Do not combine v2, v3, and v4 counts as if they were one run. The v3/v4/v5 data archives total about 1.76 GB. Verify hashes and license before acquisition or adaptation. The suite repository is AGPL-3.0; catSim is MIT. Keep suite data/scorer separate unless a license review approves copying or redistribution.

| Class | Good evidence | Bad evidence |
|---|---|---|
| Same-build replay | Persisted replay-diff report has identical canonical state hashes for every repeated physics tick. | First differing tick/field or nondeterministic event order. |
| Reference state | Every mapped continuous field is within its declared SI tolerance and all discrete outcomes match. | Missing mapping, unsupported source units, unbounded divergence, or mismatched discrete transition. |
| Evidence integrity | Dataset release, recording, meshes, executable/DLL, and scenario are pinned by version/hash. | Mutable/mismatched artifact, stale runtime, incomplete tick coverage, or silently skipped body. |

**Falsifier:** if identical recorded MiMITA input/state produces different canonical state hashes, the repeatability claim is false; if complete held-out reference runs fall below the per-scenario tolerance contract, the reference-fidelity claim is false. Scores diagnose physics; they do not replace visible creator acceptance.

## 3. Current fixed-tick ordering and implementation inventory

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

### 3a. Contact-step evidence and unapproved mechanism proposals (2026-11-30)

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

Historical investigation proposal (not an approved numeric contract): a swept
chassis check and a separate sustained-corner overlap diagnosis were proposed
after the gen918 penetration samples. The 0.05 m target and any chosen contact
correction limit require creator review before adoption. Preserve bounded
`vehicle.penetration` evidence. Any fix should use the shared contact owner and
remain on fixed simulation ticks; do not add render-frame collision work.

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

## 5. Reference mechanisms and candidate parameters

This section records the current port/reference mapping. Its numeric values are
not automatically creator-approved limits. §1a controls intended behavior;
review each candidate physical limit with the creator before enforcing it. A
mechanism here does not authorize a vehicle-only special-case force.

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
- The current port uses a 120 Hz force substep; gen901 showed pogo under the
  earlier single-step implementation (z 0.17 ↔ 0.31). This is implementation
  history, not a creator-approved per-vehicle tick rule; compare alternatives
  against the shared fixed-tick contract before proposing a change.

### 5.2 Drive, brake, steer, friction

The curves and acceleration values below are candidate implementation values
unless separately approved in §1a or the current decision log.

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

### 5.3 Surface support, boost, jump, dodge, air

- The current implementation has a RocketSim-derived surface-support force.
  Its formula and `6.5 m/s^2` value are candidate mechanism data, not an
  approved instruction to glue the car to a surface. The observable support
  behavior in §1a wins: gravity and momentum govern wall/ceiling contact. Do not
  add or strengthen a vehicle-only adhesion rule to force a test route.
- Wheel-supported ground landings have zero upward rebound; wheel-to-ball
  contact is a distinct case.
- Boost: ground `9.91667`, air `10.58333 m/s^2`, `100` in `3 s`, minimum
  `0.1 s`, force along the nose; boost implies throttle.
- Jump/dodge/air control keep the profile values, but the dodge cancel is
  latched one-way for the rest of the flip (user decision; deviation from
  RocketSim, which resumes on release).
- Supersonic: enter at `22 m/s`, maintain at `21` for `1 s`, clamp `23`.

### 5.4 Contact pairs

The table is the current/reference pair configuration, not blanket creator
approval of every numeric limit. Wheel-ground rebound remains zero as stated
in §1a; review body-impact restitution independently.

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

- RocketSim pinned reference `RLConst.h`: radius `0.9125 m`, mass `30 kg`,
  drag `0.03/s`, friction `0.35`, restitution `0.6`,
  `BALL_MAX_ANG_SPEED=6 rad/s`, `BALL_MAX_SPEED=60 m/s`,
  `BALL_REST_Z=0.9315 m`. `Ball.cpp` uses `btSphereShape` and sets only linear
  damping; Bullet's angular damping stays 0.
- MiMITA deviation (creator decision 2026-12-07): the arena ball has **no
  linear speed cap**. `maxLinearSpeedOverride=0` bypasses the global object
  cap; a positive map `maxSpeed` restores one. This is intentional and is not
  RocketSim parity.
- Car-to-ball intent impulse: z scale `0.35`, forward scale `0.65`, max delta
  `46 m/s`, at most once every two ticks. MiMITA deviation (2026-12-07): apply
  it only when relative speed is at least `3 m/s`
  (`extraImpulseMinRelativeSpeedMps`). The RocketSim curve starts at 0.65 even
  at zero speed, which made a resting roof dribble feed itself; real hits are
  well above 3 m/s.
- `va_ball_reset` returns the ball to the authored spawn with zero velocity
  and spin. `va_ball_pass` leads the car by `0.45 s` of velocity and scales
  speed with distance and car speed.
- Spin uses the RocketSim `6 rad/s` cap and zero angular damping. The old
  MiMITA 66 rad/s cap and 0.03 angular damping were a rolling workaround and
  are no longer the default; both are map-config editable.
- Rest height follows the authored collision radius on our floor
  (`0.9025 m` for the 0.9125 m Soccar ball); RocketSim's `0.9315` includes a
  mesh margin this floor does not have. The difference is recorded, not
  silently rounded.
- The collision shape is an analytic sphere equivalent to RocketSim's
  `btSphereShape`: no local triangle proxy, exact sphere-vs-world-triangle
  contact, sphere-vs-body/car contact, centre±radius world AABB, and
  `2/5 m r²` inertia. The ball spawn records `collision_triangles=0`.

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

### 8.1 Creator intake and implementation backlog (2026-12-07)

**Status: DRAFT — for review. No implementation is authorized by this section.**
Parent: `issue-76c1a6c2ff82`. It is linked to the existing freeplay physics,
ball-contact, controls, and all-mode performance issues. Track follow-up Rocket
League observations on this parent or the matching existing issue; add a new
issue only for an independent cause or work item.

The creator's first priority is continuous, smooth ball motion across client
prediction and server authority. The report says the predicted ball looks fine
until the server takes over, after which it feels like a beach ball. Treat that
as an observed symptom, not a proven cause. Trace `arena.ball.soft_correct`,
`arena.ball.hard_resync`, authoritative ball state, client prediction, and
`arena.ball.contact` in the same pinned `rl_arena` scenario before changing
forces or smoothing. The networking/ball owner must identify the first
divergence and define an acceptable numeric handoff error before tuning.

Ordered work items in the parent issue:

1. `rl-ball-authority` — client-predicted motion and server reconciliation;
   highest priority. Preserve the ball's unbounded speed: do not add a
   gameplay maximum-speed clamp.
2. `rl-car-motion-controls` — boost from rest while on the roof, car maximum
   speed in air, max-speed presentation, sustained ceiling-contact gating for
   throttle auto-rotation, and ground powerslide. Treat “near 180 degrees” as
   a proposed measurable turn test for review, not a verified threshold.
3. `rl-camera-settings` — arena-contained chase/ball camera and editable JSON
   settings. Keep the camera clear of the car and world, maintain its configured
   distance when unobstructed, and preserve the car in view while ball cam tracks
   a ball below it. When the car is supported by a wall or ceiling, resolve the
   camera toward the arena interior along the support normal; do not put it on
   the contacted wall, floor, or ceiling. Proposed starting values: close
   preset distance `220`, height `90`, angle `-7` degrees; ball cam height
   `90`, distance `220`. Height and distance adjustment step: `10` each.
   Camera settings include editable FOV, height, distance, angle, swivel speed,
   stiffness, and transition speed. Preserve existing config defaults for
   unspecified profile fields until reviewed.
4. `rl-car-hitbox-debug` — Mode 1 displays the actual car collider as an
   adjustable-thickness wireframe, independent of the rendered model. Add an
   opt-in contact marker at each car contact pair (world, arena geometry, or
   ball): gray RGB `123,123,123`,
   lifetime one fixed physics tick. Keep wheel radius, width, and offsets
   editable in the RL vehicle JSON and make the debug view show their actual
   query/contact geometry; tune these only after comparing the real mesh and
   collider in the live arena. Mode 2, using GLB render triangles as car
   collision geometry, is explicitly later work and is not the current mode.
5. `rl-seat-input` — F enters a driver seat only when the Vehicle Arena option
   is enabled; default is off. Add a console command to enable it during a
   session and surface the option in the master mode list if that list owns
   vehicle-arena settings.
6. `rl-arena-visuals` — make `rl_arena` walls visibly textured and boost pads
   ground-mounted, edge-shaded, and translucent (proposed alpha `0.3–0.5`,
   editable).
7. `rl-integrated-proof` — verify the combined slices and landing non-regression.

Landing behavior is currently reported as good, with no recent corner/edge
landing problem. Treat this as a preservation requirement: capture the current
accepted route before any related collision or wheel change; compare the same
scenario after each such change. The candidate run pair recorded in
`issue-52c98d955e08` is a starting reference, not a claim that every test in the
new suite passes. Do not roll back the settling/contact improvement to satisfy
one failing scenario without a first-divergence diagnosis.

#### Current camera JSON and proposed extension

Verified in `config/cameras/vehicle-camera.json` and
`src/engine/engine-tick-camera.cpp`: the current camera already reads editable
JSON settings for distance, height, pitch, FOV, stiffness, transition speed,
swivel speed, ball-cam snap/easing, and swivel rates. The default distance is
`2.20 m` (220 cm), height `0.90 m` (90 cm), pitch `-7` degrees, and FOV `110`
degrees. Current stiffness, swivel speed, and transition speed are `1.0`, `10`,
and `10`. The existing config shape is:

```json
{
  "distanceM": 2.20,
  "heightM": 0.90,
  "pitchDeg": -7.0,
  "fovDeg": 110.0,
  "stiffness": 1.0,
  "swivelSpeed": 10.0,
  "transitionSpeed": 10.0
}
```

The requested close-camera defaults already match these distance/height/pitch
values. Remaining camera work is arena-surface clearance and a dedicated ball
camera profile that cannot hide the car when the ball is below it. Proposed
extension (new keys remain pending owner review):

```json
{
  "ballCam": {
    "distanceM": 2.20,
    "heightM": 0.90,
    "pitchDeg": -7.0,
    "fovDeg": 110.0,
    "stiffness": 1.0,
    "swivelSpeed": 10.0,
    "transitionSpeed": 10.0
  },
  "adjustmentStepM": { "distanceM": 0.10, "heightM": 0.10 },
  "presets": { "1": "lethamyr", "2": null, "3": "squishymuffinz" }
}
```

Keep hitbox/contact/supersonic diagnostics in the existing RL vehicle-profile
config owner, seat-entry enablement in `config/gamemodes/vehicle_arena.json`,
and arena wall/boost-pad material settings with the map/material owner. Do not
combine these unrelated owners into one JSON file.

Proposed Mode 1/debug config shape for the RL vehicle profile:

```json
{
  "debug": {
    "carHitboxMode": 1,
    "hitboxWireThicknessM": 0.01,
    "contactPointMarkers": false,
    "contactPointMarkerLifetimeTicks": 1,
    "supersonicMarker": {
      "enabled": true,
      "spawnEachPhysicsTick": true,
      "alpha": 0.5,
      "color": [0.0, 0.5, 0.5]
    }
  }
}
```

Player-profile source values checked 2026-12-07:

| Preset | FOV | Height | Angle | Distance | Stiffness | Swivel | Transition | Source |
|---|---:|---:|---:|---:|---:|---:|---:|---|
| 1 — Lethamyr | 110 | 110 | -4 | 270 | 0.55 | 5.00 | 1.50 | [Liquipedia profile](https://liquipedia.net/rocketleague/Lethamyr), last updated 2026-03-12 |
| 3 — SquishyMuffinz | 110 | 100 | -5 | 270 | 0.40 | 7.00 | 1.30 | [Liquipedia profile](https://liquipedia.net/rocketleague/SquishyMuffinz), last updated 2026-06-17 |

These are community-maintained values and can change. Snapshot each source date
with the config; do not silently update a named preset. Preset 2's “Gamer or
freestyler” identity is unresolved. Select a named player and verify the source
before filling it; do not guess.

#### Evidence contract for these slices

Before implementation, the owning specs and code owners must agree on exact
event names and numeric tolerances. Reuse the existing ball authority,
contact, camera, supersonic, and vehicle trace events first. Add bounded owner
events only for missing observations. The acceptance record must include:

- ball position/velocity on both client and server, physics tick and packet or
  snapshot identity, prediction error, correction magnitude, and whether a
  soft-correction or hard-resync occurred;
- camera world position, arena bounds/surface clearance, configured versus
  actual car distance, support normal, ball visibility, and car visibility;
- actual collision shape identity and contact point/normal for the debug modes;
- car speed versus the active profile's maximum, surface support, held inputs,
  and time spent touching a ceiling before auto-rotation;
- boost-pad/wall material application and transparent rendering state;
- frame-time distribution against the 240 FPS budget and authoritative server
  tick rate against 60 Hz for every behavior pass.

Good outcomes: the ball trajectory has no visible discontinuity during the
authority handoff; the camera stays inside the arena and does not hide the car;
the debug display matches the authoritative collider/contact; user-requested
controls and visuals behave in the live `rl_arena` run; and the accepted
landing route remains accepted. Bad outcomes include a ball hard-resync or
large unexplained correction in the target handoff, camera crossing a surface
or car occlusion, collision-marker lifetime beyond one physics tick, a mismatch
between displayed and authoritative hitbox, or a landing/contact regression.
Per-scenario logs and human review remain separate proof claims.

Open decisions before implementation: define numerical limits for ball
handoff position/velocity error and “no visible discontinuity”; define the
ceiling-contact tick duration; confirm camera collision clearance and the
ball-camera owner; choose Preset 2; confirm the driver's-seat console command
name and masterlist ownership; and approve the final boost-pad opacity. The
exact wire thickness default and supersonic marker radius/lifetime are proposed
and should be tuned in the live view.

Cross-owner routing: `rocketsim-parity.md` owns car/ball behavior and physics
evidence. Before implementation, confirm camera presentation/settings in the
vehicle camera owner, seat-entry enablement in `vehicles.md` and the vehicle
arena mode owner, and arena wall/boost-pad materials in the arena/map visual
owner. Those specs must record their own owner rules and acceptance events;
this intake does not transfer ownership from them. The parent issue coordinates
these tasks without combining their implementation changes.

### 8.2 — Continue the existing open-decision list

Open questions concern behavior or comparisons not settled by §1a. Resolve the
remaining contradictory RL-specific text in companion specs before promoting
this document to an agreed target. Choose the first gameplay slice through
`rocket-league-recovery-plan.md` after that cleanup. Older
2026-11-29 proposals are historical (§10c), not implied requirements. Numeric
thresholds need creator review before they become hard gates.

Still open:

1. **Car angular clamp:** RocketSim `5.5 rad/s`; our 360° dodge uses `24`.
   Decide with a dodge-rotation measurement.
2. **Geometry fit:** the user reports that all four wheels do not appear to
   reach the floor and suspects wheel/car scale. Measure authored Octane
   dimensions, suspension rays, and support mask in live play before deciding
   whether geometry or collision dimensions are wrong. Do not guess by scaling
   the car or wheels.
3. **Air-jump surface scope:** the creator requires all four wheels to touch a
   surface and then leave it before an air jump is available. Confirm which
   surfaces count, and whether contact refreshes the air-jump opportunity in
   the same way on floor, wall, ceiling, and ball contacts.
4. **Continuous-boost route inputs:** the creator expects held boost to sustain
   the roof/wall/ceiling/fall route without edge-rest or jitter. Specify whether
   throttle and steering are also held for each human-recorded route; do not
   assume hidden inputs or turn this into a fixed automated route before
   repeated acceptance.
5. **Surface force fit:** temporary wheel-contact stickiness is required. Compare
   MiMITA's current force direction, active-contact window, normal averaging,
   throttle/boost/speed conditions, and release behavior with RocketSim and the
   creator's drive. Review every numeric threshold before treating it as a gate.
6. **Ball-contact meaning:** the creator's “slight bounce” on four-wheel ball
   contact may mean the physical car rebounds or that its aerial jump/flip is
   restored. Separate those behaviors in the contract and evidence.
7. **Numeric limits:** review each proposed physics threshold (including impact
   restitution, penetration/correction distance, settle timing, speed, and
   jitter tolerances) with the creator before making it a requirement.
8. **Reference comparison:** compare RocketSim and MiMITA only on matched
   inputs/conditions; consider library integration only if evidence supports a
   material benefit. The creator decides whether the resulting behavior feels
   right.

---

## 9. Acceptance

### 9.1 Wall and ceiling behavior

A creator-driven approach, climb, throttle release, slide/fall, and any continued
momentum must match §1a. Capture supporting wheel/contact state, forces,
gravity, orientation, and velocity in the pinned server/client traces. Do not
make an unreviewed height, speed, or loop-duration threshold a pass/fail gate;
review proposed numeric limits with the creator. Visible penetration or
unexplained contact response is a failure to investigate, not a reason to add a
vehicle-specific adhesion rule.

### 9.2 Rest and landing

A settled vehicle is accepted only with all four wheels supported or on the
roof; any stable side, edge, or corner rest is failure. Wheel-ground landing has
no upward bounce. Pose-class acceptance does not set a numeric settle duration
or velocity threshold; the creator must review those before an agent uses them
as hard gates. Creator acceptance of visible driving feel remains separate.
Measure chassis impact restitution separately from wheel support.
The shared rigid-body/contact path should produce the natural rest without a
scripted pose correction or vehicle-specific righting force.

### 9.3 Ball

`va_ball_reset` returns the ball to the authored spawn; a moving
`va_ball_pass` targets ahead of the car; car-ball contact transfers angular
momentum in a way the creator accepts. Compare world bounce and wheel/face/
corner contacts against RocketSim as a reference, then review any numeric target
with the creator before making it a gate. No per-part multiplier or
vehicle-specific contact rule is implied.

### 9.4 Human handling acceptance and performance gates

The creator drives the visible build before an agent repeats the human-recorded
case. The agent may derive fixed regression routes only after repeated creator
acceptance, following `docs/workflows/runtime-scenario-validation.md`.

For each behavior pass, record both performance scopes on a comparable pinned
workload: every client frame against 4.167 ms (240 FPS), and authoritative
server ticks against 16.667 ms (60 Hz), including the established 99.99% gate.
Do not tune to an unreviewed physics threshold; review numeric limits with the
creator before treating them as acceptance criteria. Human feel acceptance and
journal proof remain separate.

Older loop proposal is preserved in §10c only; it is not a handling target.
---

## 10. Cross-spec ownership and reconciliation

- `docs/specs/vehicles/vehicles.md` §7 and older ground-attitude/settle notes and `docs/specs/gamemodes/vehicle-arena.md` §14, §17.7, and §23 contain older RL-profile text. Those paragraphs are now explicitly marked historical; where another conflict is found, move it to that document's historical section. The generic non-RL vehicle contract stays in `vehicles.md`.
- `docs/architecture/collision/collision.md` owns the shared fixed-tick and contact-step rules. The RL model may use internal force substeps only as already agreed there; they do not authorize vehicle-only contact behavior.
- The creator-approved live behavior in §1a is the target. This document remains DRAFT until its remaining cross-spec conflicts and reviewed numeric limits are reconciled.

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
- **Surface-support force:** a current RocketSim-derived implementation
  mechanism, not an accepted requirement for permanent adhesion.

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

## 10c. Historical proposals and superseded decisions — not active requirements

The following material is retained to explain how the specification evolved. It
must not be used as current acceptance unless §1a or the current decision log
explicitly re-adopts it. Some unrelated match/presentation decisions may still
be owned by their mode specs.

### Earlier loop proposal (retained for instrumentation history only)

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


### Earlier decision-log entries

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
| 2026-12-10 | Keep RocketSim reference numbers as the baseline while tracing the C++ solver; compare the actual chassis collider and wheel rays/contacts against the world, and keep a separate visual shell (creator supplied Nissan Skyline R34 GLB). Investigate rear-wheel vs front-wheel settle time, side landings, wheel-only wall contact, dodge cancellation, ball impulse transfer/snap, and ball-cam framing that keeps both car and ball visible. Scale ball-hit sound so stronger impacts are louder and lower-pitched. Do not tune guessed values such as wheel size until solver geometry and first incorrect tick are measured. | Creator live-play report; no matching game client/process or live driving journal was available during intake. Existing gen1159 ball handoff scenarios had previously passed, so a newly reported snap must be reproduced before reopening that fix. The requested camera and handling bounds remain qualitative until creator review. | `issue-76c1a6c2ff82`; `issue-e5a086b0a441`; damage/effect report `issue-d1f8fbc9e984`; supplied asset `assets/objects/things/gamemode-objects/vehicles/nissan-skyline-gt-r-r34` |
| 2026-12-10 | Body-contact actor damage (`src/network/server-body-contact.cpp`, authored/Luau parts only) excludes arena actors: `tickServerBodyContactDamage` skips vehicle chassis (`vehicleChassis`), the arena ball (`vehicleBallCollisionOwner` / `ArenaBall::find()`), and `applyPartActorDamage` skips seated player victims (`seatedVehicleId != 0`). The seated server pos is the seat anchor inside the chassis, so centre-proximity damage hit the driver with their own moving car/ball every 12 ticks (run `20261210_154414_01`: 2457 hits, damage clamped 80, deaths at 1.9-3.5 m/s); the resulting blood-spray billboards at the seat read as a bloody cube. On-foot victims of authored parts are unchanged. RL modes have no health system for the driver, and `vehicle_freeplay`/`vehicle_arena` set `presentation.blood=false` + `blood_enabled=false`. | Creator report ctx-db13f0f53f1e / ctx-2d019bbbfa25: damage whenever moving, blood square/cube on hit, "Rocket League game mode doesn't have any like health". Journal trace in `issue-d1f8fbc9e984`. | `issue-d1f8fbc9e984` |
| 2026-12-10 | Use RocketGPU Full-State Suite and catSim as pinned external replay references. Target 100% bitwise canonical-state repeatability for identical MiMITA replays; for MiMITA versus reference, target 99.99999% of body-ticks within per-field 0.001 SI limits and report exact body-state matches separately. Preserve exact discrete outcomes and critical-error gates, score held-out scenarios separately, and begin with rear-wheel-first landing. | The creator selected general replay support and five-nines accuracy. catSim's published full-state benchmark demonstrates that 100% exact body-tick agreement is possible when hidden contact/timer state is mapped; its lower public-state score shows state completeness must be measured separately. Interpret 0.001 as m, m/s, rad/s, and orientation rad; report raw counts and unsupported mappings. | `ctx-8550d983173d`; `issue-e5a086b0a441`; §2d; <https://github.com/thecosmicskye/RocketGPU-fullstate-suite>; <https://github.com/adventure-gpt/catsim-public/blob/main/docs/BENCHMARKS.md> |

The 120 Hz chassis-contact-step proposal in this history was superseded by the
measured distinction in §3a: vehicle force substeps and shared entity integration
are separate stages. The 2026-12-01 handling contract in §1a, as reaffirmed in the current
decision log, is the creator-approved behavior.

---

## 10d. Review checklist

- `docs/specs/vehicles/vehicles.md` (generic non-RL contract; identify obsolete RL-specific wording for historical relocation)
- `docs/specs/gamemodes/vehicle-arena.md` (mode rules, wall/ceiling, ball)
- `docs/architecture/collision/collision.md` (60 Hz world, 120 Hz exception)
- `docs/specs/networking/network-event-contract.md` (event envelope)
- `docs/specs/dev-loop/agent-proof-and-verification.md` (proof rules)
- `external/rocketsim/PARITY-PLAN.md` (inventory and constants)
- `src/vehicles/vehicle-system.cpp`, `rl-constants.h`, `vehicle-profile.*`
- `src/physics/physical-entity.cpp` (pair matrix)
- `src/network/server-packet-chat.cpp` (server test commands)

## 10e. Migration phases

1. **Reconcile the contract:** move conflicting historical requirements out of
   active sections in this spec and its companion RL-specific sections; review
   every numeric physics limit with the creator.
2. **Inspect and reproduce:** discover any live process first; the creator drives
   one selected case in the visible window and records the exact input/geometry.
3. **Diagnose:** identify the first incorrect input, support, contact, force, or
   pose state. Check the shared owner before proposing a vehicle-specific rule.
4. **Implement one agreed fix:** one behavior, one owner, one falsifiable
   hypothesis. No vehicle-specific physics rule; use the shared physical-object
   path wherever the same contact defect exists.
5. **Creator review, then agent repeat:** the creator drives the visible
   candidate first. After repeated acceptance, an agent may repeat the same
   human-recorded route and add its narrow regression.
6. **Performance gate on every pass:** pin comparable client/server workload and
   record 240 FPS client frames and 60 Hz authoritative ticks; keep these
   measurements distinct from handling feel.
7. **Compare references only when useful:** compare RocketSim/Bullet on matched
   conditions; consider library integration only when evidence supports it and
   the creator reviews the tradeoff.

---

## 11. Current decision log (active)

| Date | Decision | Rationale | Reference |
|---|---|---|---|
| 2026-12-13 | Add RocketSim as a selectable direct backend for RL freeplay; retain MiMITA as the comparison backend and do not remove it before the full verification gates pass. | The user explicitly directed reuse of RocketSim where available, a playable freeplay proof, one backend owner per car/ball, and dual-backend comparison. This supersedes the prior conditional “consider library integration only when matched evidence supports it” wording. C++17/MinGW, arena conversion, adapter ownership, network determinism and runtime parity remain proof gates, not reasons to continue reimplementing before a direct-backend feasibility pass. | `issue-e5a086b0a441`; `rocketsim-backend-integration.md` |
| 2026-11-30 | Establish unfamiliar RL handling through repeated creator live-play review before deriving automated regressions; wheel-supported landings have zero rebound; boost input itself does not add rotation | Automated events passed while ground drive, landing, and wall behavior were still reported wrong; events prove only their captured paths | `ctx-fad7dc9bef01`; `issue-e5a086b0a441` |
| 2026-12-01 | Target Rocket League as closely as practical; RocketSim/Bullet are comparison references; wheel-first landings do not rebound; throttle recovers a roof-first car in about 0.5–0.75 s; boost alone does not right it; gravity and momentum govern wall/ceiling support; show exact solver shapes/forces; improve shared object physics when the defect is shared | Creator-approved handling decisions; numeric claims remain unproven | §1a; creator interview, 2026-12-01 |
| 2026-12-02 | Resolve contradictions first and reorganize this spec; move older conflicting rules to history; creator driving judgment decides feel; creator drives before agent repeats the same route after repeated acceptance; review numeric limits with creator; avoid vehicle-specific rules; consider library integration only when evidence supports it; include 240 FPS / 60 Hz gates in every pass | Creator's answers to the ten-question spec interview | `ctx-db6aa4a7aa3e`; `issue-e5a086b0a441` |
| 2026-12-02 | Vehicle input is device-agnostic with the creator's stated controller bindings; held jump raises initial jump; an air jump requires four-wheel surface contact then departure; no visible jitter from any supported view; two-wheel driving may occur in motion but side-rest is never accepted; continuous boost should produce smooth sustained surface transitions without special-case vehicle physics | Creator's control and handling clarification; exact air-jump surface scope and route inputs remain open | `issue-e5a086b0a441` |
| 2026-12-02 | Two-wheel balance while moving is allowed; wheel-ground landings have zero wheel bounce; the only requested wheel-contact bounce exception is all-four-wheel ball contact; a temporary wheel-contact force holds on floor/wall/ceiling until gravity wins | Creator clarification; physical rebound versus aerial jump/flip reset meaning remains open | `issue-e5a086b0a441` |
| 2026-12-03 | Add truth-layer landing/rest/bounce and ball out-of-bounds events before tuning behavior; `vehicle.bounce` is a periodic sample, `vehicle.physics.bounce_detected` is the real rebound event | Aggregated wheel counts and a periodic sample cannot prove whether a landing bounced or rested on an edge; the live ball fell to z=-60 with no reset | Run `20261203_170530_01`; `issue-e5a086b0a441` |
| 2026-12-03 | Treat support-plane agreement from wheel contact normals, not contact-height spread alone, when classifying an edge | A car resting on a ramp has different wheel contact heights but one shared plane; height spread alone would falsely flag it | `vehicle.landing.edge`/`vehicle.rest.edge` implementation |
| 2026-12-04 | Lower RL tire `mu` from 1.5 to 1.0, set car-world restitution to 0.0, and enlarge the front wheels to 0.15 m while keeping the rest ray distance | Creator live playtest: wheel friction too high, wheel/chassis landings bounce, front wheels look too thin; no visible wheel bounce is required in RL mode | `issue-e5a086b0a441`; live run `20261203_230348` |
| 2026-12-04 | Use a radial/cardinal stick gate: a mostly left/right hold must not leak pitch, and a mostly up/down hold must not leak steer | Creator requested a stick deadzone that preserves cardinal holds on controller | `issue-e5a086b0a441` |
| 2026-12-04 | Dodge cancel damps the existing flip spin instead of zeroing it, and does not grant air control during the cancel | Creator: cancel should slow forward rotation, never reverse it, and keep momentum | `vehicle.flip.cancel`; `issue-e5a086b0a441` |
| 2026-12-04 | Sticky force is 0.75 g at contact and rises to 2.0 g on walls when throttle/boost/momentum is present | Creator live playtest: the wall force felt too weak for arcade RL wall driving; this intentionally exceeds the prior 0.5/1.5 reference | `issue-e5a086b0a441` |
| 2026-12-04 | Powerslide lateral grip drops to 0.05; `vehicle.powerslide` records input, grip, lateral speed, yaw rate, and surface normal | Creator: ground powerslide did not slide; evidence needed before further friction tuning | `issue-e5a086b0a441` |
| 2026-12-04 | Adopt `rl-freeplay-1to1.md` as the implementation contract for single-car freeplay. It pins RocketSim/Bullet references, the 120 Hz step order, suspension/friction/pushback formulas, ball and goal authority, and the differential acceptance scenarios. The creator's "no wheel bounce" decision overrides RocketSim's car-world restitution 0.3; car-world body restitution stays 0.0. | Creator asked for an exact-reference spec that, if followed, yields 1:1 freeplay car+ball behaviour; existing prose spec did not name owners or tolerances | `issue-9a83c12db29a`; `rl-freeplay-1to1.md` |
| 2026-12-04 | Wheel lateral friction follows RocketSim `resolveSingleBilateral`: 0.2 damping × lateral curve × mass/3 × dt × `tire.mu`, not a full effective-mass cancel. Wheel pushback may only cancel the current approach speed and must never add separation velocity. Wheels widen to 0.22 m visually; the physics remains ray + radius. | Creator: car feels sticky against the world; run `20261204_013749` shows 64/80 pushback wheel-ticks separating and launches up to +9.97 m/s | `issue-9a83c12db29a`; `rl-freeplay-1to1.md` §7-8 |
| 2026-12-04 | Dodge cap is 5.5 rad/s (`CAR_MAX_ANG_SPEED`), not the earlier 12 rad/s; `vehicle_dodge` and `vehicle_sticky` live overrides; sticky base 1.0 with 1.5 × (1−|up.z|); auto-roll runs with throttle on partial wheel or chassis contact; bounded edge recovery after 0.25 s still; camera minimum distance is clamped by the collision probe. **Superseded for the dodge cap by the full-flip 9.5 decision below.** | Creator playtest: dodge roll too quick, no edge resting, camera leaves the ring, want live adhesion tuning. Run `20261204_022212` measured 12.0 rad/s and 6 edge landings | `issue-9a83c12db29a`; `rl-freeplay-1to1.md` §9-12b |
| 2026-12-04 | Shared contact solver warm-starts a persistent per-body/triangle/local-point impulse cache, recomputes lever arms after clustering, and sleeps only when linear and angular velocity are low | Bullet `btPersistentManifold.cpp:212/247`, `btSequentialImpulseConstraintSolver.cpp:923`, `btRigidBody.h:499`; old solver started every row at zero and averaged points without recomputing `r` | `rl-freeplay-1to1.md` §13 |
| 2026-12-04 | Dodge is time-based (0.65 s torque), applies torque in the car-local frame, has no 360° termination or post-flip damping, and cancels proportionally. Default live cap 9.5 rad/s (creator override; RocketSim 5.5). A full 360° in 0.65 s requires 9.67 rad/s; 5.5 stops at ~205°, and run `20261204_030120` measured 229° with 109 flips. | Creator: "dodge speed too slow", "why don't I full flip", cancel too abrupt. This intentionally exceeds RocketSim's cap for a full flip, with `vehicle_dodge` live tuning | `issue-9a83c12db29a`; `rl-freeplay-1to1.md` §10 |
| 2026-12-04 | Server remains authoritative and both sides simulate. The client predicts the local car and ball at 120 Hz. The ball uses its dedicated `arena-ball` reconciliation block, collides with the **local predicted car** (not the server-mirror car), and never mixes position 0.15 or snaps at 4 m. Freeplay is the single-client case, not client-owned state. | Creator: "client predict the whole time" but others will join; run `030120` has 90/90 client ball contacts with `car_velocity_before = [0,0,0]` (29/29 server nonzero), a 52 m divergence, and repeated 4.3 m resyncs | `issue-9a83c12db29a`; `rl-freeplay-1to1.md` §12a |
| 2026-12-04 | 120 Hz is already the entity/vehicle/ball island (`advanceKinematics`, `simulationTick` ~119.5/s). The work is unification: remove the 240 Hz double `rlParityWheels` call, split one call into RocketSim's two passes, audit 60 Hz math/timers, and keep network at 60. Edge recovery targets the contact normal; wall adhesion gets a 2–4 tick grace; powerslide blends RocketSim's steering curve. | The earlier spec called 120 a migration; live `simulationTick` proves it exists. The double wheel call and 60-based airtime/boost math are the real defects. Run `030120`: 7 side recoveries target world up, 151 stick samples lose contact, powerslide uses only the normal curve | `issue-9a83c12db29a`; `rl-freeplay-1to1.md` §12b/§15 |
| 2026-12-04 | Correct the 120 status: the old double `rlParityWheels` call is already gone (one call at `vehicle-system.cpp:5782`), and airtime/boost math is 120-aware (`/120`, `tickScale = dt*60`). Only the two-pass split remains. | The spec's §2/§3 still described the obsolete 240 Hz double call and 60-based airtime, which would mislead the next agent | `issue-9a83c12db29a`; live run `20261204_035134` |
| 2026-12-04 | Restore `airControl.maxAngularVelocity` to **5.5** in both `rl_soccar*.json` profiles; the dodge cap stays 9.5. The 9.5 had been applied to the air-control clamp as well as the flip clamp. | Run `035134`: 49 flips, actual rotation median 349.5°; the perceived fast roll and "holding square rotates to flat" match a 9.5 air cap on top of the 9.5 dodge cap. RocketSim `CAR_MAX_ANG_SPEED` is 5.5 | `issue-9a83c12db29a`; `rl-freeplay-1to1.md` §2/§10 |
| 2026-12-04 | Dodge cancel adds residual-spin damping about the flip axis (`exp(-rate*dt)`), default 20/s, live `vehicle_cancel <rate>`; the torque stays proportional and linear velocity is untouched. Acceptance: 90–95% of the spin removed in 150–200 ms, no instant stop. | Run `035134`: 22 cancels, `cancel_scale` reached 0.16 but spin stayed 9.48 rad/s. Scaling the torque alone cannot remove the already-built spin | `issue-9a83c12db29a`; `rl-freeplay-1to1.md` §10/§14 |
| 2026-12-04 | Air control/righting is gated on **no wheel contact**, not on "not supported". A roof/chassis-supported car can use stick pitch/yaw/roll to return to its wheels; wheel contact keeps the suspension/auto-roll path. | `supported` includes `lastContactedWorld`, so a roof/side car was treated as grounded and got no air control. Creator: "the air roll is slow to get back on the actual wheels" | `issue-9a83c12db29a`; `rl-freeplay-1to1.md` §10 |
| 2026-12-04 | `containArenaVehicle` clamps to the **nearest valid region** (field or goal recess) and logs `region`/before/after. The physical recess is `|x|<=60`, `|y|<=goalHalf`, `z<=goalHeight`; the goal detection volume is separate. Never snap a car from the recess to `|x|<51.2`. | Run `035134`: two `vehicle.out_of_world` clamps at `x=57.80,y=8.517` and `x=-59.58,y=-0.658` snapped to `x=±50.83` because `inGoalMouth` used `goalHalf - kCarHalf` and `60 - kCarHalf` | `issue-9a83c12db29a`; `rl-freeplay-1to1.md` §12d |
| 2026-12-04 | Wall adhesion keeps a **7-tick** (58 ms) grace from the last wheel normal, and every `vehicle.stick` sample carries per-wheel ray origin/direction/distance/max-distance, contact point/normal, triangle, suspension length/force, and chassis contact. | Run `035134`: 76 stick samples, contacts fell 4 -> 1 -> 0 and the old 4-tick grace ended before the seam was crossed; the ray data is needed to tell a ray miss from a chassis-first landing | `issue-9a83c12db29a`; `rl-freeplay-1to1.md` §10 |
| 2026-12-04 | Edge recovery fires while the car is still rocking (speed < 2.5 m/s, angular < 3.0 rad/s), after 24 ticks, with a 240-tick cooldown; the target is the nearest stable face (wheels or roof), not always wheels. | Run `035134`: 11 edge landings and only 3 recoveries; the old 0.5 m/s / 0.5 rad/s and 15-tick gate missed rocking corners, and repeated recovery logs showed no cooldown | `issue-9a83c12db29a`; `rl-freeplay-1to1.md` §10 |
| 2026-12-04 | Chassis contacts emit a bounded `vehicle.contact.torque` every 30 ticks with per-cluster `r`, impulse `J`, `r × J`, and the resulting angular-velocity delta. | `vehicle.physics.chassis_contacts` is trace-gated, so the edge/goal torque could not be audited; the solver already recomputes `r` after clustering | `issue-9a83c12db29a`; `rl-freeplay-1to1.md` §13 |
| 2026-12-04 | Ball reconciliation adds a velocity-preserving position-error term (`serverVelocity + error*2.5/s`, capped 10 m/s, blend 0.20) and logs per-contact ball/car poses, ball angular before/after, and `network_tick`. Hard snap only for a detected server reset pose or a >25 m safety divergence, with `reason`. | Run `035134`: 304 soft-correct rows median 3.69 m and 28 hard resyncs median 8.2 m; velocity-only correction had no position term, and the 8 m threshold snapped ordinary divergence | `issue-9a83c12db29a`; `rl-freeplay-1to1.md` §12a |
| 2026-12-04 | `rlParityWheels` is compute-then-apply: all four wheels' raycasts, suspension, friction and drive impulses are computed from the same pre-force state, then applied once; fixed-size scratch arrays, no per-tick heap allocation. | The old pass applied suspension and friction wheel-by-wheel, so wheel 0 changed wheel 1's measurement; RocketSim resolves the set from one state | `issue-9a83c12db29a`; `rl-freeplay-1to1.md` §12b |
| 2026-12-04 | The whole-game build worker fails closed with `source_changed_during_build` (path and both hashes) when a live source differs from the manifest/snapshot it compiled, instead of publishing a generation that omits the save. | Gen 1023 compiled pre-final hard-link snapshots of `vehicle-system.cpp` and `vehicle-commands.cpp` and published without naming either file (`issue-df4cf4a36f14`) | `issue-df4cf4a36f14`; `docs/specs/dev-loop/agent-build-queue.md` |
| 2026-12-05 | Restitution is per contact: car-world 0.3, car-car 0.1, car-ball 0, ball-world 0.6/0.35. Wheel/suspension landings do not bounce; chassis/roof/corner impacts do. | Creator: “the car does bounce but wheels don’t”; RocketSim `CARWORLD 0.3`, `CARCAR 0.1`; the old global 0.0 was wrong | `issue-9a83c12db29a`; `rl-freeplay-1to1.md` §4/§13 |
| 2026-12-05 | 1:1 default has **no edge catch**; the car falls off a corner under COM. The stylish edge-catch (+2.5 g sticky) is an opt-in `vehicle_edgeassist on`/profile mode. | Creator: keep the stylish behavior available but 1:1 should recreate Rocket League; the all-four plane check made wall landings into edge recoveries | `issue-9a83c12db29a`; `rl-freeplay-1to1.md` §10 |
| 2026-12-05 | Sticky default is RocketSim’s 0.5 + 1.0*(1-|up.z|) = 1.5 g wall / 0.5 g floor; the stylish profile keeps 1.0 + 1.5 = 2.5 g. `vehicle_stickywall` tunes the wall term live. | Creator: sticky was too strong and was masking weak wheel contact; RocketSim `Car.cpp:485-495` | `issue-9a83c12db29a`; `rl-freeplay-1to1.md` §9 |
| 2026-12-05 | Powerslide ports RocketSim `HANDBRAKE_LAT_FRICTION_FACTOR_CURVE` 0.1, `HANDBRAKE_LONG_FRICTION_FACTOR_CURVE` 0.5->0.9, non-sticky both axes, and scales drive by the long factor; the analog handbrake ramps before friction. | Creator: full throttle + full steer should produce a controlled 180, not a spin; the old constant 0.05 lateral grip had no long path | `issue-9a83c12db29a`; `rl-freeplay-1to1.md` §10 |
| 2026-12-05 | Ball ownership uses a local-predicted chassis flag, not the `serverDriven` flag; ball sphere contacts orient the normal toward the previous valid side and the build uses a Bullet-style manifold/internal-edge path. The D-pad pass remains a smooth freeplay assist with before/after evidence. | All 331 client `arena.ball.contact` rows had zero car velocity; the server ball reached |y| 44.82 and reset at z=-9.1; the pass sets velocity only | `issue-9a83c12db29a`; `rl-freeplay-1to1.md` §12a |
| 2026-12-08 | Reduce the vehicle boost effect's configured alpha from 0.35 to 0.25 to keep the arena visible through it; the value remains editable in `config/effects/vehicle-boost.json`. | User first said 0.5, then suggested 0.2 or 0.3 because the boost visual obscures the world. 0.25 is a reversible midpoint and needs visible review. | `ctx-667268510dd9`; `issue-76c1a6c2ff82`; `config/effects/vehicle-boost.json` |
| 2026-12-05 | Boost FX values move to `config/effects/vehicle-boost.json` (color/alpha/endAlpha/scale/halfSize/spawn interval/sound) with hot reload. | Creator could not see through the full-alpha boost orb; effects should be editable without a rebuild | `issue-9a83c12db29a`; `config/effects/vehicle-boost.json` |
| 2026-12-06 | A settled vehicle passes only with all four wheels or on its roof; any stable side, edge, or corner rest fails, and settling must emerge from shared physics with minimal special cases. | User clarified the allowed pose classes and requested natural rigid-body settling; numeric rest thresholds and human visual acceptance remain separate | `issue-dad84e4e7c50`; user clarification, 2026-12-06 |
| 2026-12-08 | Car wheel contact, boosted wall climb, release, and landing/settling are the first Rocket League backlog slice; ball authority follows. The F enter/exit control stays available while its prompt is hidden by default for Vehicle Arena readability. | User clarified car physics first, specified continuous real wheel contact on boosted wall climbs, zero adhesion without current wheel contact, and natural rear-wheel/roof settling. The previous ball-first order and grace/chassis adhesion rule conflict with this clarification. | `ctx-667268510dd9`; `issue-76c1a6c2ff82` |
| 2026-12-07 | Organize the reported Rocket League work under `issue-76c1a6c2ff82` with the ball authority handoff first; preserve the recently improved landing behavior; track camera, collision visualization, controls, seat entry, arena visuals, and integrated performance proof as separate ordered tasks. | Existing parent physics and focused ball/control issues already track related work; one visible backlog prevents the new report from fragmenting, while each behavior still needs its owning spec and live proof. Superseded on 2026-12-08 by the car-first decision above. | `ctx-6aa70afae491` (verbatim request); `ctx-0831e922a85b`; `issue-76c1a6c2ff82` |
| 2026-12-07 | Ball handoff is position-only and age-compensated; ball snapshots are 60 Hz; the client contact request carries a delta velocity; the ball has no linear cap by default; spin cap is RocketSim 6 rad/s with zero angular damping; wall adhesion uses a 16-tick full-strength grace; jump uses 1-5/6-15 60 Hz hold ticks; side-dodge cancel uses a per-channel latch; the vehicle camera uses a surface-relative frame and a separate ball-cam profile. | Live run `20261207_190347_01`: 1558 soft corrections (p50 0.455 m, max 24.771 m), 28 resyncs up to 51.14 m, and a 6.7 m/s one-snapshot brake; the old 10 m/s cap applied to total velocity. The user also reported wall stick loss, side-dodge cancel failure, and requested the fixed-tick jump model. The wall grace is superseded by the 2026-12-08 wheel-contact-only adhesion decision above. | `ctx-22b9053f85c6` (verbatim request); `issue-76c1a6c2ff82`; `issue-9a83c12db29a`; `rl-freeplay-1to1.md` §17 |
| 2026-12-07 | The arena ball is an analytic sphere: no local triangle proxy, exact sphere-vs-world-triangle contact, dedicated sphere-vs-body/car pair contact, centre±radius AABB, and `2/5 m r²` inertia. | User: "can u do p1 make the ball 100% a sphere". The old 16x32 proxy was still used by the entity pair path even though the world path had an analytic branch. | `ctx-22b9053f85c6`; `issue-76c1a6c2ff82`; `rl-freeplay-1to1.md` §11/§17 |
