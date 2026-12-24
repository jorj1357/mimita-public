# No Cooldowns, No Buffers (Hard Rule)

Movement and collision response are immediate. **If the user presses a button,
do the thing on the tick it is sampled.** There is no input buffer, no cooldown,
and no timer-based gating on dash, down-dash, jump, freeze, walk, air movement,
or contact reset. Abilities are gated only by availability and a fresh input
edge. Contact reset is a contact, not a timer. Do not add a timer as a
substitute for a contact, an edge, or an availability flag. The hot movement
owns the input edge; the input layer only samples raw key state. See
`docs/regressions/collisions/dash-down-dash-REG-2026-09-23.md`.

# Tick Rate Rule (Hard Rule)

All gameplay collision, damage, and physics MUST run at the fixed 60Hz tick rate, never per-frame. The game uses `constexpr double kClientFixedDt = 1.0 / 60.0` in `engine-tick-combat.cpp`. Running collision per-frame means:
- Low-FPS devices get fewer collision checks (unfair disadvantage)
- High-FPS devices get more collision checks (unfair advantage)
- Gameplay behavior varies by hardware

Weapon collision, NPC overlap detection, damage application, and knockback MUST use the tick accumulator pattern:
```cpp
const float tickDt = 1.0f / 60.0f;
const uint32_t ticksThisFrame = std::max(1u, (uint32_t)std::round(dt / tickDt));
for (uint32_t t = 0; t < ticksThisFrame; t++) {
    // collision + damage logic here
}
```

Never run collision logic in the raw render loop without tick quantization.

## Vehicle 120 Hz substep (documented exception, 2026-11-29)

The world tick remains 60 Hz. A vehicle whose profile sets
`rocketsimModel: true` evaluates its raycast suspension, COM-height friction
and tangent drive **twice per 60 Hz tick** (2 x 1/120 s) before the single
shared physics step. The substep is not a render-rate change and not a second
physics world: it is two force evaluations of the same car inside one fixed
tick, added because a single 16.7 ms explicit spring stored the landing impulse
and pogoed the car (measured z 0.17 <-> 0.31 on gen 901).

- Approved by the user on 2026-11-29 for Rocket League parity.
- Reference: Rocket League and RocketSim both run car/ball physics at 120 Hz.
- The shared broadphase and contact solve stay at 60 Hz; the substep only
  re-evaluates the car's force layers against the same candidate set.
- Other actors, damage and weapon collision remain 60 Hz.

## Collision Broadphase Efficiency (Hard Rule)

Before modifying any collision code, VERIFY that broadphase triangle gathering uses
the **cached path** (`gatherGLBTriangles`) and NOT the **uncached path**
(`gatherGLBTrianglesForSphere`).

The cached version (`physics-collision-glb-setup.cpp`) checks `getCachedTriangles()`
and `getCachedSuperset()` before doing any work. The uncached version
(`physics-collision-glb.cpp`) does a full spatial hash search and heap-allocates a
new `std::vector<int>` on every call. With 6 body parts × 3 passes × 6 substeps,
the uncached path runs ~250 times per frame.

### BAD — uncached, allocates, searches every time

```cpp
// physics-collision-glb.cpp — AVOID THIS
std::vector<int> gatherGLBTrianglesForSphere(
    const World& world, glm::vec3 center, float radius,
    const glm::vec3& move, const char* caller)
{
    std::vector<int> out;  // heap alloc every call
    AABB sweepBounds;
    sweepBounds.min = glm::min(center, center + move) - glm::vec3(radius);
    sweepBounds.max = glm::max(center, center + move) + glm::vec3(radius);
    appendChunkTrianglesForAABB(world, sweepBounds, radius, out, ...); // full search
    return out;  // copy + dealloc
}
```

### GOOD — cached, no alloc, instant on cache hit

