# Rocket League physics and generic physical bodies

Status: DRAFT — for creator review. This document does not authorize
implementation by itself. Implementation follows the migration phases and the
build/evidence rules in `AGENTS.md` and `rocket-league-recovery-plan.md`.
Owner: unassigned (vehicle/physics).
Issue: `issue-e5a086b0a441`.
Companions: [`rocketsim-parity.md`](rocketsim-parity.md) (behavior authority),
[`rocket-league-recovery-plan.md`](rocket-league-recovery-plan.md) (process and
human-first review),
[`../moving-physical-objects/moving-physical-objects.md`](../moving-physical-objects/moving-physical-objects.md)
(generic body owner),
[`../../architecture/collision/collision.md`](../../architecture/collision/collision.md)
(collision hard rules), [`../../ROUTER.md`](../../ROUTER.md).
Reference record: `external/rocketsim/PARITY-PLAN.md`,
`external/rocketsim/README.mimita.md`.

## 1. Purpose

Make MiMITA's Rocket League mode behave like Rocket League by fixing the
underlying body/contact model, not by adding more car-specific assists. The same
work must leave a generic physical-body system that can accept an arbitrary
`.glb` with authorable mass, centre of mass, and scale.

## 2. Scope and what this spec does not own

In scope:

- the `PhysicalEntity` shape/contact contract for dynamic bodies;
- the rocket-league chassis and ball contact path;
- wheel support and pushback;
- the evidence needed to prove the behavior;
- the shape policy for arbitrary GLB bodies;
- the repository layout for read-only reference trees.

Not owned here:

- the desired handling values and human acceptance table; `rocketsim-parity.md`
  §1a remains the behavior authority, and its creator-approved contract wins on
  conflict;
- the human-first investigation process; `rocket-league-recovery-plan.md` owns
  that;
- the generic moving-object feature list; `moving-physical-objects.md` owns it;
- NPC, networking topology, map editor, HUD, or performance redesign;
- exact Rocket League retail behavior. RocketSim is the public proxy; the
  creator's driving is the final judgment.

## 3. Spec as a magic wand

If this spec is implemented 1:1, the car must land on four wheels, never sink a
wheel into the floor, drive away after a landing, settle naturally, and match
the reference behavior in §11. If those outcomes are not observed, the spec is
wrong and must be amended. A compile, a green assertion, or one good event is
not acceptance.

## 4. Evidence contract

Events are bounded: change-edge, sampled at <= 10 Hz, or 1 Hz aggregate. No
per-frame or per-contact event. Existing event names are used where they already
exist; new names are marked **[new]** and are implementation work, not current
behavior.

### 4.1 Good events

| Event | When | Fields that prove it | Proves |
|---|---|---|---|
| `vehicle.landing` | wheel-first landing | `up_dot_world_up`, `wheel_mask`, `vz_before`, `vz_after`, `rebound_apex_m`, `tick` | A four-wheel landing with no rebound |
| `vehicle.attitude` | sample while supported | `grounded`, `tilt_deg`, `pitch_rate_local`, `roll_rate_local`, `resting_penetration_m` | Flat, stable ground pose |
| `vehicle.state` | input/state sample | `throttle`, `boost_input`, `speed`, `wheel_mask`, `grounded` | Input reached the car and produced motion |
| `physics.entity.contact` **[new]** | change edge or 1 Hz | `tick`, `entity_id`, `shape_tier`, `contact_count`, `[point, normal, penetration, feature, surface_id]`, `correction_m`, `wheel_mask`, `wheel_contact_z[4]`, `floor_z` | The support normal, depth, and correction are correct |
| `physics.wheel.pushback` **[new]** | when pushback applies | `wheel`, `ray_distance`, `threshold`, `impulse`, `normal`, `tick` | A compressed wheel is pushed out, not left inside |
| `physics.shape.selftest` **[new]** | headless test | `case`, `result`, `normal`, `points`, `penetration` | Box/convex narrowphase is correct |
| `physics.glb.import` **[new]** | import, change edge | `path_hash`, `tier`, `hull_count`, `volume`, `com`, `mass_derived`, `mass_applied`, `reason` | An arbitrary GLB got a defined collision tier |
| `arena.ball.contact` | car/ball contact | `velocity_before`, `velocity_after`, `car_velocity_before/after`, `contact_point`, `normal` | Ball response is attributable |
| `arena.ball.extra_impulse` | RL hit impulse | `relative_speed_mps`, `added_vel_mps`, `hit_dir` | The deliberate non-conserving hit is bounded |

### 4.2 Bad events

| Event | When | Fields | Means |
|---|---|---|---|
| `vehicle.penetration` | chassis below surface | `penetration_m`, `normal`, `tick` | Contact/correction failed |
| `vehicle.jitter` | repeated support flip | `normal`, `position`, `tick` | Manifold or seam instability |
| `vehicle.out_of_world` | containment projection | `position`, `normal`, `tick` | Contact pushed the car out |
| `vehicle.rest.tilted` | rest on side/edge/nose/tail | `tilt_deg`, `wheel_mask`, `tick` | Sleep/rest rule wrong |
| `physics.contact.side_normal` **[new]** | support normal `n.z < 0.5` while upright on flat floor | `entity_id`, `normal`, `tick` | The box shell is still acting as the collider |
| `physics.solver.diverged` **[new]** | NaN/inf or correction > 0.25 m | `entity_id`, `correction`, `tick` | Solver failure; stop and diagnose |
| `physics.glb.open_mesh_dynamic` **[new]** | open mesh used as dynamic without override | `path_hash`, `reason` | Shape policy was bypassed |

