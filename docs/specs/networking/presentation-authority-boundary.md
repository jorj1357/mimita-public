# Presentation and authority boundary

Status: **DRAFT — for review. No implementation is authorized by this document.**
Owner (proposed): server replication/authority + client presentation. Companions:
[server tick budget](../performance/server-tick-budget.md),
[networking](../networking/networking.md),
[network-event-contract](../networking/network-event-contract.md),
[contact-authority](../networking/contact-authority.md),
[replicated-entity-pose](../networking/replicated-entity-pose.md),
[performance](../performance/performance.md).

## Purpose

Define exactly which per-actor work is **authoritative** (server, every fixed
tick) and which is **presentation** (client, derived from replicated state and
events). The goal is to remove redundant server-side presentation work and let
clients simulate the visible result of confirmed events, without moving
authority, without desync, and without breaking the 60 Hz / 240 FPS budgets.

Short version: the server decides what happened; the client decides how it
looks. The server never simulates a purely visual outcome, and the client never
invents a gameplay outcome.

The client/server audit proceeds owner by owner with matched workload
measurements on both sides. Do not shift authoritative movement, contacts,
health, damage, or firing to clients as a blanket performance measure. First
measure the 240 FPS client and 60 Hz server bottlenecks, then propose a specific
contract change with its correction, security, and bad-connection behavior.
Compact actor-input replication, boolean input packing, client prediction, and
regional server processes are options to evaluate, not decisions. The
one-million-actor aspiration and unresolved meaning of “one server” are tracked
in `issue-ac8e7ff695f5`.

Reliable outcomes must not be hidden behind optimistic presentation: when a
client shows a rocket firing or a cooldown/launch cue, trace it to the request,
server acceptance/rejection, and resulting ammo/cooldown state. An unaccepted
visual cue must not silently consume the user's rocket. Damage must apply on
its intended authoritative timeline without an unbounded backlog or a batch
flush that appears as one late event; see `npc-damage-batching.md` and
`issue-7451c3a8f6bb`.

This is primarily a correctness/ownership cleanup. Measured server presentation
work is small (~3.5 ms/s animation, ~2.4 ms/s pose at 99 NPCs), so this spec is
**not** the 60 Hz fix; the server tick tail is. Do not prioritize it over the
server tick budget.

## Scope

In scope:

- the authority matrix for movement, collision, contacts, damage, death,
  animation/pose, effects, audio, ragdolls, cosmetics, weapon visuals;
- the event/state contract used to drive client presentation;
- determinism, relevance, rate limits, and budgets for that stream;
- evidence that the visible result is backed by authoritative events.

Out of scope: damage formula/authority (`contact-authority.md`), snapshot layout
(`networking.md`), effect art, server tick scheduling (server tick budget spec).

## Spec as a magic wand

State the desired behavior and the events that prove it. Engineering chooses the
mechanism. If implemented 1:1 with every good event and no bad event outside the
defined failure path, the visible result must match the authoritative result and
stay within both budgets. If it does not, this spec is wrong.

## Evidence contract

### Good events (expected behavior)

| Event | When | Required fields | Proves |
|---|---|---|---|
| `presentation.event.sent` | the server queues a compact presentation event (shot, hit, death, weapon action, ragdoll seed) | event_id, type, actor, server_tick, seed, recipients, bytes | one bounded event drives the visuals |
| `presentation.client.applied` | the client applies an event to a visual | event_id, actor, server_tick, local_tick, cost_ms | the client derived the result, not the server |
| `presentation.authority.match` | sampled 1 Hz per visible actor | actor, event_id, authoritative outcome, visual outcome, match=true | what is seen is what the server confirmed |
| `server.presentation.work` | once per second | animation_ms, pose_visual_ms, effects_ms, skipped, budget_ms | server presentation cost is measured and bounded |
| `presentation.relevance` | once per second | recipients, events, bytes, culled | the event stream is relevance-gated |
| `presentation.overflow.notice` | a client detects a damage-queue backlog flush | victim_id, server_tick, skipped_ticks, victims, oldest_age_ms | the client reports the overflow with bounded evidence |
| `presentation.overflow.broadcast` | the server accepts a notice and broadcasts the effect | event_id, victim_id, server_tick, skipped_ticks, recipients | everyone sees one effect per accepted flush |
| snapshot build/apply (existing) | existing events | tick, entities, bytes, apply_ms | state still arrives for interpolation |

