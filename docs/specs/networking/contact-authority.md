# Contact and Damage Authority

Time created: `2026-10-29T17:13:46Z`

Status: TARGET CONTRACT

## Purpose

Define one authoritative contact and damage model for every weapon in MiMITA.

This specification exists so future work does not add another hitscan path,
another projectile damage formula, another melee special case, or another
direct health writer. The code must match this document. If the code cannot
express this contract, update the specification first and explain why.

## Scope boundary

This document governs **actor-victim** contact and damage. World-geometry
destruction is a separate target contract owned by
`docs/specs/destructible-world/destructible-world.md` section 71. A source may
feed both owners from the same physical inputs, but it must not create a second
world-destruction path or a second actor-damage path.

## Core rule

Every damaging interaction follows the same pipeline:

```text
geometry query
    -> ContactCandidate
    -> shared validation
    -> shared damage/knockback resolution
    -> applyActorDamage
    -> shared event publication
```

Weapon-specific code owns **how contact is found**. It does not own final health,
death, team policy, rewind policy, or duplicate policy.

## Canonical types

```cpp
enum class ContactKind : uint8_t {
    Hitscan,
    Projectile,
    Melee,
    Explosion,
    Deathball,
    WeaponClash
};

struct ContactCandidate {
    ContactKind kind;
    uint32_t attackerId;
    ServerActorKind attackerKind;
    uint32_t victimId;
    ServerActorKind victimKind;
    uint32_t victimGeneration;
    uint32_t contactTick;
    uint32_t contactId;
    glm::vec3 point;
    glm::vec3 normal;
    glm::vec3 direction;
    float speed;
    float directness;
    float distance;
    WeaponExecution::HitBodyPart bodyPart;
    bool predicted;
};
```

`ContactCandidate` is transport-neutral and simulation-neutral. It must not
contain packet pointers, renderer state, audio state, or weapon-specific
runtime pointers.

## Contact purpose, damage kind, and one claim path (target contract)

Status: **SPEC ONLY — no networking migration is authorized by this section.**
The existing SpyKnife, Godball, NPC-damage, melee, hitscan, projectile, and
explosion code paths remain in place until a reviewed implementation plan is
approved.

The current `ContactKind` identifies the geometry family. It is not sufficient
to describe whether a contact is a collision, a damage event, a trigger, or a
presentation event. Add the following target model:

```cpp
enum class ContactPurpose : uint8_t {
    Collision    = 1 << 0,
    Damage       = 1 << 1,
    Trigger      = 1 << 2,
    Presentation = 1 << 3,
};

enum class ContactKind : uint8_t {
    Hitscan,
    Projectile,
    Melee,
    Explosion,
    Deathball,
    WeaponClash,
    Environment,
};

enum class DamageKind : uint8_t {
    None,
    Hitscan,
    MeleePhysical,
    ProjectileDirect,
    Explosion,
    Deathball,
    Environment,
};
```

`ContactCandidate` gains `purpose`, `kind`, and `damageKind`, plus optional
`projectileId` and `explosionId` for causal correlation. `purpose` is a bitmask:
a contact may be a collision and a damage event at the same time. A
collision-only contact must not enter the damage sink. `damageKind` is only
meaningful when `ContactPurpose::Damage` is set.

### One claim path

The target is one client claim queue, one wire claim batch, one server
resolver, one damage resolver keyed by `DamageKind`, one `applyActorDamage`
sink, and one shared event publication path.

Weapon-specific code owns geometry and configuration policy only. It must not
own a packet type, a hit-claim handler, final health, death, team policy, rewind
policy, or duplicate policy.

The following current paths are legacy during migration:

- `handleSpyKnifeHitClaim` and `PACKET_SPYKNIFE_HIT_CLAIM`
- `handleGodballHitClaim` and `PACKET_GODBALL_HIT_CLAIM`
- `handleGenericMeleeContactBatch`
- `handleNpcDamageRequest` and `PACKET_NPC_DAMAGE_REQUEST`
- separate shot, projectile, and explosion claim handlers