### 4.3 Accuracy indicators

| Indicator | Target | Where |
|---|---|---|
| Resting chassis penetration | <= 10 mm | `vehicle.attitude.resting_penetration_m` |
| Resting vertical speed | `abs(vz) <= 0.02 m/s` | `vehicle.state` |
| Landing rebound apex | <= 20 mm | `vehicle.landing.rebound_apex_m` |
| Settle time after landing | <= 0.5 s | event tick delta |
| Flat-floor support normal | `n.z >= 0.95` | `physics.entity.contact` |
| Wheel contact below floor | 0 ticks | `physics.entity.contact.wheel_contact_z` |
| Max correction | <= 10 mm | `physics.entity.contact.correction_m` |
| Side/tilted/nose/tail rests | 0 | `vehicle.fuzz.report` |
| Seam normal flip at 5/20 m/s | <= 10 deg | `physics.entity.contact` |
| Seam speed loss at 5/20 m/s | <= 0.5 m/s | `vehicle.state` |
| Server tick | 60 Hz, within 10% of baseline | `measure-events.py --preset server-tick` |
| Client frame | 240 FPS target, within 10% | `measure-events.py --preset frame` |

## 5. Current state (facts)

### 5.1 Source facts

These are source readings, not runtime proof:

1. `PhysicalEntityShape` advertises Box, Sphere, Capsule, Cylinder, and Cone,
   but only Sphere has an analytic narrowphase
   (`src/physics/physical-entity.cpp`, `advanceKinematics` sphere branch). Every
   other shape is a list of `localTriangles` tested triangle-vs-triangle.
2. The car chassis sets `shape = Box`, then builds twelve triangles with
   `buildBoxCollisionTriangles`. The Octane wheel collision radii are zero, so
   the car is a hollow 12-triangle shell plus four ray springs
   (`src/vehicles/vehicle-system.cpp`, `applyVehicleEntitySpec` and
   `spawnInternal`).
3. Contact generation is `triangleTriangleIntersect` plus a rounded-feature
   fallback (`src/physics/movement/physics-collision-mesh.cpp`). A box whose
   side triangles cross the floor can report a side normal instead of the floor
   normal.
4. RocketSim computes wheel pushback with `resolveSingleCollision` and stores
   `m_extraPushback` when the ray is shorter than rest + radius - subtraction
   (`C:\mimita-reference\rocketsim\src\Sim\btVehicleRL\btVehicleRL.cpp`).
   MiMITA has no equivalent; `PARITY-PLAN.md` §3.2 lists it as MISSING.
5. The shared entity solver re-clusters contacts every step (max 8, radius 0.12
   m, normal dot 0.94), runs 8 iterations, and has no persistent manifold, no
   warm start, and no split impulse (`src/physics/physical-entity.cpp`,
   `solveEntityWorldContacts`).
6. Position correction runs before the velocity solve
   (`solveBatchedCorrection`), then the chassis gets one deepest-normal lift;
   upward chassis contacts are erased whenever a wheel claims support
   (`src/physics/physical-entity.cpp`, `advanceKinematics`). These are stacked
   vehicle-specific rules.
7. Car-vs-ball is triangle soup vs triangle soup, not sphere-vs-box
   (`collectEntitySurface`, `resolveEntityPairContact`).
8. The entity island already steps at 120 Hz
   (`advanceKinematics`, `kFixedDt = 1/120`). The defect is contact
   representation/resolution, not tick rate.

### 5.2 Existing evidence

- `2026-11-30`, run `20261130_000234`, generation 918, `rl_arena`: three
  wall/ceiling/fall/roof/floor cycles, no post-arm out-of-world, jitter, or
  tilted-rest events. The same run logged chassis penetration 0.15–0.24 m at
  23 m/s and 0.44–0.45 m at 0.3 m/s in a corner wedge. Server journal only; no
  human driving acceptance.
- Existing scenarios already cover the first slice:
  `rocket_landing_flat_v1`, `rocket_no_underground_v1`,
  `rocket_settle_fuzz_v1`, `rocket_ground_tilt_v1`.
- `object_spawn <glb>` already imports a closed-manifold GLB, recenters it,
  validates it, creates a dynamic `PhysicalEntity` with `TriangleMesh`, and
  computes mass/COM/inertia from the mesh
  (`src/terminal/object-commands.cpp`, `src/impact/destructible-mesh-loader.h`,
  `src/impact/impact-system.cpp`, `src/physics/mesh-mass-properties.h`).

### 5.3 Reference repositories inside the checkout

- The real RocketSim checkout is at `C:\mimita-reference\rocketsim`, pinned at
  `c2baacb8f4b441dd8505e63c2aeb5a1679b60b02`; Bullet 3.24 is at
  `libsrc\bullet3-3.24` (zlib).
- `external/rocketsim` inside the repo is a stale gitlink with no `.gitmodules`
  URL; `git submodule update --init` fails. It holds only the two tracked
  reference documents.
- `build.py` compiles `src/**` only (source manifest) plus the explicit
  `external/recastnavigation` directories; it does not compile arbitrary
  `external/` trees.
- `dev-loop.py` watches `src`, `include`, and three named external directories;
  a reference tree elsewhere under `external/` does not trigger rebuilds.
- `devscripts/source_manifest.py` walks the repository and its `EXCLUDE_DIRS`
  does not include `external`. A reference checkout under `external/` would
  appear in the manifest inventory even though it is not compiled.

