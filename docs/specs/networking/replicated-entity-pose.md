# Replicated entity pose contract

- Status: **TARGET CONTRACT** — agreed 2026-12-06. `R-ENTITY-POSE-01` and
  `R-ENTITY-POSE-07` are implemented and proven on generation 1071
  (`entity.pose.presented` separation 0; `entity.kinematic.advance` single). The
  remaining rules still carry `Pending: issue-2debbc25f833` until their events or
  config land.
- Owner: networking presentation (client pose sampling) with physics/movement
  (contact) and gamemode owners (cart/objective contact).
- Companions: [networking](networking.md),
  [moving-physical-objects](../moving-physical-objects/moving-physical-objects.md),
  [movement](../movement/movement.md),
  [payload](../gamemodes/payload.md),
  [graphics-presentation](../graphics/graphics-presentation.md),
  [presentation-authority-boundary](presentation-authority-boundary.md),
  [network-event-contract](network-event-contract.md).
- Does **not** own: snapshot/packet layout (`networking.md`), damage formulas and
  contact authority (`contact-authority.md`), server tick scheduling
  (`server-tick-budget.md`), animation authoring, art, or authored map sizes.
  Authored values such as `payload.cart_size` are data, not defects; the
  mimita-pipes `10 x 9 x 9` cart is intentional (decision log, 2026-12-06).

## Purpose

One replicated entity must expose **one sampled pose** to every consumer:
renderer, outline, actor-vs-entity contact, support/carry, and HUD markers. The
client renders that pose slightly behind the newest authoritative pose so motion
is continuous; local contact uses the same presented pose, so a player collides
with what they see. Gameplay-important contacts may use bounded lag
compensation. Exactly one owner resolves actor-vs-entity contact, and a
kinematic body advances exactly once per tick.

This exists because the Payload cart was drawn at one pose, blocked actors at a
second pose (the newest received pose), and was pushed by a third server rule
(nearest-axis snap). The same class already happened for actor outlines
(2026-11-27: "an actor outline must use the same render pose as the body"). The
rule is generalized here to contact, carry, and all replicated entities.

## Scope

In scope: actor bodies and animation, physical entities (carts, crates, props,
destructibles), vehicle chassis mirrors, arena/projectile balls, and any future
replicated body. Client and server sampling and correction are both in scope.

Out of scope: purely local effects and particles, HUD-only animation, hitscan
hit registration (owned by `visible-hit-volumes.md` / contact authority),
snapshot wire layout, and the mechanism used to move a gamemode objective.

## Evidence contract

### Good events

| Event | When | Required fields | Proves |
|---|---|---|---|
| `entity.pose.presented` | 1 Hz aggregate per entity kind | `entity_id`, `kind`, `server_tick`, `sample_age_ms`, `window_ms`, `extrapolated_ms`, `separation_m`, `contact_pose_source` | sampled pose is behind, bounded, and shared by render and contact |
| `entity.pose.contact` | 1 Hz while the cart resolver moves actors | `entity_id`, `actor_contacts`, `max_separation_m`, `surface_velocity_mps`, `pose_source` | contact uses the authoritative cart pose and resolves strict penetration |
| `payload.cart.blocked` | bounded event on an on-foot player contact | `actor_id`, `entity_id`, `contact_kind` (`overlap`/`sweep`/`support`), `start_local_m`, `end_local_m`, `resolved_local_m`, `clearance_m`, `pose_source=authoritative` | the authoritative server blocked or supported this player against the cart |
| `entity.pose.carry` | change edge when support begins, ends, or drifts | `actor_id`, `entity_id`, `local_offset_m`, `surface_velocity_mps` | support carries with the sampled pose and its velocity |
| `entity.contact.owner` | 1 Hz | `owner`, `arcade`, `multi_owner` | exactly one contact owner is active for the mode |
| `entity.kinematic.advance` | 1 Hz aggregate | `entity_id`, `advances`, `rule_distance_m`, `actual_distance_m` | a kinematic body advanced once and matches its rule |
| `entity.pose.lagcomp` | change edge / 1 Hz | `entity_id`, `actor_id`, `rewind_ms`, `applied`, `outcome` | important contacts are rewound only inside the bound |