```cpp
// physics-collision-glb-setup.cpp — USE THIS
void gatherGLBTriangles(
    std::vector<int>& out,  // pass in a reusable buffer
    const World& world, const Capsule& cap,
    const glm::vec3& move, const char* caller)
{
    out.clear();
    AABB sweepBounds = makeSweptCapsuleAABB(cap, move);
    // 1. Cache hit → instant return
    if (getCachedTriangles(sweepBounds, currentFrame, out)) return;
    // 2. Superset hit → instant return
    if (getCachedSuperset(sweepBounds, currentFrame, out)) return;
    // 3. Only if both miss → actual search
    appendChunkTrianglesForAABB(world, sweepBounds, ..., out, ...);
}
```

### Rules

1. **Never call `gatherGLBTrianglesForSphere` in a per-entity or per-sphere loop.** Rewrite to use `gatherGLBTriangles` with a reusable `std::vector<int>` scratch buffer, or build a union AABB and do one `appendChunkTrianglesForAABB` call for the union region.
2. **Never return `std::vector` by value in the collision hot path.** Pass output references instead.
3. **Before adding new collision queries**, check if the existing cached gather covers the region. If the new shape is inside or near an existing capsule/sphere that was already gathered, reuse its candidates.
4. **If a function does >10 broadphase gathers per frame**, it is a candidate for caching or batch-gathering.
5. **Use `PhysicsScratch`** (`physics-scratch.h`) for temporary buffers in the collision hot path. It provides reusable `ints`, `contacts`, and `vec3s` vectors.

---

# Architecture Enforcement Rules

One concept = one owner.

One file = one responsibility.

One function = one job.

Before adding a state variable:

Search repository for existing equivalent concepts.

Before adding a new file:

Explain why an existing file cannot own the behavior.

Avoid duplicate sources of truth.

Collision contacts are the source of truth for grounded state.

Timers may not invent collisions.

## Current triangle thickness semantics — 2026-09-28

The current actor-triangle path does not extrude triangles into permanent
solid prisms. Its rounded-feature shell is owned by
`MOVEMENT_FEATURE_SMOOTHNESS` in `src/physics/movement/physics-collision.h`:

- default value: `0.1` engine units, treated as meters by the current physics
  convention;
- when the rounded path is active, it tests the finite features of both
  triangles: vertex-to-triangle pairs behave as spheres, segment-to-segment
  pairs behave as capsules, and face interiors retain the exact triangle
  contact;
- the shell is a narrow-phase distance test (`distance <= 0.1`) and produces
  rounded response normals; it is not an independent infinite plane or a
  permanent mesh expansion;
- exact triangle intersection remains authoritative for penetration recovery;
  the rounded feature vector is blended into the response normal so edges and
  vertices do not select an infinitely sharp snag normal;
- the broad phase is expanded by the same feature radius so nearby finite
  features are not rejected before narrow phase. `collisionSkin` in
  `config/collision.json` is a separate configurable query/recovery margin;
  it does not redefine the `0.1` rounded feature radius;
- because both the actor triangle and the world triangle participate in the
  closest-feature query, adjacent faces can each produce contacts. Contact
  merging and the response-normal rules prevent a shared seam from becoming a
  repeated sharp bounce, but this is not a topological face weld.

Physical entities now call this same rounded path for world contacts. GLB
triangles and engine-generated triangles therefore share the same contact
language once supplied to `collectActorMeshContacts`; the source format does
not change the feature semantics.

The actor manifold also applies a small code-owned touching-face seam rule:
opposite-facing world contacts whose points are within 0.015 m are treated as
an internal block seam, and only the blocking/deeper side is retained. This is
separate from `collisionSkin` and `edgeTouchTolerance`; those values must not
be used to fake a topological weld.

Opposing contacts on the same world triangle are also merged within 2.5 times
the rounded-feature radius (0.25 m). This handles actor features that straddle
one face and report opposing normals; the filter runs before position recovery
and again before movement response. It does not merge contacts across
different triangles or change triangle geometry.