## 6. Terms

- **Shape tier**: the declared collision shape (`Sphere`, `Box`, `ConvexHull`,
  `TriangleMesh`, `Compound`), separate from render geometry.
- **Contact manifold**: an ordered set of contact points for one body pair or
  body/surface feature, kept across ticks.
- **Warm start**: reusing last tick's impulses for the same manifold to converge
  faster and stop jitter.
- **Split impulse**: solving penetration as a separate pseudo-velocity so
  position correction does not add kinetic energy.
- **Convex hull**: the shrink-wrap around all mesh vertices. A chair becomes one
  blocky chair-shaped lump.
- **Convex decomposition**: cutting a concave model into several convex pieces.
- **Watertight / closed manifold**: a sealed surface with a defined inside and
  outside, so volume and inertia are meaningful.
- **Reference trace**: recorded inputs plus expected body state over time, used
  to compare MiMITA with RocketSim/Rocket League.
- **First incorrect state**: the earliest measured divergence from input to
  wheel contact to correction to pose.

## 7. Design

### 7.1 Shape contract

| Shape | Dynamic | Static/kinematic | Narrowphase |
|---|---|---|---|
| `Sphere` | yes | yes | analytic sphere/triangle (exists) |
| `Box` | yes | yes | SAT box/triangle, up to 4 clipped points |
| `ConvexHull` | yes | yes | GJK/SAT point/line/face features |
| `TriangleMesh` | no by default | yes | exact triangle/triangle (exists) |
| `Compound` | yes | yes | per-child convex hull at a local transform |

A shape name must mean a real collider. `Capsule`, `Cylinder`, and `Cone` either
get real narrowphase or become a convex hull/compound; they must not silently
continue as triangle soup.

### 7.2 Point, line, face

Reuse the existing rounded-feature vocabulary:
vertex as sphere, edge as capsule, face as triangle.

- vertex vs face -> point contact
- edge vs face -> line contact clipped to the face polygon
- face vs face -> polygon manifold, capped at 4 points
- edge vs edge -> closest point pair

A flat floor must produce a floor-normal manifold with up to four points. Two
coplanar triangles that belong to one authored box must merge into one manifold
so the diagonal seam cannot become a fake ridge.

### 7.3 Solver

Add one measured step at a time:

1. Persistent manifold keyed by `(body, world triangle/feature, featureId)`,
   refreshed each step.
2. Warm-started normal and tangent impulses with decay.
3. Split-impulse penetration correction.
4. Multi-point solve over the manifold, not the current 8-cluster approximation.
5. One solver path for body/world and body/body.

Do not keep the pre-solve teleport or the deepest-normal chassis lift once split
impulse is measured.

### 7.4 Wheel support and pushback

Keep the RocketSim raycast suspension baseline. Add the missing pushback:

- after a wheel ray hit, if `ray_distance < rest + radius -
  kSuspensionSubtractionM`, apply a capped impulse along the contact normal at
  the contact point, distributed across grounded wheels;
- the impulse prevents the chassis envelope from overlapping the surface while
  the ray still reports support;
- record `physics.wheel.pushback`;
- do not add a second adhesion force. The existing RocketSim-style sticky force
  in `updateArcadeControls` is part of the model.

The chassis box and the wheel ray must agree on support. The current rule that
erases upward chassis contacts when a wheel claims support is a temporary
workaround; remove it only after pushback and box contacts are measured
together.

### 7.5 Car and ball

- car chassis: one exact `Box` with the Octane hitbox and COM;
- ball: analytic `Sphere`;
- car/ball: analytic sphere-vs-box manifold, RL pair friction 2.0 and
  restitution 0;
- RL extra impulse stays bounded by the existing curve and 2-tick guard;
- body/world, car/world, ball/world, and car/car use the same solver.

### 7.6 Arbitrary GLB shape policy

On import, in order:

1. Parse and bake node transforms (rotation, scale, hierarchy).
2. Flip inverted winding; merge primitives per node.
3. Validate finite, non-degenerate triangles; compute AABB, volume, COM, and
   inertia.
4. Classify:
   - closed + convex -> one `ConvexHull`;
   - closed + concave -> one whole-mesh `ConvexHull` now, with an import event
     that names the filled volume; decomposition is a later pass;
   - open/non-manifold -> static `TriangleMesh`; for a dynamic body, reject with
     the exact reason or use a vertex hull with a warning, per asset policy;
   - very large triangle count -> collision LOD/proxy, never the render mesh at
     full density.
5. Cache the collision asset by resolved path + file hash + import policy.
   Entities reference the asset; they do not copy triangles per instance.

Mass/COM precedence:

1. creator override: `massKg`, `centerOfMass`, `density`, `inertiaScale`,
   `uniformScale`;
2. mesh-derived value from `computeMeshMassProperties`;
3. AABB box fallback with a warning when the mesh is open and no override is
   supplied.

The same GLB can be a heavy crate or a light barrel without re-exporting. The
journal records derived and applied values.

### 7.7 Reference repository layout

Use one ignored reference tree inside the checkout:

```text
external/reference/rocketsim/                 <- ignored full checkout
external/reference/rocketsim/libsrc/bullet3-3.24/  <- ignored, already vendored
external/reference/bullet3/                   <- optional separate upstream Bullet
external/reference/README.mimita.md           <- tracked pin, licence, do-not-build
```

Rules:

1. Copy, do not submodule. The existing `external/rocketsim` gitlink is broken
   and should be cleaned up separately.