### Bad events (failure signals)

| Event | When | Means |
|---|---|---|
| `presentation.authority.mismatch` | a visible hit/death/knockback is not backed by an authoritative result | client invented or misread an outcome |
| `presentation.event.lost` / `.unmatched` | an event is dropped or arrives without a matching actor/state | visual gap; state must still recover from snapshots |
| `presentation.client.budget.exceeded` | client presentation work exceeds its per-frame budget | the move makes 240 FPS worse |
| `server.presentation.authoritative` | server presentation work changed the root, health, collision, damage, or target outcome | authority leaked into presentation |
| `presentation.nondeterminism` | the same event+seed renders differently across clients/runs | the visual cannot be reproduced |
| `presentation.event.overrun` | event rate/bytes exceed the configured budget | the stream is too chatty |
| `presentation.overflow.spam` | a client's overflow notice is rejected by the rate limit or carries invalid evidence | abuse or a client stuck in a flush loop |

### Accuracy indicators

- **100 %** of visible damage, death, knockback, and weapon-action outcomes are
  backed by an authoritative event/state; `authority.mismatch = 0`.
- Zero visual-only deaths or hits; zero server presentation writes to
  position/health/collision/damage/target.
- Server presentation work <= its budget (measured reduction from the baseline).
- Client presentation cost <= its per-frame share; no frame over 4.167 ms
  attributable to presentation.
- Event rate/bytes <= the configured per-client budget; relevance-culled actors
  produce no presentation events.

## Current state (facts)

- Snapshots already carry the state needed to derive animation:
  position, velocity, yaw, health, onGround, equipped slot/weapon, weapon state,
  `aimDirection`, `weaponActionIndex`/`weaponActionStartTick`, state flags,
  serials, spawn generation, size scale.
- The server currently also runs visual work: `animateNpc`,
  `RagdollModeSystem::updateNpcAim`, weapon pose selection, pose containment
  (`containServerNpcFinalPose`), and effect/audio bookkeeping.
- **Pose containment can be authoritative**: in non-Arcade modes it can push the
  NPC root out of a closed solid (`npc.root.pushout`). In Arcade mode the
  capsule owns the root and animated pose cannot translate it
  (`collision.arcade_pose_skipped`). Therefore final-pose work is not uniformly
  presentation.
- Measured server presentation cost is small: animation ~3.5 ms/s and pose
  containment ~2.4 ms/s at 99 NPCs. The server's cost is authoritative
  collision/physics/decision, so moving presentation to clients is a
  correctness/ownership cleanup, not the main 60 Hz win.
- The client is the 240 FPS bottleneck (`Rendering::Actors::NetworkEntities`
  ~25.6 ms at 99 NPCs). Moving work to clients without a budget can make the
  client worse.
- Effects are already spawned client-side from events (shots, impacts, deaths);
  the disagreement/overflow effects are client presentation.

## Authority matrix

| Work | Owner | Notes |
|---|---|---|
| Capsule movement, physics, world collision | Server | fixed 60 Hz, never deferred |
| Actor-pair contacts, damage, health, death, knockback | Server | shared contact/damage owner |
| Aim direction used for hit validation, weapon ammo/cooldown/state | Server | client may predict visuals only |
| Target selection outcome, team/role, spawn generation | Server | client never decides |
| Root final-pose containment that can move the root | Server | per-mode; see below |
| Limb/rig animation, procedural pose (visual) | Client | derived from snapshot state/events |
| Cosmetics, outlines, nameplates, health bars | Client | relevance-gated |
| Effects, decals, blood, audio, camera feedback | Client | event-driven, deterministic seeds |
| Ragdoll presentation | Client | death state is server-authoritative |
| Weapon visual pose, muzzle/tracer, viewmodel | Client | visual only; fire result is server |

Per-mode rows (must be confirmed in review against the mode config):