For a single actor part at a connected slope-to-wall edge, the manifold also
collapses nearby non-opposing feature contacts and retains the normal that
blocks the current movement direction. This avoids turning one geometric edge
into an artificial two-normal wedge while preserving separate contacts at
real corners. Nearby opposing feature contacts on that same actor part are
collapsed only when one surface blocks the intended move and the other does
not; two blocking faces at a real corner remain separate.

Triangle contact and depenetration retain the exact walkable face and rounded
feature geometry. Grounding on map triangles is classified from the oriented
world-face normal, not from a rounded feature response normal; a rounded edge
on a vertical wall cannot turn that wall into a floor. Walkable slopes retain
their oriented face normal for movement response and configured bounce. Only a
numerically flat near-feet floor canonicalizes to world-up. If a near-feet
feature normal points below a walkable face while the actor root is above that
contact, recovery orients the normal toward the actor before solving
penetration. For every near-feet contact on a walkable map face, position
recovery uses the oriented vertical support direction instead of the rounded
feature or sloped face normal, preventing a radial edge or cross-slope normal
from pushing the actor sideways off its supporting surface. The triangle
contact still determines whether support exists and how deep recovery must be.
Grounded near-feet body contacts retain their configured response; collision
contacts and their presentation remain active. Non-grounded body impacts and
weapon contacts keep their configured response. This does not create a
separate collision universe.

The important-level `collision.solve.summary` event is sampled at most once per
simulation thread per second. It includes the player position plus up to three
leading contacts (actor part, world triangle or entity, world-space point,
depenetration/surface/response normals, penetration, distance from the player
origin, and solve position correction). This keeps
collision-source diagnostics available in `events.jsonl` without enabling
per-tick trace output.

## Vehicle Arena ball-contact evidence

Car-ball contacts use the shared physical collision/contact owner. Its normal
diagnostics must make a prediction correction or contested first divergence
explainable without serializing every arena contact continuously. Through the
existing structured logger, retain bounded correction events with simulation
tick, ball and vehicle identities, contact point/normal, pre-contact car and
ball velocities, predicted and authoritative post-contact state, prediction
identity, and correction magnitude. Preserve the first divergent contact and
summarize repeated corrections; targeted human-recorded scenarios may capture
full per-tick contact detail under the scenario trace contract. See the
network authority rules in `docs/specs/networking/networking.md` and event
volume policy in `docs/specs/debug-logging/debug-logging.md`.

## Static hidden-face removal and solid union — 2026-10-25

`src/map/map-static-union.cpp` owns the static-map collision surface cleanup.
Before the world broadphase is built it runs two passes:

1. `unionStaticSolidGroups` unions validated convex closed solids through the
   existing Manifold wrapper (`MimitaImpact::booleanUnion`). This removes hidden
   internal faces and handles partial overlaps and containment. Vertices are
   welded before import and inward-wound solids are re-oriented. Non-solid,
   concave, or failed groups keep their raw triangles.
2. `removeFullyCoveredStaticTriangles` is the conservative fallback pass. It
   removes a triangle only when its entire area is covered by an opposing
   coplanar face from a different validated solid.

Rules:

- A source solid participates only when its triangle range is closed,
  consistently wound, has nonzero volume, and is convex. Boxes, wedges, and
  ramps qualify; decorative planes and concave shells remain raw collision.
- `static_solid_union` and `static_solid_union_max_solids` bound the union cost.
  If a map exceeds the solid cap, union is skipped and the face-removal pass
  still runs. `static_solid_union_max_triangles` bounds union output.
- Any size mismatch or invalid input leaves the original triangles in place and
  records `map.collision.static-solid-union` or
  `map.collision.static-face-removal` with fallback details.
- The passes run for the client GLB load, authored block rebuilds, collision LOD
  re-decimation, and the dedicated server headless world. Client and server use
  the same validation, union, and coverage rules.
- Streamed chunks are not separate collision proxies. The loaded streamed set
  is appended to the `World.collisionMesh` tail before the broadphase rebuild,
  then the same face-removal pass runs across the combined streamed surface.
  Streamed chunks therefore carry `entityId == 0` and receive the normal
  low-flush-seam and walkable response rules. The tail is rebuilt on the fixed
  pre-simulation boundary, not in the render loop, and only when the loaded set
  changes.