2. `.gitignore`: `external/reference/` with an exception for
   `external/reference/README.mimita.md`.
3. Add `"external"` to `devscripts/source_manifest.py` `EXCLUDE_DIRS` so
   reference/vendor code cannot appear in the game source inventory.
4. Do not add the reference tree to `build.py`, the module catalog, or the
   dev-loop watch directories.

### 7.8 Exact code map

Slice 1 — real box/contact shape:

| File | Function / line | Change |
|---|---|---|
| new `src/physics/shapes/box-triangle-contact.{h,cpp}` | `collectBoxTriangleContacts` | SAT box/triangle, up to 4 points, world-face normal |
| `src/physics/physical-entity.h` | `PhysicalEntityShape` | Add `ConvexHull`; mark `TriangleMesh` static-only |
| `src/physics/physical-entity.cpp` | `advanceKinematics` ~940-946 | Dispatch `Box` to the new narrowphase |
| `src/physics/physical-entity.cpp` | `solveEntityWorldContacts` | Accept a multi-point face manifold |
| `src/vehicles/vehicle-system.cpp` | `applyVehicleEntitySpec` | Exact Octane extents, COM, mass, friction |
| `config/vehicles/octane_rl.json` | hitbox/COM/wheels | Exact RocketSim values |
| `src/network/multiplayer-physical-entities.cpp` | replication build | Send shape + half-extents + COM |

Slice 2 — wheel pushback:

| File | Function / line | Change |
|---|---|---|
| `src/vehicles/vehicle-system.cpp` | `rlParityWheels` | Apply capped pushback after a compressed ray hit |
| `src/vehicles/rl-constants.h` | constants | Name/tag threshold and cap |

Slice 3 — manifold solver:

| File | Function / line | Change |
|---|---|---|
| new `src/physics/shapes/contact-manifold.{h,cpp}` | `PersistentManifold` | Cache, warm start, split impulse |
| `src/physics/physical-entity.cpp` | `solveEntityWorldContacts` | Replace cluster/iteration loop |
| `src/physics/physical-entity.cpp` | `advanceKinematics` 1055-1058 | Replace the pre-solve teleport with split impulse; keep the chassis lift until Slice 4 |
| `src/physics/physical-entity.cpp` | `resolveEntityPairContact` | Multi-point two-body; sphere-vs-box |
| `src/physics/movement/physics-collision-core.cpp` | `solveBatchedCorrection` | Keep for actor capsule sweeps only |

Slice 4 — delete special rules (one per run):

| File | Function / line | Change |
|---|---|---|
| `src/physics/physical-entity.cpp` | `advanceKinematics` 947-981 | Delete upward-contact erase |
| `src/physics/physical-entity.cpp` | `advanceKinematics` 1240-1256 | Delete chassis lift |
| `src/vehicles/vehicle-system.cpp` | wall assist / attitude lock / settle roll | Verify gated off, then delete dead path |
| `src/physics/physical-entity.cpp` | `updateSettling` | Remove forced wheels-or-roof rest |

Slice 5 — arbitrary GLB tiers:

| File | Function / line | Change |
|---|---|---|
| new `src/physics/shapes/convex-hull.{h,cpp}` | `buildConvexHull`, `convexTriangleContacts` | Quickhull, point/line/face contacts, cache |
| `src/terminal/object-commands.cpp` | `object_spawn` | Shape policy, hull/mesh tier, overrides |
| `src/physics/mesh-mass-properties.{h,cpp}` | existing | Hull mass/COM/inertia, override precedence |
| `src/network/multiplayer-physical-entities.cpp` | spawn/replicate | Asset id + scale + shape |

## 8. Ordering, authority, and ownership

- The world tick stays 60 Hz. The entity island runs at 120 Hz; do not add
  render-frame collision.
- The server owns authoritative motion and contact. Clients predict the local
  car and interpolate remote bodies.
- One owner per concept: shape/narrowphase in the shape module; contact solve in
  `PhysicalEntity`; chassis forces in `VehicleSystem`; mass properties in
  `mesh-mass-properties`; GLB import in the existing importer.
- The car must not get a private solver or a private contact correction.
- Build through the root dev-loop only, one approved request at a time. Queue
  the DLL build note before the first compiler-input save. Read the postmortem
  after each build.
- No behavior change without a pinned run and a named first incorrect state.

## 9. Failure modes

- **Tunneling**: a fast body crosses a thin surface between ticks. Response:
  swept contact for the box/sphere, bounded per-tick travel.
- **Seam snag**: adjacent coplanar triangles give different support normals.
  Response: internal-edge/feature merge, not a global skin.
- **Deep penetration**: a body is already inside geometry. Response: split
  impulse/recovery with a bounded correction, not a one-normal teleport.
- **Side-normal support**: a box shell pushes sideways on a floor. Response:
  real box narrowphase; never accept a side normal as floor support.
- **Duplicate support**: suspension and chassis both claim the normal force.
  Response: trace which path owns the contact; one force owner.
- **Open mesh dynamic**: no defined inside. Response: static mesh or explicit
  hull fallback with a warning.
- **Stale manifold**: a cached point survives after the feature moved. Response:
  refresh by feature id and distance; drop stale points.
- **Replication mismatch**: client reconstructs a different shape. Response:
  send shape/asset id, not a triangle shell.

## 10. Performance budgets and evidence

The physics work is not allowed to buy handling with tick or frame budget.

- Entity step: fixed 120 Hz; no per-frame contact work; no allocation in the
  per-body contact loop.