| Mode/condition | Pose containment / limb pose owner |
|---|---|
| Arcade collision | Server capsule owns the root; animated pose cannot translate it (`collision.arcade_pose_skipped`) — pose is presentation |
| Non-Arcade with limb/body-part hit volumes or limb collision | **Server** — the pose affects hits/contacts, so it cannot move to the client |
| Non-Arcade without limb volumes | Pose is presentation; server may keep only the root capsule |
| Ragdoll/Bloodtest presentation | Client; death/health state stays server |
| Vehicles | Follow the vehicle owner; not covered here |

Rule: if a piece of work can change position, health, collision, damage, death,
or target outcome, it is server-authoritative. Everything else is presentation.
The limb-volume condition is an explicit **`limbHitVolumes`** mode flag, not
inferred from the mode name. Server pose/containment is the default until each
mode is audited; the audit result is recorded here.

### Held-object presentation (2026-12-10)

| Work | Owner | Notes |
|---|---|---|
| Target selection, hold constraint, distance, break | Server | one compact hold record |
| Beam endpoint, hand pose, hum, impact sound | Client | derived from the replicated target and hold record |

The server sends one hold record per holder (holder actor, target kind/id plus
network generation, distance_m, state, server tick, seed) on change and at 5 Hz,
not per frame. The client interpolates the target pose and its own hand bone and
draws the presentation-only beam; it cannot change the target, distance, or any
hit. Release/lost stops the beam and hum within 100 ms. The full contract is in
[`physics-playground-phase-review.md`](../moving-physical-objects/physics-playground-phase-review.md).

## Design

**Snapshot is the primary stream.** The snapshot already carries the per-actor
state needed to derive animation (position, velocity, yaw, onGround, equipped
weapon, `aimDirection`, `weaponActionIndex`/`weaponActionStartTick`, state flags,
serials, spawn generation, size scale). Events are only for one-shot visuals
(shot, hit, death, ragdoll start); do not build a second continuous animation
event stream.

Reuse existing events where possible: `npc.shot` / shot events,
`server.damage.applied` / confirmed damage, death/transition, weapon action and
attachment events. Add a compact event only when no existing event carries the
needed seed/timing.

1. **State + events, not server simulation of visuals.**
   - Snapshots carry pose/aim/weapon state as today.
   - The server sends compact presentation events for discrete changes (shot,
     hit, death, weapon action, ragdoll start) with a deterministic seed.
   - The client derives animation, effects, audio, and ragdoll locally. It never
     waits for a server-rendered frame.
2. **Server stops doing redundant visual work.**
   - Skip visual animation/pose/effects on the server where they cannot affect
     authority.
   - Keep pose containment only where it moves the authoritative root or feeds
     limb hit volumes.
   - Log the skipped work (`server.presentation.work`).
3. **Determinism.**
   - Event id + seed determine the visual; no client RNG without a seed.
   - **Visual equivalence, not frame identity:** the same event may render a
     different clip phase across clients of different frame rates. Acceptable
     when the clip/pose family matches within a tolerance (decided: **100 ms
     phase** and same clip), and no gameplay outcome differs. The tolerance is
     recorded in the evidence; frame-identical output is not required.
4. **Relevance and rate.**
   - Presentation events go only to clients that can perceive the actor
     (distance + visibility; default 150 m radius), at a bounded rate
     (default <= 30 events/s and <= 20 KB/s per client); snapshots cover the
     rest.
5. **Client budget.**
   - Presentation work has its own scope and per-frame budget (decided:
     <= **1.0 ms** of the 4.167 ms frame); offscreen actors are frozen/throttled.
   - When the budget is exceeded, cut in this order: far/offscreen actors first,
     then reduce clip rate for the rest, then effects. Use the documented
     lower-detail path; never silent quality loss and never authority.
6. **Never shift cost blindly.**
   - Measure server savings and client cost in the same run. Do not move work
     that makes the client miss 240 FPS.

## Overflow effect broadcast

**Decided (2026-11-29): the "server disagree / queue applied" beam is broadcast
to everyone.** This is presentation only; it changes no damage or health.

Flow:

1. A client detects a damage-queue backlog flush (local player or remote/NPC
   victims) and spawns its local effect immediately.
2. It sends one bounded `presentation.overflow.notice` with `victim_id`,
   `server_tick`, `skipped_ticks`, `victims`, `oldest_age_ms`. Client-side rate
   limit: at most one notice per local flush.