- The live `chunk-collision` module owns collidable-part selection, chunk
  transforms, the streamed merge mode, and the actor contact/seam policy
  (opposing-face distance, feature collapse, low flush-seam suppression). The
  host owns the static-union/face-removal execution, broadphase rebuild, and
  final contact correction. Editing the policy activates through the same
  module generation boundary; there is no second collision solver.
- The passes do not change the render mesh, weapon collision, dynamic entities,
  or actor meshes.



---

## Smooth static seams — 2026-10-25

Static collision topology is built after union/face removal, before the
broadphase. `CollisionMeshCache` stores welded edge and vertex adjacency with
the incident face normals. `src/physics/movement/physics-collision-mesh.cpp`
uses a blended normal when a rounded contact lands on an edge/vertex whose
incident faces align within `smoothSeamDot` from `config/collision.json`.
The exact depenetration normal and authored surface normal remain authoritative
for recovery and walkability.

`0.9999` smooths only exactly coplanar seams. Lower values also smooth shallow
ramp creases; this is hot-reloadable but should be tuned by human feel review.

## Actor-vs-world triangle ownership and NPC/monster containment — 2026-10-31

Status: IMPLEMENTED SLICE (2026-10-31). This supersedes the earlier “NPC
collision uses a scaled capsule” statement. NPCs and monsters already route
through the actor-triangle solver for static-world collision. Final-pose
containment now runs after AimBody/arm-ragdoll in `actor-final-pose.cpp`, tests
the final body and held-weapon collision meshes, translates only the root, and
keeps a last-clear pose plus a bounded safe-point fallback. The server respawn
fallback is wired when both the last-clear pose and the safe point fail; that
case emits `npc.pose.reset`. The same owner covers players, including a second
pass after the current weapon pose is published. Body and weapon contacts both
participate in lift/support; a weapon resting on a ledge may hold the actor up.

### Headless NPC asset boundary — 2026-11-03

A headless server NPC does not own a real avatar collision mesh. Do not build
body-part colliders from the shared player template for it. Template boxes are
not aligned by the NPC animation owner and produced phantom penetration,
100 m-scale contacts, and containment reset loops. Headless NPCs use the shared
capsule movement path plus the bounded ground clamp. Body-part final-pose
containment applies only when an actor owns real avatar collision meshes. The
headless NPC world still needs valid static support geometry; when the map
loader marks every triangle removed, `buildNpcWorldCollision()` falls back to
the complete headless triangle set rather than simulating against nothing.

### Static-world collision

- Players, NPCs, monsters, and bosses use their final body-part and held-weapon
  collision meshes against static world triangles. A single scaled capsule is
  not the static-world hitbox for an actor. Canonical parts and extra/generic
  animated parts both participate; random avatars and monsters must not fall
  back to “no collision parts” merely because their mesh node names are not
  `head`/`torso`/arms/legs.
- Render mesh and collision mesh are separate concepts. The render mesh may stay
  high-detail and animated; the collision mesh is the source of truth for world
  contacts. Collision meshes may be decimated or simplified, but simplification
  must preserve the same geometry class and must be validated against the render
  silhouette for the body region it represents.
- Optional limb capsule proxies are allowed only as a documented coarse/LOD or
  actor-pair shape. They must not silently replace the final body/weapon mesh
  for static-world containment. If a proxy is used, the debug view and the
  recorded evidence must identify it as a proxy, not as the actual hitbox.
- Triangle-vs-world cost is bounded by actor collision triangles times nearby
  world candidates, not by the whole map. The world broadphase and actor local
  BVH must remain cached and reuse scratch storage. The current narrowphase
  budgets are 64 contacts per actor part and 200,000 triangle tests; future
  implementation must define the collision-mesh budget and a safe behavior when
  a pathological model reaches it. Do not claim unlimited triangle support.

### Final-pose containment