- Contact cap: bounded per body per step. Existing `MAX_SOLVE_CONTACTS` and
  candidate budgets remain the limit until a measured change is approved.
- Server tick: 60 Hz on a matched workload, within 10% of baseline.
- Client frame: 240 FPS target, within 10% of baseline.
- Evidence: `measure-events.py --preset server-tick` and `--preset frame` on
  pinned runs, with run id, generation, map, mode, duration, and journal path.
- A budget miss is reported as a bad event or measurement report. Do not relax
  handling to pass the budget, and do not claim a budget pass from an idle or
  unmatched run.

## 11. Acceptance

### 11.1 Gates

**Gate 1 — shape correctness (headless).**
New `boxTriangleSelfTest`: flat floor, 30 and 45 degree ramp, box edge, box
corner, two coplanar floor triangles. Assert floor-normal manifold, up to four
points, correct penetration, winding symmetry. Existing
`physicalEntitySelfTest`, `physicalEntityPerfSelfTest`, and
`actorCollisionMeshSelfTest` still pass.

**Gate 2 — contact truth on the real car.**
Run the four existing scenarios with their current assertions, plus:
flat-floor support `n.z >= 0.95`; wheel contact at or above floor within 1 mm;
max correction <= 10 mm; zero side-normal support while upright.

**Gate 3 — Rocket League behavior parity.**
Record one reference trace in `devscripts/reference/rocket_parity_v1.json` from
a human-built RocketSim probe, a hand-derived `RLConst` trace, or a recorded
Rocket League clip with input overlay. Compare:

| Behavior | Input | Compare | Initial tolerance |
|---|---|---|---|
| Flat throttle | 0 -> full, 2 s | position/velocity at 0.5 s samples | 0.5 m, 0.2 m/s |
| Boost | full boost from rest | speed curve, 0-100 drain | 0.5 m/s, 0.1 s |
| Jump | tap and held | apex, air time | 0.05 m, 0.05 s |
| Double jump | jump, delay, jump | second impulse timing/height | 0.05 s, 0.05 m |
| Dodge | forward/side/back | heading, time to 360 | 10 deg, 0.05 s |
| Landing | 2 m drop | rebound apex, settle | 0.02 m, 0.1 s |
| Wall/ceiling | boost approach, 5 cycles | phase duration, min speed | 10%, 0.5 m/s |
| Ball drop | 5 m | bounce apex, rest | 0.05 m, 0.1 s |
| Car-ball hit | 10 and 20 m/s | ball speed/direction | 0.5 m/s, 10 deg |
| Rest | zero input on side/edge | natural rest behavior | must match reference |

**Gate 4 — human acceptance.**
The creator drives the visible build with a controller and records
`human_accepted` or the exact discrepancy for each item. This is the actual
"behaves like Rocket League" gate.

**Gate 5 — performance.**
`measure-events.py --preset server-tick` and `--preset frame` on matched
workloads: 60 Hz and 240 FPS target within 10%.

**Gate 6 — multiplayer.**
Two clients, same car/ball: same contact result within one tick, prediction
correction `dpos <= 0.03 m`, `dvel <= 0.3 m/s`, remote car shape matches.

### 11.2 First incorrect state

1. Did input reach the intended car on the pressed tick?
2. Did the wheel ray hit the floor with the expected distance and normal?
3. Did the chassis contact use the floor normal?
4. Did correction move the car <= 10 mm along that normal?
5. Did pose/velocity match the reference?

The first "no" owns the fix. Do not tune a later symptom.

### 11.3 Commands

```text
python devscripts/dev-loop.py --status
python devscripts/dev-loop.py --scenario-explain --scenario-file devscripts/scenarios/rocket_landing_flat_v1.json
python devscripts/dev-loop.py --scenario-file devscripts/scenarios/rocket_landing_flat_v1.json
python devscripts/evidence-watch.py list --json
python devscripts/evidence-watch.py show <run>
python devscripts/measure-events.py <run> --event vehicle.landing --field up_dot_world_up
python devscripts/measure-events.py <run> --preset server-tick
```

`measure-events.py` has no vehicle preset; add a `rocket-physics` preset or pass
explicit event/field pairs.

### 11.4 Deterministic settling scenarios

The existing `rocket_settle_fuzz_v1` remains the broad randomized soak. It is
not the corner-settling reproduction: launch mode 65 currently supplies a
fixed `MIMITA_VEHICLE_FUZZ=7`, but each kick starts from the prior result, so
the starting orientation and position drift across trials. A fuzz report does
not identify a replayable failing initial state. Keep the soak and add a
controlled case to the same vehicle and `PhysicalEntity` owners.

Each controlled case declares and records its own seed, exact start position,
orientation quaternion, linear velocity, angular velocity, chassis shape and
support surface. A seeded generator may choose from a bounded set of edge and
corner-biased states, but the resolved numeric state must be serialized into
the run result and the first owner event before integration. Replaying the same
test ID, seed, build, DLL generation, map/collision revision, and initial state
must reproduce the same fixed-tick input sequence. A trial must begin from its
declared state; it must not inherit the previous trial's pose or velocity.

`rocket_settle_fuzz_v1` accepts top-level `seed` and `initial_state` fields.
The root dev-loop sends the state to launch mode 65 through
`MIMITA_VEHICLE_FUZZ_STATE`, in the order position XYZ, orientation XYZW,
linear velocity XYZ, and angular velocity XYZ. The existing
`vehicle.drop.fuzz` event records the resolved state and seed for each kick.
When the controlled state is present, it replaces the randomized pose and
velocities at every kick; the seed still fixes the generated air-control input.