They must convert into the same `ContactCandidate`/claim contract. They are not
new extension points.

### Spec-only migration sequence

1. Approve this target and record the human review.
2. Add generic claim types and the spec-defined purpose/damage fields.
3. Add legacy adapters that translate old packets into the generic claim.
4. Migrate one family at a time; prove the same contact ID chain.
5. Remove a legacy handler/packet only after its replacement is runtime-proven.
6. Bump protocol/ABI only under the reviewed protocol-change process.

No agent may implement this migration from the spec alone. The issue record
must carry the plan, affected packet/schema files, compatibility plan, tests,
and human approval.

In the target knowledge graph, contacts, actors, weapons, claims, validations,
damage events, tests, and evidence are nodes connected by typed edges. A
client 2D/3D view and the server validation view are projections of the same
contact facts, not separate sources. See
[`../architecture/nodes-and-connections.md`](../architecture/nodes-and-connections.md).

## Canonical resolution order

The shared resolver validates in this order:

1. attacker exists and is allowed to attack
2. victim exists and is alive/active
3. victim spawn generation matches the claimed generation
4. contact tick is valid for the shared history window
5. team/friendly-fire policy allows the contact
6. world occlusion does not clearly block the contact
7. distance/reach is plausible for the claimed volume
8. contact is not a duplicate/stale repetition
9. damage and knockback are resolved from the claimed contact plus config
10. `applyActorDamage` applies the result
11. the shared event owner publishes one contact/damage result

No weapon-specific path may skip a step. If a weapon needs a different policy,
that policy is explicit config and still passes through the same order.

## Client-first authority policy

Confirmed direction as of 2026-11-01: MiMITA should be **much more
client-trusting** until anti-cheat becomes a real requirement, or a better
shared-simulation design replaces this policy. The server is a referee for
impossible or self-contradictory outcomes, not a second independent shooter.

### Universal weapon prediction and match target (2026-11-19)

This policy applies to every damaging weapon family and actor pairing:
hitscan, shotgun, projectile, explosion, melee, and configured physical weapon
contact; player-to-player, player-to-NPC, NPC-to-player, and NPC-to-NPC. It is
not an opt-in per weapon. Each client predicts the locally observable attack
and contact immediately using the shared weapon definition and reusable
simulation/query owners. The client does not wait for a server round trip to
show its own provisional recoil, muzzle/attack effects, projectile, melee
contact, hit feedback, or predicted damage/knockback presentation.

The server remains the only writer of shared health, death, score, inventory,
and authoritative projectile/explosion state. Client prediction is provisional
presentation and a bounded contact claim; it is not a permanent write to a
remote actor's authoritative state. On acceptance, the server publishes the
same contact and resolved damage/knockback as the canonical outcome. Clients
adopt the matching prediction without replaying effects or applying impulse a
second time. On rejection or correction, clients reconcile the predicted
presentation and state to the authoritative result and retain the reason.

The acceptance target is at least `99.99%` agreement between eligible
client-predicted damaging contacts and the server's accepted target and total
damage, measured across the supported actor, weapon, and network-profile
matrix. This is an acceptance target, not permission to hide or discard
disagreements. Every mismatch, including a rate below the target, must be
investigated to the first divergent stage and categorized; one unexplained
mismatch is actionable. Eligibility exclusions are declared before a run and
limited to predictions that were correctly suppressed by shared rules, such as
a same-team contact when friendly fire is disabled or a weapon clash that does
not deal damage. A post-hoc server rejection is not an exclusion.