- Animation, procedural pose, AimBody, and arm ragdoll own body-part transforms.
- Static-world collision consumes the final transforms, not the pre-animation
  movement pose.
- The actor root is the only translation state that containment may change.
  Containment must not rewrite limb transforms, animation samples, or weapon
  attachment transforms.
- After all pose writers, containment tests the final body and weapon collision
  meshes against nearby static triangles. If any part overlaps beyond the
  configured standoff, the root is translated until the final pose is clear.
- The agreed standoff is 1–2 cm, enough to prevent visible overlap without
  forcing exact touching.
- If containment cannot resolve the pose, restore the last known clear root
  position, yaw, and ground state, and zero velocity. If that pose is not valid,
  use a bounded nearby safe standing point; respawn only if no valid point
  exists.
- Recovery must not raycast downward through a solid to a lower floor, and must
  not accept a root-only point query as proof that the final pose is clear.

### Actor-pair capsule scope — separate contract

Actor-vs-actor collision keeps the capsule-pair first slice described below.
Capsules are per actor-preset profiles in `config/actor-collision.json`; the
Chainsaw Boss profile (`2.0 m` radius, `6.6 m` height) is an actor-pair
approximation, not its static-world hitbox. Full animated triangle-vs-triangle
actor-pair collision remains a later migration. Debug rendering must label the
actor-pair capsule separately from final body/weapon hitboxes.

### Actor support is not static-world contact — 2026-11-01

Actor-pair support and carry may set a supported actor's grounded state so that
stacking, standing, and carrying keep working. They must never report that
support as static-world contact.

- The actor-pair solver carries an explicit world-contact flag per actor and
  output. Only a real static-world solve may set it.
- Losing actor support does not preserve actor-derived ground. The next tick
  starts from real world contact, not the previous support.
- After any actor-pair correction, push, or support change, the owning
  player/NPC path re-runs the static-world solver in the same fixed tick. The
  merged grounded state is `worldGrounded || actorSupported`; the world-contact
  flag remains world-only.
- Final-pose containment records only real world contact as its restorable
  ground state. A last-clear pose taken while standing on another actor must not
  later restore fabricated floor support.
- A final pose that is fully inside a closed collision solid may have no
  triangle intersection at all. Containment must also test whether the root is
  inside the solid named by the nearest supporting triangle, not only whether
  the animated surface crosses a face. The map's enclosing room shell is not a
  closed block for this test.
- The shared `default` actor-pair profile uses player-like dimensions
  (0.7 m radius, 3.6 m height) and the documented push tuning. An empty or
  unknown actor preset must not inherit an oversized test capsule.

Corner contact remains owned by the shared pair solver and world solver. A
bounded multi-contact solve may distribute simultaneous contacts so a crowd
cannot bury one actor through a wall or floor; it must not create a second
collision solver or run outside the fixed tick. NPC navigation additionally
avoids dense corners through its existing approach-sector and wall-avoidance
policy; this is movement knowledge, not a collision exception.

### Debug rendering

The existing `drawCapsuleWire()` and `drawCapsuleApprox()` are separate,
incomplete visualizations:

- `drawCapsuleWire()` draws the axis, two end rings, and connecting lines but
  not the hemispherical caps;
- `drawCapsuleApprox()` is an even coarser line approximation.

They must be consolidated into one accurate capsule renderer that draws the
capsule body and both hemispherical caps. The actor-hitbox debug category must
also render final body-part triangles and held-weapon hitboxes, with labels
that distinguish world hitboxes, weapon hitboxes, and actor-pair capsules.

## Safe spawn placement — 2026-10-25

`resolveSafeStandingSpawn` in `src/game/spawn-utils.cpp` rejects inside-solid
points, ground-snaps with a downward ray, checks headroom, and validates capsule
clearance. Server spawn selection uses the same inside/capsule/ceiling checks and
searches lifts plus horizontal rings. An authored spawn point that fails
validation is not used raw; the server derives a standing position or refuses
the spawn. This prevents spawning inside ramps or walls and falling through the
map at spawn.
# Reusable spatial queries and mode collision policies