The wheel-less control is `rocket_rigidbody_settle_v1`, launch mode 81. It
creates two server-only dynamic `PhysicalEntity` boxes: an edge-biased case and
a level flat-face positive control. Neither owns a `VehicleState` or wheel
forces. `physics.rigidbody.settle` records `stage` (`started`, `sample`, or
`complete`), both bodies' initial and observed state, contact support, sleep,
and face-support classification. The complete verdict passes only when both
bodies reach sleep on a face; a missing start/sample/completion is
`INCONCLUSIVE`.

Because all three phases share the `physics.rigidbody.settle` event name, each
result assertion MUST select `where: {"stage":"complete"}`. The first
divergence must reference that completed record and report its observed value;
the `started` event alone is setup evidence, never a settling verdict.

For the car case, preserve the existing settling classification: after the
supported low-motion hold, the final pose is either upright on its declared
wheel support or roof-supported; a side, nose, tail, edge, or corner rest is a
failure. The first divergence is the earliest tick where initial-state
application, wheel/chassis support, contact response, orientation/velocity,
or the final rest classification differs from the expected path. Report the
full state for that tick and the exact supporting `events.jsonl` reference.
If the start pose, contact, or required state sample is missing, classify the
trial `INCONCLUSIVE`, never passing by absence of a bad event.

Add a wheel-less rigid-body control using the same chassis shape and mass
properties but no `VehicleState`, suspension rays, wheel forces, or recovery
input. It begins from a declared edge/corner contact state and goes through the
shared `PhysicalEntity` integrator and contact solver. The expected rest is a
stable face-supported body; an edge/corner-supported sleep or residual motion
after a claimed settle is a solver failure. A flat-face drop of the same body
is the positive control. Together, the two cases distinguish generic chassis
contact/solver behavior from vehicle wheel-support or recovery behavior.

These are diagnostic regressions for objectively observable physics. They do
not replace visible creator review for a new or changed handling feel. Once a
specific failing seed is confirmed and the corrected build passes that exact
seed with complete identity and journal evidence, preserve the seed and setup
as a permanent regression case; retain the broader soak as a separate check.

Implementation order:

1. Make scenario execution opt into a root-dev-loop isolated run and produce
   the compact result specified in [`../dev-loop/dev-loop.md`](../dev-loop/dev-loop.md).
2. Audit and execute the existing Rocket League scenarios against a pinned
   build; persist pass/fail/blocked/inconclusive results before changing the
   fuzz behavior.
3. Add the deterministic car initial-state case and preserve any reproduced
   failing seed.
4. Add the wheel-less solver case and its flat-face positive control.
5. Fix only the first incorrect owner, then rerun the original seed and every
   relevant existing settling/landing check.

## 12. History: attempts and results

| Pass | Change | Result | Status |
|---|---|---|---|
| 1. Initial attempt | RocketSim constants, raycast wheels, arcade assists (attitude lock, wall assist, settle-roll, forced rest) | Boost/air roll worked in some attempts; ground movement, flat landing, wheel support, rest disputed. Assists made the car behave by stacking rules. | Superseded |
| 2. Stronger physics | 120 Hz entity island, raycast suspension, COM-height friction, box chassis, analytic sphere/world, clustered sequential impulse | Wall/ceiling loop in run `20261130_000234` gen 918; same run logged 0.15-0.24 m penetration at 23 m/s and 0.44 m at 0.3 m/s in a corner. No human acceptance. | Current baseline; not accepted |
| 3. Real shapes + generic bodies | Real box/convex narrowphase, point/line/face manifolds, warm start, split impulse, wheel pushback, arbitrary GLB tiers, delete special rules | Not run | Proposed next pass |
| 4. Bullet island (fallback) | Prebuilt Bullet 3.24 for car/ball/crate island only; actor sweeps stay MiMITA | Not run; only if Pass 3 misses the thresholds | Conditional |

Why Pass 1 and 2 were not enough: both changed forces on a car whose collider
was still a triangle shell and whose solver had no manifold memory. More force
tuning cannot fix a sideways support normal or split support ownership.

### 2026-12-02 live gen 977 checkpoint

First visible, scenario-free live run of the box-contact + wheel-pushback
build. Run `20261203_034054`, game generation 977, `vehicle-freeplay` on
`rl_arena`, visible client, bullet-time controller path:

- `vehicle.auto_seat` at tick 195; player 1 in vehicle 1.
- Throttle through `vehicle_input local 1 0 0 1 0`: speed reached
  13.0-13.5 m/s, grounded, wheel mask 14-15, `resting_penetration_m == 0`.
- Jump `vehicle_input local 0 0 0 1 0 0 0 0 1`: airborne at tick 6642, four
  wheels back at 6648, wheel mask 15, tilt 2.03 deg, no
  `vehicle.penetration`. The spawn/landing event at tick 1387 also reported
  `max_penetration_m: 0`, `settled_on_wheels: true`, `wheel_mask: 15`.
- Grounded attitude after tick 1200 (vehicle 1, 95 samples): tilt median
  5.09 deg, p90 6.95 deg, max 8.64 deg. `surface_z == 1.0`, all four wheels
  grounded, `resting_penetration_m == 0`.
- Root cause evidence: every wheel reports `compression_m: 0`; the ray is at
  0.4595 m while the zero-compression ray would be 0.39255 m. The chassis is
  held above the spring's rest point by the port's `2.5x critical` damping.
  The chassis box's lowest corner is z=0.2168, so the box is not the support.