### Bad events

| Event | When | Means |
|---|---|---|
| `entity.pose.mismatch` | a sample's render/contact separation exceeds `entity_pose.max_separation_m` | the player collides with a pose they do not see |
| `entity.pose.snap` | a presented pose moves more than `entity_pose.max_correction_per_tick_m` in one tick outside a named hard-reset path | visible snap |
| `entity.pose.stale` | pose age exceeds `entity_pose.max_sample_age_ms` without a hold/loss notice | the stream stalled |
| `entity.contact.multi_owner` | two owners resolve the same actor/entity pair in one tick | duplicate contact authority |
| `entity.kinematic.double_advance` | a server-owned kinematic body advances more than once per rule tick | double integration |
| `payload.cart.tunnel` | the player's tick segment crosses the expanded cart volume without a block response | the server accepted a player position through the cart |

### Accuracy indicators

- `entity.pose.mismatch = 0`; separation <= 0.01 m in at least 99% of samples
  and 0 violations in an acceptance run.
- Per-frame render delta is uniform within 10% while an entity moves at constant
  speed (no 20 ms/30 Hz pulse).
- Contact correction per tick <= 0.02 m outside named hard-reset paths.
- Exactly one contact owner; `legacy_enabled=false` in every shipped profile.
- Kinematic advance count is exactly 1 per rule tick; rule distance and actual
  distance differ by <= 0.01 m.

## Current state (facts, 2026-12-06)

- The cart moves continuously along the route: `payload-runtime.cpp:455` /
  `:465` (`distanceTravelled += speed * kTickSeconds`); transforms are rebuilt at
  `:215-239`. The server sets the kinematic body each tick at
  `server-gamemode.cpp:4605-4609`.
- Physical-entity state broadcasts at 30 Hz
  (`physical-entity-replication.cpp:196-202`).
- The client interpolation window is derived from the **previous window**, not
  the packet interval, so it stays at the 20 ms clamp while poses arrive every
  33.3 ms (`multiplayer-physical-entities.cpp:524-528`). Rendering mixes
  `previousTransform`/`transform` (`physical-entity.cpp:2000-2038`). A late
  packet extrapolates up to 250 ms, then snaps on the next pose.
- The primary actor-vs-entity contact path bakes `entity.transform` (the newest
  received pose): `cachedEntitySurface` `physical-entity.cpp:3067-3116`,
  `collectActorEntityContacts` `:3139-3178`, `entityWorldAABB` `:2252-2285`.
- The two actor contact owners are **mode-exclusive**, not simultaneous:
  - Arcade modes (`features.arcade_collision=true`, Payload) skip the actor
    triangle solver (`physics-collision-glb-main.cpp:233`) and run the legacy
    capsule GLB sweep; its physical-box pass
    (`physics-collision-glb-sweep-slide.cpp:267-292`) is the only arcade entity
    contact and uses the **render** pose.
  - Non-arcade modes run `runActorTriangleCollisionStep` and skip that box pass;
    the triangle contact bakes `entity.transform`
    (`physical-entity.cpp:3067-3116`, `:3139-3178`, `:2252-2285`), so it differs
    from the drawn interpolated pose.
- The server cart resolver pushes actors out along the nearest local X/Y axis
  (`payload-runtime.cpp:278-360`) with an inclusive boundary test, so an actor
  exactly on the surface has that axis velocity zeroed every tick (observed
  pinning). It flags `NET_STATE_ACTOR_COLLISION`
  (`server-gamemode.cpp:4618-4645`, `server-players.cpp:2222-2224`) and the
  client eases 120 ms (`multiplayer-reconcile.cpp:238-300`).
- `moveKinematic` does not update `previousTransform`
  (`physical-entity.cpp:1235-1253`) although its header contract says it does
  (`physical-entity.h:217-221`).
- Remote actor poses already use delayed linear interpolation with a configurable
  `linear_delay_ticks` (`multiplayer-interpolation.cpp`,
  `updateRenderedReplica`); physical entities do not reuse it.