For every prediction, the journal chain correlates one attack/request ID,
contact ID, projectile ID, and explosion ID as applicable. Record client
prediction and send, server receive/queue/decision, contact or explosion
validation, damage application, replication, and client reconciliation. Each
decision includes the mapped action/contact tick, receive and process ticks,
actor and target generations, weapon definition/revision, predicted and
authoritative target/result/damage, and a stable accept/rejection/correction
reason. Queue wait, server tick rate, RTT/jitter, and relevant cooldown state
are required when timing or ordering differs. Log decisions and state changes,
not every simulation tick. A missing stage is a diagnosable failed request,
not an assumed success.

For hitscan, including every shotgun pellet and the shotgun aggregate:

- The client owns what it saw, including the per-target total damage and
  pellet-hit count.
- The client sends a bounded per-target claim with the attack request:
  target id, claimed total damage, claimed pellet hits, body part, and hit
  position.
- The server validates target identity, life, spawn generation, reach, world
  occlusion, and hit volume.
- When the claim is valid, the server adopts the claimed aggregate for that
  target. It must not replace a valid shotgun aggregate with a re-traced
  one-pellet result.
- Claimed damage is capped only by the weapon’s configured theoretical maximum
  for the claimed body part and pellet count. This is an impossibility guard,
  not a low gameplay cap.
- Reject only clear impossibilities, such as dead targets, stale generations,
  out-of-range hits, wall-occluded claims, missing targets, or damage beyond
  the configured maximum.
- Accept small interpolation, body-part, pellet-pattern, aggregation, jitter,
  and rewind differences. Those are normal client/server differences, not
  cheating.

This is the intended contract for the current phase: predicted damage, blood,
hitmarker, and the actual applied damage should agree for accepted hits. If a
claim is rejected, the prediction must be rolled back immediately. Anti-cheat
may later add stronger validation without changing the ownership model: the
client remains the source of what it saw, and the server remains the referee.

## One damage sink

`applyActorDamage` in `src/network/server-damage.cpp` is the only combat path
allowed to change player/NPC health, death, or authoritative knockback.

No new code may contain direct writes such as:

```text
npc.health -= ...
npc.health = ...
player.health -= ...
player.health = ...
knockbackImpulse += ...
```

outside:

- `src/network/server-damage.cpp`
- actor spawn/reset/death lifecycle code
- tests and explicit gamemode scripted damage during migration

A devscript gate enforces this allowlist.

## Damage families

All families share the same contact candidate and application sink. They differ
only in how damage is resolved from config and contact data.

### Hitscan

- geometry: ray or swept beam vs body-part boxes/capsule
- damage: existing `computeHitscanDamage` validates/caps the value; an accepted
  client-first claim supplies the adopted per-target total
- falloff, headshot, limb multiplier, pellet spread stay hitscan-specific

### Projectile

- geometry: swept sphere/capsule vs world/actor
- direct hit: shared projectile contact profile
- explosion: shared splash resolver
- the client predicts launch, motion, direct contact, and explosion presentation
  immediately; a predicted hit/explosion submits bounded contact candidates
  correlated to the attack/projectile/explosion IDs
- the server validates candidates at the mapped launch/contact/explosion tick
  and adopts a plausible result through the shared resolver; it does not
  silently substitute a present-day re-trace for the historical contact
- predicted explosion visuals and per-target damage/knockback presentation
  reconcile to the one confirmed explosion event without replaying its effects
- pass-through: explicit profile flags, not weapon-ID checks

### Melee

- this contract applies to every damaging melee weapon/action and is not
  gated by a per-weapon opt-in; melee configuration tunes its geometry and
  legal envelope, not whether client prediction/contact claims exist
- geometry: capsule or OBB sweep
- when `melee_contact.use_weapon_collision_hitbox` is true, the client and
  server must use the exact same authored `weaponcollisions.json` box
- when false, both use the same model-derived attachment capsule
- damage: one shared melee contact resolver
- target pose: the client samples the target's interpolation buffer at the
  claimed contact tick, so claim geometry uses the same pose the server rewinds
- action identity: the claim carries the client's action index and elapsed ticks
- late claims: the server retains the last started melee action ID so a claim
  that arrives just after the server action timeline ends still resolves the
  authored damage/rev profile