- `physics.wheel.pushback` fired 4 times, all on the unoccupied vehicle 2;
  vehicle 1 never compressed enough to reach the pushback threshold.

This proves the build runs and the landing is clean, but rejects the grounded
handling: the car sits at a visible tilt because the spring never carries it.
Next live change: replace `2.5x critical` damping with RocketSim compression
25 / relaxation 40 and retest the same route.

### 2026-12-02 gen 980-982 follow-up: client mirror box offset

- **Gen 980:** replaced `2.5x critical` damping with RocketSim compression 25 /
  relaxation 40. The server car then settled at **0.6 deg with ~21 mm wheel
  compression**; the client-predicted car was still 4.95 deg with zero
  compression, so the fix exposed a client/server difference rather than a
  remaining solver defect.
- **Gen 981 diagnostic:** one `vehicle.profile.resolved` row per vehicle. Live
  values: server `box_center=(0.138757, 0, 0.20755)`; client
  `box_center=(0, 0, 0)` with identical half extents. The client mirror had
  been created by the generic physical-entity replication path with a centered
  box, and `applyVehicleEntitySpec` did not rebuild the chassis triangles.
  That misplaced box was the 5 deg client rest.
- **Gen 982 fix:** `applyVehicleEntitySpec` rebuilds the chassis triangles from
  `spec.collisionCenter` (and any wheel spheres) so server spawn, client
  mirror, and local prediction share one collision box.
- **Live proof, run `20261203_040622`, gen 982:** client and server
  `vehicle.profile.resolved` both report
  `box_center=(0.138757, 0, 0.20755)`; at rest both report **0.6 deg tilt,
  ~21 mm compression, speed 0.05 m/s**. Throttle sample: **7.03 m/s at 0.6 deg
  tilt**. Jump/landing: `vehicle.landing` reported `tilt_deg=0.6039`,
  `wheel_mask=15`, `max_penetration_m=0`, `settled_on_wheels=true`. Zero
  `vehicle.penetration` for vehicle 1. The visible run was left running for
  creator driving.
- **Still open:** human feel acceptance, wall/ceiling, ball contact, hard
  landing, and the remaining special-rule deletion slices.

No vehicle-physics regression record is confirmed yet. The 2026-11-30
penetration sample is evidence attached to the issue, not a confirmed
regression; record one only after a pinned before/after reproduction.

## 13. Open decisions

1. **Scale semantics.** Uniform scale only, or non-uniform? Non-uniform changes
   the inertia tensor and is a larger change. Recommendation: uniform first.
2. **Old `external/rocketsim` gitlink.** Repair as a real submodule later, or
   remove it and keep only the ignored reference copy? Recommendation: leave it
   untouched in this pass; clean up separately.
3. **Bullet island trigger.** Which measured failure justifies Pass 4?
   Recommendation: two consecutive Pass 3 attempts that miss penetration or
   landing targets with a named missing owner.
4. **Grounded rule.** RocketSim uses `>= 3` wheel contacts; the creator's
   earlier requirement says four wheels before an air jump. Resolve whether
   that means ordinary jump reset, ball flip reset, or both.
5. **Car angular clamp.** RocketSim clamps at `5.5 rad/s`; the current profile
   uses `24` (dodge 12) for a 360 dodge. Resolve against measured dodge
   rotation.
6. **Ball spin cap.** RocketSim `6 rad/s`; current code `66 rad/s`. A 30 m/s
   rolling ball needs about 33 rad/s. Verify the source/units and measure before
   choosing.
7. **Side rest.** The creator wants no side rest; RocketSim/RL allow it at zero
   input. Keep at most one named bounded deviation.
8. **Dodge cancel latch.** The creator wants "cannot go back on the dodged
   direction"; RocketSim scales torque while held and returns on release. Name
   the deviation if kept.

## 14. Review checklist

- [`rocketsim-parity.md`](rocketsim-parity.md) §1a, §1b, §2b, §3, §5, §9.
- [`rocket-league-recovery-plan.md`](rocket-league-recovery-plan.md).
- [`../moving-physical-objects/moving-physical-objects.md`](../moving-physical-objects/moving-physical-objects.md).
- [`../../architecture/collision/collision.md`](../../architecture/collision/collision.md).
- [`../gamemodes/vehicle-arena.md`](../gamemodes/vehicle-arena.md),
  [`vehicles.md`](vehicles.md).
- [`../../workflows/runtime-scenario-validation.md`](../../workflows/runtime-scenario-validation.md).
- `external/rocketsim/PARITY-PLAN.md`, `external/rocketsim/README.mimita.md`.
- Code: `src/physics/physical-entity.{h,cpp}`,
  `src/physics/movement/physics-collision-mesh.cpp`,
  `src/physics/movement/physics-collision-core.cpp`,
  `src/vehicles/vehicle-system.cpp`, `src/vehicles/rl-constants.h`,
  `src/impact/destructible-mesh-loader.*`,
  `src/physics/mesh-mass-properties.*`,
  `src/terminal/object-commands.cpp`,
  `src/network/multiplayer-physical-entities.cpp`.

## 15. Migration phases

Each phase is independently buildable and provable. Do not combine phases.

1. **Phase 0 — contract.** This spec plus the reference-tree exclusion and the
   `rocketsim-parity.md` cross-link. No behavior change.