- Live evidence: run `20261206_170635` generation 1065, `payload.cart-trace`,
  cart entity 1, `cart_size=[10,9,9]` (intentional), two NPCs pinned exactly on
  the cart side plane (`|x|=5.65=half.x+radius`, `|y|=5.15=half.y+radius`) with
  ~zero velocity and airborne.
- Report and reproduction: `issue-2debbc25f833`.

## Existing owners / reuse map

| Behavior | Existing owner |
|---|---|
| Kinematic body identity, movement, collision triangles | `src/physics/physical-entity.cpp` `PhysicalEntitySystem::moveKinematic`, `advanceKinematics`, `cachedEntitySurface`, `collectActorEntityContacts`, `entityWorldAABB` |
| Current render sampling | `physical-entity.cpp` `physicalEntityRenderTransform`; `physical-entity.h` `renderPoseTimed` fields |
| Client mirror apply | `src/network/multiplayer-physical-entities.cpp` `mpProcessPhysicalEntityStatePacket` |
| Replicated pose broadcast | `src/network/physical-entity-replication.cpp` |
| Existing delayed interpolation (reuse) | `src/network/multiplayer-interpolation.cpp` `updateRenderedReplica`, `pushInterpolationTarget`, adaptive delay |
| Actor contact (intended owner) | `src/physics/movement/actor-triangle-solver.cpp` `runActorTriangleCollisionStep`, `solveActorTriangleCollision` |
| Legacy contact (gated, to delete) | `src/physics/movement/physics-collision-glb-sweep-slide.cpp` `doGLBSweepSlide` physical-box pass; `physics-collision-glb-main.cpp` call site |
| Cart push/support | `src/gamemode/payload-runtime.cpp` `payloadResolveActorAgainstCart` (to be replaced by the shared contact owner) |
| Client correction | `src/network/multiplayer-reconcile.cpp` |
| Cart rules/pose | `src/gamemode/payload-runtime.cpp` `payloadRuntimeUpdateTransforms` |
| Authored cart size | `config/maps/*.json` `payload.cart_size` (data) |

## Terms

- **Pose sample**: one authoritative `(server_tick, transform, velocity,
  angular_velocity)` for a replicated entity.
- **Presented pose**: the single sampled, time-shifted pose that render,
  outline, contact, carry, and markers consume.
- **Presented time**: `estimated_server_time - buffer_delay`; the time the client
  is showing.
- **Pose age**: `now - newest sample receive time`.
- **Buffer delay**: how far presented time trails the newest sample.
- **Contact owner**: the one system allowed to resolve actor-vs-entity contacts.
- **Important contact**: a contact that changes gameplay state (damage, death,
  knockback, objective progress, cart push).
- **Hard-reset path**: spawn, respawn, teleport, reconnect, or a named
  catastrophic divergence; the only paths allowed to move an actor instantly.

## Rules

### R-ENTITY-POSE-01 - One presented pose per entity

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | replicated entities | networking presentation; `src/physics/physical-entity.cpp`, `src/network/multiplayer-physical-entities.cpp` | - | 2026-12-06 |

Every consumer of a replicated entity (renderer, outline, actor contact,
support/carry, HUD marker) MUST use one presented pose per frame. A second
transform for collision, or a contact that uses the newest pose while the body is
drawn behind it, is a defect. This generalizes the 2026-11-27 actor outline-pose
rule to contact, carry, and all replicated entities.

Numbers: `proposed: entity_pose.max_separation_m` = 0.01
(`config/networkingconfig.json`).

Good events: `entity.pose.presented` with `separation_m <= 0.01`.
Bad events: `entity.pose.mismatch`.
Falsifier: a sampled frame draws a moving entity and resolves contact against it
with a separation greater than `max_separation_m`.

### R-ENTITY-POSE-02 - Render behind the newest pose

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | replicated entities | networking presentation; `src/network/multiplayer-interpolation.cpp`, `src/network/multiplayer-physical-entities.cpp` | - | 2026-12-06 |

The presenter MUST interpolate between the two samples bracketing presented
time. Present time trails the newest sample by the configured delay; the newest
pose MUST NOT be rendered directly and extrapolation MUST be bounded. The
interpolation window MUST be the measured inter-packet interval, never the
previous window.