- animation-only actions use their mapped action tick for validation; a late
  server processing tick does not itself make an otherwise legal action miss
  its active window or weapon cooldown
- feedback: the attacking client immediately shows provisional contact,
  hitmarker, damage/percent, and impulse presentation from the predicted
  contact. These overlays do not directly write shared health or death. The
  server validates the claim against the mapped historical active window,
  applies the canonical result through the shared damage owner, and replicates
  it. Matching confirmation adopts the prediction without duplicate feedback
  or impulse; rejection/correction reconciles it and records the first
  divergence and reason
- arm-ragdoll weapons replicate the physical right-arm pose with
  `RAGDOLL_NET_ARM_RAGDOLL`; the server merges that limb with the animated body
  boxes so contact validation sees the same weapon pose the client rendered
- same team: bounce/contact only, no damage, no hitmarker

### Melee percent/knockback

Smash-style melee percent is a separate resource from HP. It uses the same
contact query and event publication, but resolves through the melee percent
resolver rather than the HP damage formula. It must not be duplicated into the
HP path and must not bypass contact validation.

### Deathball

Deathball is a projectile contact profile:

- pass-through actors/world
- contact radius
- center-to-edge damage mix
- knockback per damage
- tick interval
- wall lifetime decay

World pass-through and actor contact are independent. When a swept step overlaps
world geometry and an actor at the same time, the projectile query must report
the actor contact and still apply the wall lifetime decay. World geometry must
not consume the actor contact. The authoritative contact point is the nearest
point on the victim's body so feedback appears on the victim, and knockback
points outward from the ball's center to the victim.

There must be no `if (weaponId == "deathball")` branch in the shared projectile
contact handler.

### Weapon collision

Weapon-vs-weapon and weapon-vs-body collision is physics interaction only:

- it produces impulse/bounce/push
- it may publish clash/presentation events
- it must never apply health damage

Weapon collision and damage are two consumers of the same contact model, not
two damage paths.

## Contact tick

The client must send the server tick corresponding to the pose it rendered.
Melee must use the same per-target render-tick mapping as hitscan
(`mpFireRenderTickForTarget` or its replacement), not the newest received server
tick.

The server must evaluate the target at the contact tick from bounded history.
If the tick is outside the history window, reject with an explicit reason.

The client render clock can be ahead of the newest server snapshot. Melee claims
must clamp the sent contact tick to the newest usable server tick, and the server
must tolerate a bounded future claim by evaluating it at the current server tick.
The current bound is `120` ticks; claims beyond that are rejected as
`future_contact`, and claims older than `600` ticks are rejected as
`stale_contact`.

## Move-set identity

Client and server compare content identity, not process-local revision counters.

- `MeleeMoveSet::hash` is the compatibility identity.
- Revision remains diagnostic only.
- A process-local counter must never reject a valid action.

## One contact result

A contact produces at most one damage result per target per weapon per fixed
tick. Client prediction must deduplicate to the same rule and must not display
additional hitmarkers or damage numbers that the server will not confirm.

## Master function map

| Behavior | Authoritative owner | Required function/file |
|---|---|---|
| Actor position | server movement tick | `ServerPlayer::pos`, `ServerNpc::pos` |
| Actor rewind pose | server history | `getPlayerPoseAtTick`, `getNpcPoseAtTick` |
| Contact tick mapping | shared network tick helper | `mpFireRenderTickForTarget`, `estimateServerRewindTick` |
| Target eligibility | shared policy | `serverFriendlyFireBlocks` + lifecycle/generation checks |
| Contact query | weapon geometry adapters | hitscan/projectile/melee/explosion query |
| Contact validation | shared contact resolver | single `resolveContact` entry point |
| HP damage/knockback | shared damage resolver | `resolveContactDamage`, `computeMeleeContactDamage`, `computeMeleeContactKnockback` |
| Melee percent | melee resource resolver | `resolveMeleePercent` |
| Explosion/splash | shared splash resolver | one server/client/offline formula |
| Damage application | server damage owner | `applyActorDamage` with `combat.max_authoritative_damage` safety bound |
| Death | server damage/lifecycle owner | `applyActorDamage` + lifecycle transition |
| Contact event publication | shared event owner | one contact/damage event per result |
| Weapon collision bounce | physics collision owner | `collectBodyWeaponContacts`/response owner |