2. **Phase 1 — baseline.** Run the four scenarios on the current pinned build;
   add `physics.entity.contact` only if the existing journals cannot answer the
   first-incorrect-state questions.
3. **Phase 2 — Slice 1.** Real box/convex narrowphase for all dynamic boxes.
   Prove Gate 1 and Gate 2.
4. **Phase 3 — Slice 2.** Wheel pushback. Prove the wheel-in-floor and landing
   cases; keep the temporary chassis filter until this passes.
5. **Phase 4 — Slice 3.** Persistent manifold, warm start, split impulse.
6. **Phase 5 — Slice 4.** Delete the chassis filter, chassis lift, and dead
   assists one per run; keep only the named side-rest deviation if approved.
7. **Phase 6 — behavior parity.** Reference trace, Gate 3, human Gate 4.
8. **Phase 7 — generic bodies.** Arbitrary GLB tiers, mass/COM overrides,
   asset-id replication. Prove the five-model set in the moving-object spec.
9. **Phase 8 — multiplayer.** Gate 6 on a two-client run.
10. **Phase 9 — autonomous settling proof.** Isolate the existing scenario
    runner from the primary run; emit compact, identity-pinned results; audit
    the checked-in Rocket League scenarios; then add deterministic car and
    wheel-less body settling cases. Do not call the physics issue fixed until
    the exact reproducer passes on the changed generation.

## 16. Decision log

### 2026-12-02 — fix PhysicalEntity first, all dynamic bodies

Decision: fix the shared `PhysicalEntity` contact model Bullet-style inside the
existing world first; scope all dynamic bodies; first slice is wheel-in-floor
plus landing; do not integrate a second engine yet.
Rationale: source evidence points to the shared contact representation, not a
missing force value; a car-only path would recreate the special rules the
creator wants removed.
Evidence/context: `issue-e5a086b0a441`; §5.1 source facts; no live MiMITA
process at planning time.
Agreed by: creator via planning questions.

### 2026-12-02 — reference trees inside the checkout

Decision: keep the RocketSim/Bullet reference inside `mimita-v9` as an ignored
copy, with a tracked pin/licence document, and exclude `external` from the
source-manifest inventory.
Rationale: the creator wants the code present; the build does not compile it,
but `source_manifest.py` would inventory it without the exclusion.
Evidence/context: `build.py` source path, `dev-loop.py` watch directories,
`source_manifest.py` `EXCLUDE_DIRS`.
Agreed by: creator request; implementation pending.

### 2026-12-02 — arbitrary GLB is an import-policy problem

Decision: reuse the existing GLB importer and mass-properties owner; add a
convex-hull tier now, convex decomposition later, and point/line/face contacts.
Do not write a second GLB loader.
Rationale: `object_spawn` and the actor triangle loader already bake node
transforms and cache triangles; the gap is solid contact and dynamic-mesh
policy.
Evidence/context: `src/terminal/object-commands.cpp`,
`src/impact/destructible-mesh-loader.h`,
`src/physics/movement/actor-collision-mesh.cpp`,
`src/physics/mesh-mass-properties.h`.
Agreed by: creator; convex now, decomposition later.

### 2026-12-06 — reproduce corner settling from serialized initial state

Decision: keep the randomized settling soak, add deterministic car edge/corner
cases with explicit seed and complete initial state, and add a wheel-less body
control that uses the shared `PhysicalEntity` solver plus a flat-face positive
control. Run scenarios in an isolated root-dev-loop run and persist compact
results with exact references into the existing journals.
Rationale: the current fuzz sequence carries state from one kick into the next
and its fixed launch-mode seed cannot identify the pose that caused a failure.
The wheel-less control distinguishes the shared contact solver from vehicle
support and recovery behavior without a second physics implementation. A test
pass is meaningful only when its artifact, DLL, seed, state, and source events
are pinned.
Evidence/context: current user goal (2026-12-06); `issue-a4958b2df5e5`;
`issue-9a83c12db29a`; source audit of `MIMITA_VEHICLE_FUZZ` in
`src/vehicles/vehicle-system.cpp` and mode 65 in
`devscripts/dev-launch-modes.json`. No new runtime run was executed in this
specification pass.

### 2026-12-06 — bounded shared-solver control event

Decision: use the canonical `physics.rigidbody.settle` event with explicit
stage values for the opt-in server-only pair of test bodies, and preserve every
sample in the existing run's `events.jsonl` journal.
Rationale: an edge case and flat-face positive control must exercise the exact
same shared `PhysicalEntity` integrator without adding a second solver, game
mode, or test runner.
Evidence/context: user goal (2026-12-06); §11.4; canonical name added in
`docs/architecture/naming/canonical-names.md`.

### 2026-12-06 — select the completed rigid-body settling result

Decision: filter every `physics.rigidbody.settle` result assertion to
`stage=complete` and preserve the selected field value in a failed assertion.
Rationale: the event also emits `stage=started`; the old equality assertion
matched the startup event and reported `observed=null`, even though the final
tick-1200 record contained `verdict=FAIL`, `both_face_supported=false`, and
`both_sleeping=false`. The edge body failed in both the baseline and perturbed
cases while the flat control was face-supported. Falsifiable check: rerunning
either scenario references the terminal `stage=complete` event as the first
divergence, reports `both_sleeping=false` as the first failed selected field,
and retains `verdict=FAIL` in the same result. Evidence:
generation 1067; runs `20261206_174951` (`PHYSICS_3883`) and
`20261206_180156` (`PHYSICS_3886`); issue `issue-a4958b2df5e5`.