Numbers: `proposed: entity_pose.interpolation_delay_ms` = 66,
`proposed: entity_pose.min_window_ms` = 20,
`proposed: entity_pose.max_window_ms` = 100,
`proposed: entity_pose.max_extrapolation_ms` = 50,
`proposed: entity_pose.max_sample_age_ms` = 150
(`config/networkingconfig.json`).

Good events: `entity.pose.presented` with `window_ms` matching the measured
interval and `extrapolated_ms <= 50`.
Bad events: `entity.pose.stale`; `entity.pose.snap`.
Falsifier: an entity moving at constant speed renders with a non-uniform
per-frame delta, or a sample extrapolates longer than the bound.

Pending: issue-2debbc25f833

### R-ENTITY-POSE-03 - Contact and carry consume the presented pose

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | actor-vs-entity contact | physics/movement; `src/physics/movement/actor-triangle-solver.cpp`, `src/gamemode/payload-runtime.cpp` | - | 2026-12-06 |

Client-side actor-vs-entity contact MUST resolve against the presented pose. The
server resolves against its authoritative pose at its own tick; it MUST NOT use a
client-rendered pose as authority. Support/carry MUST use the same presented pose
and its sampled surface velocity, not the raw last-packet velocity, and MUST keep
a stable local offset while the entity moves.

Numbers: `proposed: entity_pose.max_separation_m` = 0.01,
`proposed: entity_pose.carry_offset_drift_m` = 0.02
(`config/networkingconfig.json`).

Good events: `entity.pose.contact` with `pose_source=presented`;
`entity.pose.carry` with `local_offset_m` within the drift bound.
Bad events: `entity.pose.contact` with `pose_source=newest`; `entity.pose.mismatch`;
carry drift beyond the bound or repeated re-seating.
Falsifier: an actor standing on a moving entity for 2 s without input drifts more
than `carry_offset_drift_m` in entity-local space, or is repeatedly re-seated.

Pending: issue-2debbc25f833

### R-ENTITY-POSE-04 - One contact owner per actor/entity pair

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | actor-vs-entity contact | physics/movement; `src/physics/movement/physics-collision-glb-main.cpp` | - | 2026-12-09 |

Exactly one owner resolves actor-vs-entity contact per actor/entity pair per
mode. Arcade uses the capsule GLB sweep (world + box entities); non-arcade uses
the actor triangle solver (world + entities). The two owners are mode-exclusive:
a mode that runs both for the same pair, or a second resolver that moves the
same pair after the owner, is a defect. The cart objective resolver may carry and
push only with a strict penetration test and a directional velocity response; it
is tracked for retirement once arcade entity contact moves to the shared owner
(`issue-4e090115e654`).

For Payload players, the server's authoritative cart owner MUST also test the
player movement segment from the prior 60 Hz position to the candidate position.
Endpoint overlap alone is insufficient: when a segment enters the cart's
expanded collision volume, resolve the player to the first contact surface and
remove only velocity into that surface. Never accept a complete cross-through.
Client prediction and server authority both block against the cart using their
permitted pose source. This is one contact behavior with two authority stages,
not two simultaneous solvers: the client sweep owns prediction; the Payload
resolver owns authoritative acceptance.

Numbers: `proposed: entity_pose.contact_owners` = 1
(`config/networkingconfig.json`).

Good events: `entity.contact.owner` with `owner=arcade_capsule|triangle_solver`,
`arcade` matching the mode, and `multi_owner=false`; Payload player contact also
records `payload.cart.blocked` with the player, cart, authoritative pose, contact
kind, and nonnegative clearance after resolution.
Bad events: `entity.contact.multi_owner`; `payload.cart.tunnel`.
Falsifier: a 60 Hz player segment enters and exits the expanded cart volume while
the server accepts the endpoint beyond the cart, or one tick shows two contact
resolutions for the same actor/entity pair.

Pending: issue-2debbc25f833; issue-87d8c9c7ffb1

### R-ENTITY-POSE-05 - Corrections converge without snapping

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | client correction | networking presentation; `src/network/multiplayer-reconcile.cpp` | - | 2026-12-06 |