3. The server validates the notice shape and tick plausibility, applies the
   existing disagreement rate limit (`minTicksBetweenEffects`), and broadcasts
   one `presentation.overflow.broadcast` to every client. Invalid or
   over-rate-limit notices are dropped and logged as
   `presentation.overflow.spam`.
4. Every client spawns one effect at the victim position, keyed by event id so
   the origin client does not double-spawn.

Cost and abuse rules:

- At most one broadcast per rate-limit window; it carries no authority and
  cannot create damage or death.
- One constant-size beam bundle per broadcast (never one beam per NPC).
- A lost notice only costs other clients the visual; the local victim still
  sees their effect, and health is unaffected.
- A client that floods notices is rate-limited and logged, not trusted.

## Ordering and authority rules

- Server authority runs every fixed tick; presentation never delays it.
- A client visual may be late or skipped; it must never create a hit, death,
  damage, or movement.
- Same event + seed = same visual (or an explicit documented LOD difference).
- Reconnect/hot-swap clears presentation state with the session/generation.
- Presentation event loss is recoverable from snapshot state; no permanent
  visual or gameplay divergence.

## Failure modes

- Lost event: the snapshot still drives state; the visual catches up or is
  skipped. No gameplay effect.
- Mismatch: log `presentation.authority.mismatch`; the authoritative result wins
  and the visual is corrected/played late.
- Client budget exceeded: fall back to the documented lower-detail path, never
  skip authority.
- Non-determinism: log and fix the seed/source; do not accept divergent visuals.
- Pose containment in a mode that uses limb collision: keep it server-side;
  moving it would change gameplay.

## Performance budgets and evidence

| Metric | Budget |
|---|---|
| server presentation work | measured and <= the agreed reduction target (proposal: remove visual animation/pose where non-authoritative) |
| presentation events | <= configured per-client rate/bytes; relevance-gated |
| client presentation cost | within its per-frame share; no frame > 4.167 ms attributable |
| authority | zero presentation writes to position/health/collision/damage/target |
| determinism | same event+seed => same visible result |

Evidence: pinned run with server and client journals, event/match counts,
per-frame presentation scope, server presentation ms, packet/bytes rates, and a
visible check for a sample of events.

## Security and authority

- The client may never manufacture a hit, death, damage, or movement. Visuals
  are derived from server events/state; any client-only visual claim is
  corrected by the authoritative result.
- Authority validation, team policy, and rewind remain in `contact-authority.md`.
- A late or dropped visual never changes health, position, or the killfeed.
- A client cannot cause another client's presentation to show an unconfirmed
  outcome; the server event is the only source.

## Dependencies

- Snapshot schema and interpolation (`networking.md`).
- The server tick budget spec (presentation deferral depends on it; the tick
  gate does not depend on this spec).
- `contact-authority.md` for the authoritative result and limb-volume modes.
- Existing event owners (shot, damage, death, weapon action).
- Client render/culling budgets (`performance.md`).

## Risks and rollback

| Change | Risk | Rollback |
|---|---|---|
| Skip server visual animation | server-side visual evidence/debug loss | re-enable behind a flag |
| Client-derived animation | client CPU cost / 240 FPS | lower-detail path, then revert |
| Pose/limb boundary per mode | wrong authority in a limb-volume mode | keep server pose for that mode |
| Event-driven ragdoll | visual divergence | replicate pose samples |
| Presentation events | bandwidth/rate | relevance gate, then disable the new event |

Each phase ships behind a flag and is A/B measured; one variable per build.

## Test matrix

- 59 and 99 NPCs; Horde and TDM.
- Arcade and non-Arcade; a mode with limb/body-part hit volumes.
- Match start, respawn, reconnect, hot-swap.
- Loopback and lossy/high-latency.
- Client at 30, 60 and 240 FPS to exercise the visual-equivalence tolerance.

## Acceptance

1. Pinned 99-NPC run on a quiet host, 10 minutes, one build/generation.
2. A representative sample of visible damage/death/knockback is backed by an
   authoritative event; `presentation.authority.mismatch = 0`; zero visual-only
   outcomes.