This table is normative. New code must update it before adding a new owner.

## Geometry roadmap

### Current

- hitscan: ray/beam vs boxes/capsule
- projectile: swept sphere/capsule vs world triangles and actor capsules
- melee: capsule or authored OBB vs target body volume
- deathball: swept sphere with pass-through

### Next

- server melee damage uses the same authored boxes as the client claim when
  `use_weapon_collision_hitbox` is true
- one shared actor hit volume (`buildActorHitVolume`) for hitscan, splash,
  deathball, and melee claim validation

### Future

Arbitrary projectile and weapon meshes may use mesh-vs-mesh collision:

- `projectile_shape: "sphere" | "capsule" | "mesh"`
- transformed projectile triangles cached per tick
- BVH broadphase against world/actor collision meshes
- swept triangle-vs-triangle narrowphase
- contact point/normal produced into `ContactCandidate`
- no per-query allocations in the 60 Hz path
- opt-in per weapon because mesh collision is expensive

Melee may use the same mesh path for model-vs-model contact. Until then,
boxes/capsules are the supported damage geometry.

## Forbidden patterns

- a second HP damage formula for one weapon family
- a weapon-ID special case in shared contact code
- a direct health/knockback write outside the damage sink
- a client claim that the server does not validate
- a server fallback that can apply the same contact twice
- a server and client writing one live journal
- a local/offline gameplay path with different rules
- adding a new packet for a behavior the shared contact model can carry

## Enforcement

The following must exist in the repository:

- `devscripts/quality/check_damage_authority.py`
- `devscripts/quality/check_contact_ownership.py`
- `devscripts/quality/dead_code_report.py`
- `devscripts/quality/duplicate_report.py`
- `devscripts/quality/coverage_report.py`
- actor/weapon/network matrix scenarios

Rules are report-only until the baseline is clean. Changed-file gates become
blocking after the deletion and consolidation work.
## Accuracy targets (2026-10-29)

Accuracy is measured as the percentage of predicted damaging contacts whose
final server outcome matches the client prediction.

- Ideal: `100%` of predicted damaging contacts match the server's actual
  damage exactly.
- Required target: `99.99%` predicted-versus-actual damage equality across the
  supported RTT range, including shotgun aggregate damage.
- The target is long-term and is measured across the full actor/weapon/network
  matrix, not from a single run.
- A predicted hit that the server accepts must produce the same total damage,
  not merely a hitmarker or blood effect. A shotgun trigger is one predicted
  contact per target per fixed tick; its 15 pellet damages are summed, not
  compared as 15 independent contacts.
- The server should accept plausible predicted hits with wide rewind, lag, and
  target-volume tolerance. Reject only impossible or invalid contacts, not
  small interpolation, body-part, or aggregation differences.
- Record `predicted_damage`, `actual_damage`, delta, ratio, weapon, target,
  pellet hits, and the accept/reject reason so the match rate is measurable.

A predicted damaging contact is the denominator. Exclusions are declared
before the run and are limited to predictions correctly suppressed by shared
rules, such as weapon-clash bounces or same-team contacts that correctly
produce no damage. A claim rejected after prediction, including for a target
life change, timing, geometry, or validation disagreement, remains in the
denominator and must be investigated.

## Late contact policy

A late but plausible contact is accepted within the bounded history and
tolerance window. Reject only when the contact is impossible or invalid:

- missing/dead/inactive actor
- generation mismatch
- friendly fire/team block
- stale or outside-history tick
- outside the claimed target volume
- beyond the claimed reach
- clearly world-occluded
- duplicate/stale contact
- malformed impact data

Playtesting may tune the tolerance/history window, but it must not introduce a
weapon-specific shortcut.

## Damage cap policy

There is no low artificial damage cap. A weapon configured to deal `250` must
be able to deal `250`.

`applyActorDamage` and `applyServerDamage` use the config value
`config/networkingconfig.json -> combat.max_authoritative_damage` as a
representation/safety bound, not as a gameplay balance cap. The default is
intentionally huge (`999999999999999`). Weapon/action configuration remains the
gameplay damage authority.

## No offline-only gameplay

Local play is still a client connected to a local server. There is no separate
offline gameplay simulation with different contact, damage, or validation rules.
`weapon-contact-local.cpp` is migration debt, not a target architecture.

## Implementation phases

1. content-hash move-set identity
2. per-target render tick and target generation in claims
3. client prediction dedupe and team parity
4. shared target volume and reach validation
5. one shared melee damage/knockback resolver
6. one shared contact resolver for all weapon families
7. `applyActorDamage` as the only combat damage sink
8. client-owned journals and N-client matrix runner
9. server-view debug overlay
10. accuracy measurement and playtesting
## Implementation status (2026-10-29)

`src/network/server-contact.h/.cpp` provides the single server contact entry
point, `resolveServerContact(...)`. It owns victim lookup, generation/lifecycle
checks, contact-tick age, team/friendly-fire policy, shared body-volume
validation, reach, world occlusion, duplicate suppression, and
`applyActorDamage`.

Migrated to it:

- hitscan player and NPC targets
- projectile-rifle direct player and NPC targets
- projectile explosion player and NPC splash
- deathball player/NPC tick contacts
- godball hit claims (server damage is recomputed from `ballSpeed`)
- generic melee claims
- physical-contact melee player/NPC contacts
- spy-knife player/NPC contacts

Shared geometry fields on `ServerContactRequest`:

- `kind`, `origin`, `point`, `contactTick`, `maxContactAgeTicks`
- `maxDistance`, `hitTolerance`
- `validateHitVolume` against the same body-part boxes/capsule fallback used by
  hitscan and splash
- `requireWorldLineOfSight` + `world`
- `dedupe` + `contactId`

Runtime evidence: `devscripts/scenarios/explosion_smoke_v1.json` passed and
proved rocket splash reaches `server.damage.applied` through the shared resolver.

## Hit-claim authority validation pending — 2026-11-08

Status: `NEEDS RUNTIME`.

Current limitation: the client cannot complete a stable join while the server
is stalled at roughly 0.2 Hz with 19 NPCs, so hit-claim authority has not been
tested in this pass.

Required test path:

1. Client fires at a real target and records the predicted hit/claim.
2. Server validates reach, visibility, duplicate suppression, and target state.
3. Server applies damage through `applyActorDamage`.
4. Client journal shows the confirmed result; the server journal shows the
   accepted or rejected claim with the exact reason.

Ideal fix if a valid hit is rejected: trace the first failing gate (ownership,
team, reach, occlusion, duplicate, stale tick, or weapon state) and align it
with the shared resolver. Do not add a second damage path and do not let the
client reject authoritative damage.

Acceptance: valid client claims are accepted and confirmed; invalid claims are
rejected with a recorded reason; both client and server journals agree on the
result.

### 2026-12-01 — Request-correlated rejection diagnosis for hitscan

The client/server journal chain for every predicted hitscan damage event must
carry the same `request_id`, `weapon_id`, `target_id`, `client_action_tick`,
rendered `client_simulation_tick`, input sequence, and target generation. The
server result records the first failing gate as a stable reason code and
includes receive/process server ticks, the claimed and authoritative hit
verdicts, and the relevant cooldown tick. Client rollback records the same
request ID, target, weapon, and server reason. A generic `HIT REJECTED` or
`HIT MISS` without that correlation is an observability defect.