Gameplay features repeatedly need to ask whether an actor, object, or point is
inside a region. Reuse a small shared query vocabulary rather than adding a
separate overlap helper for every checkpoint, trick hoop, disaster, spawn
volume, editor selection, or interaction.

The initial authored query shapes are:

- axis-aligned or oriented box;
- sphere;
- vertical or oriented capsule.

Shared operations should cover point containment, shape overlap, raycast, and
swept movement where the owning system needs them. A gameplay owner supplies
the query shape and filter; the collision/spatial owner supplies candidate
gathering and the geometric predicate. Existing paths must be inventoried and
reused before adding a new query or shape representation.

All gameplay collision, damage, and physics remain on the fixed 60-Hz tick.
Hot queries must preserve cached broadphase gathering and reuse scratch
storage; do not allocate a fresh candidate vector per query.

Gamemodes may select a shared actor-contact policy for close-space movement.
The desired soft mode lets an actor slide along small edges and fit through a
gap when the actor's configured squeeze allowance permits it. It must still
block when the opening is too small, preserve world containment, and avoid
teleporting or tunneling. A mode policy changes tolerances and response through
the shared collision owner; it does not create a second collision solver.
Exact fit limits and geometry are a per-mode tuning decision to be validated
in the mode's authored spaces.

Candidate use cases include checkpoint and trick-hoop triggers, disaster and
monster spawn regions, payload stop zones, editor picking, and map boundaries.
This list is a reuse guide, not proof that one existing implementation already
covers every shape or operation.

## Hot solver migration boundary (2026-11-08 inventory)

`chunk-collision` currently hot-builds generated box triangles, selects actor
contact/surface policy, and solves the bounded shared depenetration correction
from host-owned contact and scratch arrays. The host validates finite bounded
results and retains the old correction fallback for missing/invalid modules.
The remaining algorithms in
`src/physics/movement/actor-triangle-solver.cpp` (actor versus static world),
`src/physics/physical-entity.cpp` (dynamic object/world and entity pairs),
actor-pair resolution, and weapon/projectile contact owners are still linked
into the EXE. A policy callback is not a hot solver.

2026-11-08 lane source slice: actor-versus-static-world now has a bounded hot
snapshot/result path (`EVENT_COLLISION_ACTOR_WORLD_SOLVE`). The host gathers the
contacts and source triangle IDs; the module returns correction, weighted
normal, max penetration, grounded/blocked flags, and generation. The host keeps
candidate gathering, validation, cached broadphase storage, and a fallback to
the shared solver. This is source-only; the reported FunWorld3 cylinder still
needs live provenance and human review. Dynamic-object, actor-pair, and
weapon/projectile solvers remain host code for later passes.

Each remaining owner needs a bounded plain-data contact snapshot and result
interface. The host must retain fixed-tick scheduling, geometry and broadphase
lifetime, candidate/query buffers, and application of validated results. The
module owns contact selection/correction/response math. Candidate bounds,
triangle/solid provenance, cached broadphase use, rollback, and performance
must be checked in the live scenario for that owner before deleting the host
algorithm. The reported FunWorld3 cylinder embedding has no identified source
triangle or object yet; do not tune contact math from the stuck count alone.


## Collision owner attribution (2026-12-23, issue-e922aa742fc6 / issue-dc2a22c7ef0a)

Every static collision triangle resolved by actor-world queries must carry or
resolve to one stable owner kind/id and source provenance through mesh build,
static union, covered-face removal, streaming rebuilds and destructive map-node
updates. Deleted or collision-disabled GLB nodes, including open geometry with
no closed-solid id, are excluded consistently on client and headless/server
paths; intentional collision-only geometry remains collidable. Contact events
report point, normal, 0-based triangle index, solid id, owner kind/id, source
asset/node and generation without per-query allocations. See
`docs/specs/entity-editor/entity-editor.md` `R-COLLISION-OWNER-01`.