Contact and pose corrections MUST ease. A single-tick move larger than the bound
is allowed only on a named hard-reset path. Continuous contact MUST NOT be
escalated to a hard apply, and the server MUST NOT flag every touched tick as a
position correction.

Numbers: `proposed: entity_pose.max_correction_per_tick_m` = 0.02
(`config/networkingconfig.json`).

Good events: `entity.pose.presented` with the applied correction field within the
bound; correction count per second within the documented rate.
Bad events: `entity.pose.snap`.
Falsifier: a contact correction moves an actor more than the bound in one tick
without a named reset.

Pending: issue-2debbc25f833

### R-ENTITY-POSE-06 - Important contacts use bounded lag compensation

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | important contacts | networking + contact authority; `src/physics/`, `src/network/` | - | 2026-12-06 |

For an important contact, the server MAY evaluate the entity pose at the
client's presented time instead of the server tick time. The rewind MUST be
bounded, MUST be recorded, and MUST NOT move presentation or change
non-important contacts. Which contacts qualify is an open decision; the default
set is damage, death, knockback, objective progress, and cart push.

Numbers: `proposed: entity_pose.important_contact_rewind_ms` = 66,
`proposed: entity_pose.max_rewind_ms` = 100 (`config/networkingconfig.json`).

Good events: `entity.pose.lagcomp` with `applied=true` and
`rewind_ms <= max_rewind_ms`; the authoritative outcome matches the presented
state.
Bad events: `entity.pose.lagcomp` with an oversized rewind or `outcome=mismatch`.
Falsifier: an important contact resolves against a pose older than the bound, or
the rewind changes a non-important contact.

Pending: issue-2debbc25f833

### R-ENTITY-POSE-07 - Kinematic bodies advance exactly once

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | kinematic bodies | physics; `src/physics/physical-entity.cpp` | - | 2026-12-06 |

A body moved by an owner rule (`moveKinematic`) MUST set `previousTransform` to
the pre-move pose, and a server-owned kinematic body MUST NOT be integrated a
second time by the client-style engine tick.

Numbers: `proposed: entity_pose.kinematic_advances_per_tick` = 1
(`config/networkingconfig.json`).

Good events: `entity.kinematic.advance` with `advances=1` and actual distance
matching the rule distance within 0.01 m.
Bad events: `entity.kinematic.double_advance`.
Falsifier: a host run shows a rule-moved kinematic body advancing twice per rule
tick.

## Design

### Pose sampling

Keep a small tick-keyed pose buffer per replicated entity (three or four samples
is enough at 30 Hz state and <=150 ms age). `presented_time = estimated server
time - buffer_delay`; find the two bracketing samples and interpolate position
linearly and orientation with slerp. If presented time is ahead of the newest
sample, extrapolate at most the bound; if behind the oldest, hold and emit
`entity.pose.stale`. The buffer is fixed capacity and allocation-free per frame.

Reuse the existing actor interpolation semantics
(`multiplayer-interpolation.cpp`: delayed linear bracketing, adaptive delay,
loss handling) instead of a per-entity timer. Physical entities, vehicle
chassis mirrors, balls, and carts share it.

### One presented pose

Expose one function (for example `entityPresentedTransform(entity, nowMs)`) and
make `drawPropModel`, `drawTexturedPhysicalBox`, outline code,
`collectActorEntityContacts`, carry/support, and HUD markers call it. Remove the
`renderPoseTimed` start/end fields once the buffer replaces them; do not keep two
samplers.

### Contact

Client contact uses the presented pose in whichever owner the mode selects (the
arcade capsule sweep or the non-arcade triangle solver). The server uses its
authoritative pose. The two owners are mode-exclusive; a mode must not run both
for the same pair. `payloadResolveActorAgainstCart` remains the objective
carry/push, but resolves only strict penetration, keeps away/tangential velocity,
and is retired once arcade entity contact moves to the shared owner.

### Lag compensation

For an important contact only, the server resolves against the entity pose at the
client's presented time, rewound no further than the bound, on a bounded history
ring. Record `rewind_ms` and the outcome. Never apply the rewind to a
non-important contact and never move the presentation to the rewound pose.

### Ordering and authority