3. Server presentation work is measured and reduced or explicitly justified; no
   authoritative write (position/health/collision/damage/target) from
   presentation.
4. Client presentation stays within its **1.0 ms** share; no frame above
   4.167 ms attributable to it; the 240 FPS result is not worse than the
   same-run baseline.
5. Event rate/bytes within budget; offscreen actors produce no presentation
   events.
6. Overflow broadcast: one notice, at most one server broadcast per rate-limit
   window, every client sees one effect, origin client does not double-spawn,
   and a spamming client is rate-limited and logged.
6. Determinism: the same event+seed across 30/60/240 FPS clients matches the
   documented visual-equivalence tolerance (same clip, phase within 100 ms).
7. Per-mode: a limb-volume mode keeps server pose/containment; an Arcade run
   proves pose cannot translate the root.
8. Reconnect/loss test: visuals recover from snapshots with no authority change.

## History: attempts and related regressions

- Effects already run client-side from events, so the pattern exists.
- The server already budgets/skips some animation work
  (`animation_skipped`), but still runs visual animation and pose containment.
- Arcade capsule ownership already prevents animated pose from translating the
  root; that boundary should be preserved and documented, not generalized to
  all modes.
- The client is the current 240 FPS bottleneck, so "move it to the client" is
  not automatically a win.

## Open decisions

Resolved 2026-11-29/30:

1. Presentation scope: move all presentation client-side (NPC animation/LOD,
   effects, ragdoll).
2. Ragdoll: client-simulated from the authoritative event + seed.
3. Event stream: reuse existing shot/damage/death/weapon events; snapshots carry
   continuous state; no new continuous stream, no new compact event.
4. Client presentation budget: **1.0 ms** with a documented lower-detail path.
5. Overflow effect: **broadcast to everyone** through a server-validated,
   rate-limited notice; presentation only.
6. Pose authority: explicit **`limbHitVolumes`** flag; server pose is the default
   until each mode is audited.
7. Relevance/rate: distance + visibility, default 150 m, <= 30 events/s and
   <= 20 KB/s per client.
8. Lower-detail order: far/offscreen actors first, then clip rate, then effects.
9. Determinism: same clip, phase within **100 ms**.
10. Local player visuals keep the existing path for the first phase.

Remaining:

1. The mode audit list for `limbHitVolumes` (which modes enable it and who owns
   the flag).
2. The exact LOD thresholds for the lower-detail path.
3. The determinism verification procedure (how phase is measured in the journal).


## Review checklist

- `contact-authority.md`: damage/contacts stay in the shared authoritative step.
- `networking.md` / `network-event-contract.md`: event envelope, rates,
  snapshot ownership.
- `performance.md`: client/server budgets and evidence format.
- Code: `server-npcs.cpp` (`animateNpc`, pose containment, weapon pose),
  `npc.cpp` (animation budget, aim), snapshot schema (`multiplayer-context.h`
  `SnapshotTransform`), `engine-tick-net.cpp` / `multiplayer-*` (client
  presentation), `disagreement-visuals.*` (effects), `packet-combat.h` (events).
- No duplicate presentation event owner; extend the existing shot/damage/death
  events.

## Migration phases

1. Spec review and decisions.
2. Measure: server presentation work per phase and client presentation cost in
   the same pinned run.
3. Move one non-authoritative piece (proposal: visual animation of remote NPCs
   beyond a distance/LOD) and prove event-backed visuals.
4. Effects/audio ownership cleanup; remove redundant server work.
5. Ragdoll and pose boundary per mode; document the authoritative exceptions.
6. Budget/relevance enforcement and the lower-detail fallback.
7. Acceptance and A/B.

## Decision log

### 2026-11-29 — Spec created for review
Decision: define the presentation/authority boundary before moving any work to
clients; authority stays server-side; clients simulate visuals from compact
events; measure both sides.
Rationale: the server's cost is authoritative, while the client is the 240 FPS
bottleneck; blind work shifting can make the client worse.
Evidence/context: run `20261129_190101`; `issue-8bfc1ca56222`;
`issue-7451c3a8f6bb`.