Cooldown rejection and hit-claim rejection are separate outcomes. A valid shot
that became ready on its validated client action tick remains queued while the
server is behind. It must not be returned as a cooldown rejection merely
because processing or global world ticks lag. Once processed, evaluate the
claim against the retained target pose and shared hit volume for the rendered
server-world tick. If that validation fails, report the exact first gate
(missing/dead target, generation, range, world occlusion, hit volume, damage
bound, duplicate, or history); do not label a cooldown failure as a geometric
miss.

#### Juggernaut Horde LMG evidence and acceptance

In live run `20261201_021044` (build
`2026-11-30T06:53:14.724296Z:dfe2f9549de1944683a1678755899943c012012ce69eab3044cd96492a01a1e6`),
client request 586 was a `large_machine_gun` shot claiming NPC 200074. Its local
ray direction dot camera-forward was 0.99981695 and `hit_world=false`. The
server returned `weapon.attack.result` with `accepted=false`, `reason=1`,
server tick 26762, and `next_allowed_fire_tick=26767`; request 585 had been
accepted at tick 26762. Client target 200074 then logged
`net.prediction.damage.rollback` with `reason=HIT REJECTED` about 50 ms later.
Requests 587 and 588 also had cooldown-reject events while the server advanced
only one tick, and request 589 was later accepted. In `server-attack.cpp`, the
matching `network.combat.cooldown_reject` event identifies the cooldown gate;
the generic numeric result reason alone is ambiguous because the per-tick shot
limit also uses reason 1. This cluster proves that a cooldown rejection was
presented as a hit rejection, rather than a geometry rejection. It does not
prove whether each shot had reached its legal client action tick: the existing
`weapon.attack.local_request.client_tick` records `mpContext.tick`, which is
the per-update count, and the request does not carry the fixed client action
tick. The cooldown cause is direct evidence; backlog illegality is not yet
proven for this specific shot.

The same run contains a separate `HIT MISS` rollback for NPC 200010 at client
tick 7606, but no correlated request/result was established in this review. Do
not assume that event has the same cause. The Juggernaut Horde regression case
must prove both outcomes separately: a legal direct LMG hit survives queueing
and applies the claimed damage once; a genuine miss or invalid claim is
rejected with its exact geometry/authority reason. The test report includes
client and server request IDs, action and view ticks, trace pose/hash, tick
rate, target health before/after, and rollback reason.

Evidence/context: `ctx-beeb76e8616c`; issues `issue-058f36d86d25` and
`issue-7451c3a8f6bb`; client and server journals in run `20261201_021044`.

### Decision log

#### 2026-12-01 — Treat cooldown and hit validation as separate decisions

Decision: preserve the user's confirmed client-action-tick cooldown rule from
`networking.md`; report and resolve a hit claim only after that request is
processed. A cooldown result must not be presented or logged as a geometric
hit miss. Keep legitimate server hit validation authoritative and record its
first failed gate.

Rationale: the LMG evidence shows a cooldown result displayed as `HIT REJECTED`;
the missing client action tick prevents deciding from that run alone whether
the cooldown reject was legitimate or caused by backlog. A different
`HIT MISS` event remains uncorrelated and must not be given the same explanation
without evidence.

Evidence/context: `ctx-beeb76e8616c`; `issue-7451c3a8f6bb`; run
`20261201_021044`.

## Visible hit volume contract

The one-geometry-owner direction in the geometry roadmap is specified in
[`visible-hit-volumes.md`](visible-hit-volumes.md).

That spec makes `ActorHitVolume` the single geometry owner for hitscan,
projectile, melee, splash, deathball, and claim validation. It is built from the
fixed-tick visible pose, cached once per actor per tick, and used by both client
prediction and server authority.

It does not change the contact/damage ownership in this document. It supplies
the geometry those owners query.