1. Server tick moves the authoritative entity (gamemode rule -> `moveKinematic`).
2. Server resolves authoritative contacts and important contacts (lag-comp
   rewind bounded).
3. Server broadcasts state at 30 Hz; the client buffers and presents behind.
4. Client resolves prediction contact against the presented pose.
5. Client correction eases; it never teleports outside a named reset path.
6. The presented pose is presentation-only and never feeds authoritative state.

## Failure modes

- No sample yet: hold the spawn pose; emit `entity.pose.stale` once per episode.
- Packet loss: the delay buffer hides up to the configured delay; beyond it,
  extrapolate at most the bound, then hold and mark stale.
- Large divergence: hard reset only on a named path, logged with the reason.
- Both contact owners enabled: `entity.contact.multi_owner` and fail the run.
- Host double advance: `entity.kinematic.double_advance`; the server path must
  own rule-moved bodies once.
- Late join: buffer starts empty; first presented pose is the spawn/first
  authoritative pose, not an interpolation from zero.
- Entity removal: drop the buffer and any support/carry reference in the same
  tick.

## Performance budgets and measurement

- Presented-pose sampling is one call per consumer per frame, allocation-free;
  target <= 0.1 ms/frame at 32 active entities on the client (proposed; measure
  with the existing `Perf` scope, not a new harness).
- Server keeps only the bounded lag-comp history (<= max rewind / tick length
  samples) and no per-frame presentation work.
- Contact remains on the existing 60 Hz tick; no per-query allocations in the
  hot path.
- Measurement: `entity.pose.presented` aggregate plus the existing frame
  breakdown; before/after numbers recorded in the issue.

## Acceptance

1. Spec-lint passes; rule events exist or are listed under `Pending` with the
   issue id.
2. A pinned payload run on mimita-pipes (intentional 10x9x9 cart) and payload1
   (3x3x2) records the good events and no bad event while a player walks into,
   alongside, and on top of the moving cart.
3. The same run proves render/contact separation <= 0.01 m, per-frame delta
   uniform within 10%, carry drift <= 0.02 m, and one contact owner.
4. A crate and a vehicle chassis re-run the same checks; no regression in
   `collision.*` events.
5. Human visual acceptance: the reporter confirms no stuck-in-cart, no snapping,
   no jitter.

## History

- 2026-12-06: `issue-2debbc25f833` filed from the user report; the cart was drawn
  at the interpolated pose, blocked at the newest pose, and pushed by a third
  server rule.
- 2026-11-27: actor outlines were drawn one interpolation fraction behind the
  body; fixed by making the outline use the body render pose. Same class, narrower
  scope.
- Deferred follow-ups: `issue-0767dde510b1` (moving-object interpolation),
  `issue-cc2bab947abc` (carry modes), `issue-87d8c9c7ffb1` (arcade cart contact),
  `issue-4e090115e654` (legacy contact pass deletion).
- Regression record:
  `docs/regressions/networking/entity-pose-contract-drift-REG-2026-12-06.md`.

## Open decisions

None. The resolutions are recorded in the Decision log:

- Buffer delay starts fixed at two state intervals (66 ms); the adaptive actor
  delay is reused only after the fixed delay passes the separation and
  smoothness checks.
- The important-contact set is damage, death, knockback, objective progress, and
  cart push; extending it is a spec change.
- Continuous contact is never escalated to a hard correction; only the named
  hard-reset paths may move an actor instantly.
- The legacy pass is deleted after the gated proof on cart, crate, ball, and
  vehicle (`issue-4e090115e654`); its scope is the arcade-only entity pass, since
  arcade has no alternative owner today.

## Review checklist

- Companions above, especially `networking.md` (snapshot/interpolation),
  `moving-physical-objects.md` (entity ownership), `movement.md` (actor
  collision), `payload.md` (cart rules), `graphics-presentation.md` (outline
  pose).
- Code: `physical-entity.cpp` (`moveKinematic`, `physicalEntityRenderTransform`,
  `cachedEntitySurface`, `collectActorEntityContacts`, `entityWorldAABB`),
  `multiplayer-physical-entities.cpp`, `physical-entity-replication.cpp`,
  `multiplayer-interpolation.cpp`, `actor-triangle-solver.cpp`,
  `physics-collision-glb-sweep-slide.cpp`, `payload-runtime.cpp`,
  `server-gamemode.cpp`, `multiplayer-reconcile.cpp`.