### 2026-11-29 — Review amendments
Decision: add the per-mode authority rows and the limb-volume condition, make
snapshots the primary stream and events one-shot only, define visual-equivalence
determinism (same clip, 100 ms phase tolerance), set a client presentation
budget (later decided 1.0 ms), state that this is not the 60 Hz fix, and
add security, dependencies, risks/rollback and a test matrix.
Rationale: the first draft could be read as an animation event stream and as a
performance win; pose containment authority varies by mode; 240 FPS cost must be
bounded.
Evidence/context: user review request 2026-11-29; run `20261129_190101`;
`issue-8bfc1ca56222`.

### 2026-11-29 — Decisions settled (question box)
Decision: move all presentation client-side (NPC animation/LOD, effects,
ragdoll); ragdoll client-simulated from event+seed; reuse existing event stream;
client presentation budget 1.0 ms; overflow beam broadcast to everyone via a
client notice and a server-validated, rate-limited broadcast.
Rationale: user chose to move all presentation and to make the disagreement
signal visible to everyone.
Evidence/context: user question-box answers 2026-11-29;
`issue-8bfc1ca56222`; `issue-7451c3a8f6bb`.

### 2026-11-30 — Remaining decisions settled (question box)
Decision: explicit `limbHitVolumes` flag with server pose as the default until
each mode is audited; relevance = distance + visibility (150 m default, <=30
events/s, <=20 KB/s per client); lower-detail order far/offscreen first, then
clip rate, then effects; determinism tolerance 100 ms phase; local player keeps
the existing visual path for the first phase; no new compact event.
Rationale: user chose the recommended options except the looser 100 ms
determinism tolerance.
Evidence/context: user question-box answers 2026-11-30;
`issue-8bfc1ca56222`.

### 2026-11-30 — Audit client/server work by measured owner

Decision: audit costs and disagreement per subsystem before shifting work;
retain server authority for gameplay outcomes unless a specific reviewed
contract changes. Trace visible rocket launch/cooldown cues to server outcome
and keep damage off an unbounded presentation backlog.
Rationale: moving work without measuring can worsen the 240 FPS client and can
make an apparently accepted shot disagree with authoritative ammo/damage.
Decision: audit costs and disagreement per subsystem before shifting work;
retain server authority for gameplay outcomes unless a specific reviewed
contract changes. Trace visible rocket launch/cooldown cues to server outcome
and keep damage off an unbounded presentation backlog.
Rationale: moving work without measuring can worsen the 240 FPS client and can
make an apparently accepted shot disagree with authoritative ammo/damage.
Evidence/context: `ctx-ac600809297f`; `issue-7451c3a8f6bb`;
`issue-ac8e7ff695f5`.

## Animation ownership and rewind data — 2026-12-01

Status: PROPOSED. This makes the existing matrix explicit for the two places
where the server still runs visual work.

- **Animation and pose are client-owned.** The server sends state (position,
  velocity, yaw, aim, weapon action, serials) and one-shot events; it does not
  advance visual animation or build a pose for presentation.
- **Exception:** a mode that validates hits against limb volumes
  (`limbHitVolumes` flag) may reconstruct the pose for validation only. The
  server never uses that pose to render or to advance visuals.
- **Rewind data contract.** The server keeps, per actor per tick, a bounded
  record of the root state plus the animation inputs needed to reconstruct the
  pose: <= 64 bytes, fixed-size ring, no allocation, updated only when the
  actor changed. Full body-part AABBs are reconstructed on demand for a
  validated hit, or kept only for a hot set (shot at / near a player within the
  last second).
- Rewind validation budget: <= 0.2 ms per tick amortized; a miss emits
  `contact.rewind.miss` (bad) and never changes the already-authoritative
  outcome.

Evidence: `server.presentation.work` (good, 1 Hz: animation_ms, pose_ms,
skipped), `presentation.client.applied` (good), `contact.rewind.miss` (bad).
Acceptance: server presentation work <= 0.1 ms/tick at 99 NPCs; client
presentation <= 1.0 ms/frame; 0 authoritative outcomes changed by rewind.

Decision log: 2026-12-01 — animation is client-owned; rewind stores root +
animation state, not copied poses. Context: user direction 2026-12-01; audit
N3; `issue-8bfc1ca56222`.