- Confirm authored cart sizes are treated as data, not defects.

## Migration phases

1. **Spec and events (this phase).** Rules, evidence contract, docs, regression
   record. No behavior change, no config keys, no build.
2. **Presented pose.** Pose buffer + one presented-pose function for the cart,
   ball, vehicle chassis, and mirrored bodies; prove smoothness and separation.
3. **One contact owner per mode.** The non-arcade triangle solver consumes the
   presented pose; the arcade capsule sweep already does. Make the cart resolver
   strict (penetration epsilon, directional velocity) and prove cart, crate,
   ball, vehicle. Retire the arcade entity pass only after the shared owner
   covers it (`issue-4e090115e654`).
4. **Kinematic single advance.** `previousTransform` contract and host
   double-advance fix.
5. **Cleanup.** Delete the gated legacy pass and the ad-hoc render window fields;
   update `payload.md`; close the issue and append the postmortem.

## Decision log

- **2026-12-06 — render behind, collide with what you see.** User decision
  (context `ctx-e3bd27b6fe74`, `issue-2debbc25f833`): the client renders a small
  buffer behind the newest pose and local contact uses that same presented pose;
  bounded lag compensation is used only for important contacts. Rationale: a
  strict collision against an invisible future pose is worse than a few
  centimetres of presentation delay. Agreed by: user + `payload-entity-pose-spec`.
- **2026-12-06 — authored cart sizes are intentional.** mimita-pipes
  `10 x 9 x 9` is deliberate; payload1/payload2 `3 x 3 x 2` and funworld3
  `5 x 5.5 x 5` stay authored. The contract is size-independent. Agreed by: user
  (same context).
- **2026-12-06 — gate the legacy sweep, then delete.** User decision (same
  context): do not delete the legacy actor sweep before the shared owner is
  proven; file a tech-debt issue with the deletion benefit and delete after the
  shared owner passes cart/crate/vehicle. Filed as `issue-4e090115e654`. The gate
  is the mode split (arcade capsule sweep vs non-arcade triangle solver), not a
  config flag that could disable the only arcade entity owner. Agreed by: user +
  `payload-entity-pose-spec` (scope corrected by `payload-pose-fix`).
- **2026-12-06 — canonical term `presentation pose`.** One sampled pose per
  entity consumed by render and contact; "render pose" and "contact pose" are not
  separate concepts. Proposed by `payload-entity-pose-spec` for
  `docs/architecture/naming/canonical-names.md`.
- **2026-12-06 — buffer delay starts fixed.** Fixed at two state intervals
  (66 ms) for phase 2; the adaptive actor delay is reused only after the fixed
  delay passes the separation and smoothness checks. Engineering decision under
  the user's render-behind direction; rationale: one variable at a time, and the
  fixed delay is already enough to hide the 30 Hz step.
- **2026-12-06 — important-contact set.** Damage, death, knockback, objective
  progress, and cart push. Extending the set is a spec change. Engineering
  decision under the user's "lag compensation for important contacts".
- **2026-12-06 — no hard escalation for continuous contact.** Continuous contact
  always eases; only the named hard-reset paths may move an actor instantly.
  Engineering decision; rationale: the cart report showed the hard apply/flag
  path fighting the local prediction.
- **2026-12-06 — contact owners are mode-exclusive (correction).** Reading
  `physics-collision-glb-main.cpp:233` and
  `physics-collision-glb-sweep-slide.cpp:267` shows the actor triangle solver and
  the legacy entity box pass never run together: arcade uses the capsule sweep,
  non-arcade uses the triangle solver. The cart defect in payload/arcade is the
  server resolver's inclusive boundary/axis zeroing plus the 20 ms interpolation
  pulse, not a simultaneous second sweep. The gate is the mode split; the
  deletion target in `issue-4e090115e654` is corrected to the arcade-only entity
  pass. Evidence: code read + regression record.
- **2026-12-09 — authoritative Payload contact covers the full tick.** Decision:
  check the previous-to-current player segment, not only endpoint overlap, and
  emit bounded evidence naming the player and cart when contact blocks or
  supports them. Rationale: the 2026-11-21 report was repeated on 2026-12-09;
  client-only sweeps and event-presence proof did not guarantee that the server
  accepted a blocked position. The prior task owner expired and fourteen reviews
  repeated the proof gap without activating implementation. Evidence/context:
  `issue-87d8c9c7ffb1`, repeat report linked 2026-12-09. Agreed by: user intent;
  implementation pending pinned runtime proof.

### R-ENTITY-POSE-08 — server-tick pose and ownership presentation (2026-12-31)

Character animation pose samples are replicated with their actual server tick,
ownership revision and owned-channel mask. Ownership is delivered independently
of a particular pose tick so a client can suppress legacy animation before the
first pose arrives; local and remote actors obey the same ownership gate.
Canonical six-limb mode-5 rotation-only packets satisfy this rule only when the
claim's owned channels are rotations of those six nodes. Any translation, scale
or additional-node ownership requires a packet that carries those channels, or
the claim is rejected rather than silently dropping them.

Client presentation samples the pose from the same server-tick timeline used by
the actor root through the existing interpolation clock and delay; it does not
use packet arrival intervals as pose time. Rotation is interpolated as
quaternions. A late/missing sample holds or interpolates within the existing
bounded delay and never releases ownership to legacy animation. Reload and
ownership release retain the last final pose until the replacement or explicit
fallback boundary, so presentation cannot jump to rest/neutral. Evidence is a
server-tick pose/root pair plus client ownership/pose samples; a receive-time or
revision-stamped pose is a defect. Context `ctx-bc540cac257d`.

**Extended Luau rig pose (2027-01-01, issues `issue-e449b56a4e8b`,
`issue-95ed539d592d`).** Mode-5 local rig poses support up to 16 authored parts
(`kMaxLuauRigParts=16`, matching the existing server body-part sample cap). For
a rig of at most six parts the emitted wire packet is unchanged (one chunk,
`PacketHeader::reserved=0`, `count<=6`). For a larger rig the server emits
`RagdollStatePacket` chunks for the same actor/source tick with
`PacketHeader::reserved` as the zero-based six-slot chunk index (0, 1, 2),
`count` as the total part count, and each chunk's slots carrying local
translation (`position`), local rotation quaternion (`orientation`) and local
scale (`hitCenter`) in the rig's shared node order. The client assembles all
chunks for a tick before pushing one `LuauRigPose` into its two-sample buffer
and samples it on the same interpolation render tick as the actor root. A rig
with more than 16 parts is rejected atomically at claim; partial-chunk loss
holds the previous completed pose without dropping ownership. Good events:
`anim.primitive.pose.applied` (first six), `anim.primitive.rig.pose.applied`
(extended rig sample), `luau.pose.received` with total `limb_count` and
`wire_count`. Bad events: out-of-order chunk applied as a complete pose, a
slot applied to a different named part than the claimed rig order, or an
extended claim accepted above 16 parts.

#### Decision log — extended Luau rig wire
- Decision (2027-01-01): extend mode-5 replication by chunking the existing
  `RagdollStatePacket` through its previously-zero `PacketHeader::reserved`
  byte and total-part `count`, with client assembly/interpolation owned by
  `src/entities/luau-rig-replication.*`.
- Rationale: preserves byte-identical six-part packets and existing scripts;
  supports up to 16 authored parts through the existing unreliable pose path
  and server-tick clock.
- Rejected alternatives: (a) growing `RagdollStatePacket` limbs to 16 slots —
  changes `packet-combat.h`/protocol version and rebuilds ~166 sources for
  unused modes; (b) a new packet type — same schema fanout; (c) streaming poses
  over reliable chunked `LuauSnapshotPacket` — reliable retries are wrong for
  high-frequency pose presentation; (d) keeping the six-part cap — violates
  the playable actor requirement.
- Falsifiable check: an 8-part authored primitive actor claims, animates and
  replicates all 8 named parts with matching client/server poses while the
  existing 6-part character still binds and replicates unchanged.
