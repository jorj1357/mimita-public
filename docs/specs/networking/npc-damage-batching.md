# NPC damage batching and presentation queue

Status: **DRAFT — for review. No implementation is authorized by this document.**
Owner (proposed): networking event publication (server) + client damage
presentation. Companions:
[contact-authority](contact-authority.md),
[networking](networking.md),
[network-event-contract](network-event-contract.md),
[performance](../performance/performance.md).

## Purpose

Define how server-confirmed damage to **NPC victims** (and, by generalization,
remote player victims) reaches each client for presentation:

- health changes stay in step with the attacker's shot visual in normal play,
- a slow frame or stalled timeline cannot accumulate an unbounded queue,
- when the queue does build up, every queued health change is applied in one
  explicit step with the "server disagreement" effect,
- traffic stays batched: no packet per hit, no work per frame,
- the fixed 60 Hz authority and the 240 FPS client budget are preserved.

## Scope

In scope:

- the server-side damage record produced by the one authoritative damage step,
- batching/merging, per-client relevance, packet shape and rate,
- the client presentation queue, ordering, flush policy, and effect trigger,
- evidence and acceptance for the behavior and the cost.

Out of scope (existing owners):

- damage calculation, team policy, knockback, death: `contact-authority.md`
  (`applyActorDamage` and the shared event publication),
- snapshot layout and interpolation: `networking.md`,
- effect art, audio assets, and the beam geometry,
- any change to authoritative health or server timing.

## Spec as a magic wand

This document states the **desired behavior and the events that prove it**. It
is written as a magic wand: engineering chooses the best mechanism, and may
change internals freely, as long as the observable event contract and the
acceptance below hold. If a mechanism cannot produce these events without
changing intent, stop and edit this spec first.

**Definition of implemented:** if this spec is implemented 1:1 and every good
event below is seen with the expected fields (and no bad event except the
defined overflow), the desired behavior must be observed and felt. If that is
still not true, the spec is wrong and must be amended.

## Evidence contract: events that prove this spec

Events are the contract between this spec and the implementation. All are
bounded (change-edge, sampled, or 1 Hz aggregate; never per frame or per hit)
and use the common envelope from `network-event-contract.md`.

### Good events (expected behavior)

| Event | When | Required fields | Proves |
|---|---|---|---|
| `npc.health.render.applied` | an actor's displayed health changes (sampled 1/s per actor max) | actor, render_tick, snapshot_tick, health_shown, tick_lag, shot_tick, matched=true | health is applied on the render clock, in step with the shot |
| `npc.health.render.window` | once per second | actors, steps, max_tick_lag, catchups, mismatches, overflows | the whole path in aggregate over the window |
| `npc.health.catchup` | the client advances over skipped ticks | actor, from_tick, to_tick, skipped, limit, applied_health, within_limit=true | catch-up is bounded and explicit |
| `client.damage.queue-flush` | overflow only (existing event) | skipped_ticks, victims, oldest_age_ms, within_limit | the rare overflow is applied once and surfaced |
| `network.server.snapshot.build` / `.send` | existing snapshot events | tick, entities, bytes, build/send ms | health data is being replicated in snapshots |
| `network.client.snapshot.applied` | existing snapshot apply | tick, entities, apply_ms, delay | the render timeline advanced normally |

### Bad events (failure signals)

| Event | When | Required fields | Means |
|---|---|---|---|
| `npc.health.render.mismatch` | shown health != snapshot health for the rendered tick | actor, render_tick, snapshot_tick, expected, actual, delta | spec not met |
| `npc.health.render.stale` | snapshots advance N ticks without a pending health step for a damaged actor | actor, last_change_tick, newest_tick, damage_expected | health is stuck |
| `npc.health.render.regression` | health increases without a spawn-generation change | actor, before, after, generation | presentation corrupted authority |
| `npc.health.generation.mismatch` | a history entry from another life is applied | actor, entry_generation, live_generation | ordering guard failed |
| `npc.health.catchup.overflow` | skipped ticks exceed `maxCatchUpTicks` | actor, skipped, limit, newest_tick | client too far behind |
| `client.damage.queue-flush` with skipped > limit or above the per-minute budget | overflow beyond policy | skipped_ticks, frequency, victims | queue/flush is masking a real stall |
| `client.snapshot.gap` / `network.client.snapshot.gap` | existing events | expected/actual tick, missed, age, cause | transport/gap problem |
| `performance.frame-budget` / `performance.server-tick-stall` correlated with this path | existing events | frame/tick, top scopes | the path costs too much |

### Accuracy indicators (must hold in the acceptance window)

- `health_error = shown_health - authoritative_health_at_render_tick` = **0** in
  normal play.
- `tick_lag = render_tick - snapshot_tick_used` within the interpolation window.
- `catchup_skipped <= maxCatchUpTicks` except a logged, single overflow.
- `mismatch_count = 0`, `regression_count = 0`, `generation_mismatch_count = 0`.
- Overflow events per minute within the stated budget (proposal 0 in normal
  play, at most a handful in a severe stall).
- No frame above 4.167 ms and no tick above 16.667 ms attributable to this
  path.

## Current state (facts this spec must respect)


- `DamageConfirmedEventPacket` (`src/network/schema/packet-combat.h`) carries
  attacker, target, damage, health before/after, killed, spawn generations,
  hit point/normal, weapon/source, cause serial.
- `queueServerDamageConfirmedEvent` (`src/network/server-damage.cpp`) takes a
  `const ServerPlayer& target`; it is called only for **player** victims (for
  example the `npc_hits_player` path in `server-npcs.cpp`).
- NPC-vs-NPC damage goes through `applyActorDamage` with **no** confirmed event.
  Clients learn NPC health only from snapshots.
- The client already has:
  - a local-player pending-health queue (250 ms `remoteEffectMaximumHoldMs`
    hold) drained by `mpDrainPendingVictimHealth`,
  - a bounded all-victim queue `pending-victim-damage.{h,cpp}` (3 entries /
    120 ms / 512 total) with a global flush and one effect,
  - `client.damage.queue-flush` evidence and the dedicated
    `spawnDamageQueueFlushEffect` beam/bass/label.
- The queue receives no NPC input today because no NPC damage event is sent.

## Terms

- **Damage step**: the single authoritative `applyActorDamage` call inside a
  fixed tick.
- **Damage record**: one merged per-victim delta for a batch interval.
- **Batch**: the compact list of damage records sent to one client.
- **Pending queue**: per-victim confirmed health entries awaiting the shot
  visual on the client.
- **Flush**: applying every pending entry (all victims) in one step and
  spawning one disagreement effect.
- **Relevance**: the per-client set of victims whose presentation the client
  owns (distance and/or visibility).

## Direction decided (2026-11-29)

User decision, captured as context `ctx-4a262c8f2bac` and recorded here so it is
not left in chat:

> Prefer **Design B** (snapshot piggyback). The real flaw is that health and the
> shot visual run on two clocks, so damage can pile up. The better solution is
> to make the backlog unnecessary, not just to flush it.

**Principle: one clock.** NPC health is replicated in the snapshot that already
carries the world and is applied on the same interpolated render tick as the
shot and movement. In normal play there is no per-hit NPC queue at all: the
client shows the health that belongs to the tick it is rendering. The queue and
the disagreement beam remain only as a bounded overflow signal when the client
cannot keep up.

Consequence: Design A (explicit per-tick batch) is no longer the preferred path.
It stays documented as a fallback if the render timeline cannot carry health
(for example if snapshots stop carrying per-actor health). The rest of this
document describes the decided Design B, then the fallback.

## Design decision A (fallback, not preferred): explicit merged batch

The server merges all damage to the same victim during a batch interval into one
record and sends at most one packet per client per interval.

### Record

Two layouts are considered; pick one in review.

| Field | Bits | Notes |
|---|---|---|
| victim id | 32 | actor id (NPC or remote player) |
| spawn generation | 16 | rejects a delayed hit on the next life |
| health after | 16 | signed; clamped 0..max |
| flags | 8 | killed, lethal, local-player, hasPosition |
| attacker id | 32 | who caused it |
| hit tick | 32 | server tick the damage was applied |
| hit count | 8 | merged hits in this interval |
| hit point | 3 × 16 | quantized relative to victim, centimetres |
| weapon/source | 8 | existing enums |

Compact variant (~12 B): drop hit point and hit count, keep victim id,
generation, health after, flags, attacker id, hit tick, source. Position is then
taken from the replica at apply time.

### Merging

- One record per victim per interval. Repeated hits update `healthAfter` to the
  latest value, OR `killed`, increment `hitCount`, and keep the **first** hit
  tick (or last, decide in review) and the attacker of the killing hit.
- A 10-hit burst on one NPC is one record. The client never needs every
  intermediate HP value to present the final result.

### Batching and size

- Batch interval: 2–3 fixed ticks (20–30 Hz). Send only when non-empty.
- Cap: **64 records and 1100 bytes** per packet (safe UDP payload). If a
  client has more, send a second packet or leave the remainder to snapshots
  (decide in review); never fragment.
- Typical combat is far below the cap: only damaged victims are included.
- 99 merged records × 16 B ≈ 1.6 KB, so a full-roster tick needs the cap/split
  rule; normal ticks fit one packet.

### Relevance

- Per client, include victims within a radius (proposal 150 m) and/or inside the
  client's visibility set. Lethal hits may use a larger radius so deaths are
  never silent.
- Outside relevance, snapshots own the health; the client applies them directly.
- The filter is O(damaged victims × clients) per interval, e.g. 99 × 8 = 792
  distance checks per interval, not per frame.

### Client processing

1. Expand the batch once into the existing per-victim pending queue.
2. If the batch has more than a small threshold (proposal 8 records) or any
   queue is at the bound, flush immediately: apply all pending health for all
   victims in one step, spawn **one** effect at the local player, log
   `client.damage.queue-flush` with counts and ages.
3. Otherwise apply each record when the attacker's visual timeline passes the
   hit tick, or when the 120 ms bound expires.
4. Keep the one-effect rule: a beam per flush, never one per NPC.

## Design B (decided direction): single-clock snapshot health

### Model

- Health is authoritative snapshot state and is already carried per actor
  (`SnapshotTransform::health`).
- The client renders remote actors at an interpolated tick:
  `renderTick = newestSnapshotTick - interpolationDelay`.
- Apply health as a step function at `renderTick`: take the newest snapshot at
  or before `renderTick`; when `renderTick` crosses a snapshot tick, apply that
  snapshot's health. One clock with the shot and movement; no per-hit NPC queue
  and no per-hit packet.

### Server

- No new packet. Snapshots keep carrying health.
- Optional diagnostics only: `lastDamageTick` and `lastDamageAttackerId` on
  entities whose health changed, so the client can describe a catch-up. Not
  required for correctness.

### Client

- Apply health at the render tick, in order with position and movement.
- If the client falls behind and must skip snapshots, advance health across the
  skipped ticks in one bounded step (normal render-timeline catch-up), up to
  `maxCatchUpTicks` (proposal 3 ticks / 50 ms). This is not a queue.
- Only if catch-up exceeds the bound (severe stall) snap to the newest health,
  emit one `client.damage.queue-flush` event with the skipped tick count, spawn
  the local disagreement effect, and send one `presentation.overflow.notice`.
  The server validates/rate-limits it and broadcasts one effect so every client
  sees it; the origin client dedupes by event id. Presentation only.
- No pending NPC health queue in the normal path. The existing pending queue
  remains for the local player and as the overflow path.

### Why this removes the flaw

- One clock: health and shot visuals come from the same snapshot/interpolation
  stream, so they cannot drift apart.
- No accumulation: there is nothing to hold, because health is displayed at the
  tick being rendered.
- No extra packets and no per-hit work.

### Failure modes

- Snapshot loss: interpolation already handles gaps; health catches up on the
  next snapshot within the bound.
- Reconnect/hot-swap: reset the health timeline with the interpolation buffers.
- Despawn/respawn: spawn generation gates the health history.

## Ordering and authority rules

- The server applies damage in the fixed tick exactly as today. Presentation
  timing never delays health, death, kill credit, or validation.
- Health is never raised by presentation. A later render tick may only keep or
  lower health, except on respawn (new spawn generation).
- Spawn generation must match. A health history entry from a previous life is
  dropped.
- Health history is monotonic by server tick: `renderTick` never moves backward
  except on reconnect/hot-swap, which resets it.
- If a snapshot for the rendered tick is missing, hold the last known health
  until the next snapshot; do not invent values.
- Reconnect/hot-swap: clear the health timeline and interpolation buffers
  together.
- Leave, new connection, rejection, or session teardown: discard queued
  confirmed-damage presentation for local and remote victims. Emit
  `network.client.damage.queue.cleared` with reason and discarded counts. Do
  not flush prior-session entries after joining; authoritative health comes
  from the new session's snapshots.
- Actor leaves relevance or despawns: drop its health history.

## Performance budgets and evidence

| Metric | Budget |
|---|---|
| extra packets | 0 (Design B) |
| server build | no new work; snapshot already carries health |
| client health step | <= 0.05 ms per frame at 99 NPCs (step only on changed actors) |
| catch-up | <= `maxCatchUpTicks`; one bounded step, no queue growth |
| server tick | >= 99.99 % <= 16.667 ms over 10 minutes |
| client frame | every frame <= 4.167 ms in the controlled window |
| effects | one beam/bass/label per overflow, constant size |

Required evidence in the same pinned run: health-at-render-tick correlation
(snapshot tick vs rendered health), catch-up counts, overflow events, packet and
byte rates, frame percentiles and over-budget count, server tick percentiles,
affected actor counts, and host resources.

## Acceptance

1. Pinned 99-NPC combat run on a quiet host, 10 minutes, one connected client
   with a recorded human/agent count.
2. Normal play: an NPC's displayed health matches the snapshot value for the
   render tick, and the shot visual for that tick; no pending queue and no
   overflow event.
3. Catch-up: a simulated snapshot gap advances health in one bounded step
   within `maxCatchUpTicks`; no frame spike.
4. Severe overflow: one `client.damage.queue-flush` event with the skipped tick
   count, one visible beam/bass/label, then normal behavior.
5. No health regression, no double application, spawn generation respected.
6. Server >= 99.99 % ticks <= 16.667 ms; client every frame <= 4.167 ms, with
   this path's cost reported.
7. Loss/reconnect test: health recovers through snapshots without a stale bar.

## History: attempts and related regressions

What did not work or was rejected:

- **Per-hit confirmed events for every NPC.** Too many packets and per-hit work
  at 99 NPCs; rejected for the 60 Hz / 240 FPS budget.
- **Confirmed events only for player victims.** This is the current state: NPC
  health has no per-hit event, which is why a client-side NPC queue received
  nothing (generation 904 run: 8 kills, 428 projectiles, zero queue events).
- **A 250 ms hold on player health.** Correct in normal play but it accumulates
  and dumps late under a slow frame or a stalled attacker timeline; the bounded
  flush is the current mitigation for the local player.
- **Design A (explicit per-tick batch).** Sound, but it keeps a second damage
  stream. Superseded by Design B (single clock).

What works now:

- NPC health is already replicated in snapshots (`SnapshotTransform::health`),
  and the client already has an interpolation/render timeline.
- The local-player bounded queue, the overflow effect, and the
  `client.damage.queue-flush` evidence exist (generations 900/904) and can be
  reused for the overflow path.

Related evidence/issues: `issue-7451c3a8f6bb` (client-visible damage vs
authority), `issue-8bfc1ca56222` (Horde 60 Hz / 240 FPS), and the
`docs/changelog/2026-11-29/20261129_damage-queue-flush-and-perf-execution.md`
record.

## Open decisions

Resolved 2026-11-29:

1. Design B direction (single clock, snapshot health at the render tick; no
   per-hit NPC queue). Design A is a documented fallback only.
2. `maxCatchUpTicks` = **3 ticks / 50 ms**; beyond it, snap to newest health and
   emit the overflow signal. Catch-up is across the render tick only.
3. Health step semantics: apply the snapshot at or before `renderTick`; exact
   tick compare lives in the interpolation owner.
4. Local player health keeps the existing confirmed-event queue for the first
   implementation; unify later.
5. Omit extra per-entity diagnostic fields; snapshots carry health only.
6. Overflow effect: **broadcast to everyone** (origin notice, server validate +
   rate-limit, one broadcast; presentation only; one beam bundle).
7. Keep NPC health in the snapshot for all actors for now; snapshot relevance
   gating is a `networking.md` decision.
8. Missing snapshot tick history: hold last health, then apply the next
   snapshot; no invented values.

Remaining: none blocking. The implementation may add a bounded debug field only
if a mismatch cannot be diagnosed otherwise.


## Review checklist (read/agree before implementation)

- `contact-authority.md`: one damage path; event publication must stay in the
  shared owner, not a new weapon-specific path.
- `networking.md` and `network-event-contract.md`: event envelope, snapshot
  ownership, rate/cardinality rules.
- `performance.md` and `performance/culling-and-work-avoidance.md`: budgets,
  evidence format, no per-frame work.
- Code: snapshot build/apply (health field and interpolation buffers),
  `server-damage.cpp` (`applyActorDamage`), `multiplayer-interpolation.cpp`
  (render tick, `mpVisualTimelineReady`), `multiplayer-reconcile.cpp` (local
  queue/overflow effect), `pending-victim-damage.*` (overflow only),
  `disagreement-visuals.*`, `packet-combat.h` (diagnostic fields only, if any).
- Existing disagreement event/rate-limit owner: reuse it for the overflow
  broadcast; do not create a second disagreement channel.

## Migration phases (after the spec is agreed)

1. **Spec review**: resolve the remaining open decisions; update this document.
2. **Health-at-render-tick**: apply snapshot health at the interpolated render
   tick in the existing interpolation owner; no new packet, no queue.
3. **Bounded catch-up**: skip/catch-up rule and `maxCatchUpTicks`; evidence
   counters.
4. **Overflow signal**: reuse the existing flush event/effect only when the
   catch-up bound is exceeded; one effect.
5. **Evidence**: pinned runs, budgets, health-vs-shot correlation, overflow and
   visual acceptance.
6. **Unify (optional)**: move the local player's health onto the same timeline
   and retire the confirmed-event queue if it is no longer needed.

Each phase must keep the tree buildable, leave authority untouched, and carry
its own measurements.

## Decision log

### 2026-11-29 — Design B direction
Decision: single-clock snapshot health; NPC health is applied on the
interpolated render tick. No per-hit NPC queue; the queue/flush becomes the
bounded overflow signal only.
Rationale: two clocks (health vs shot visuals) cause the pile-up; removing the
second stream removes the need for the queue.
Evidence/context: `ctx-4a262c8f2bac`; `issue-7451c3a8f6bb`.

### 2026-11-29 — Events first and magic wand
Decision: specs must state the bounded good/bad events and accuracy indicators
before design details; a 1:1 implementation with all good events and no bad
events must produce the observed behavior, otherwise the spec is wrong.
Rationale: events are the proof that the spec is implemented; chat is
transient.
Evidence/context: `ctx-ebbc92ed361c`; `AGENTS.md` gate 0e;
`docs/specs/README.md`; `docs/workflows/spec-first.md`.

### 2026-11-29 — Overflow broadcast decided
Decision: the overflow beam is broadcast to everyone: origin client sends one
bounded notice, server validates and rate-limits it, then broadcasts one effect
event. One beam bundle per accepted flush; presentation only.
Rationale: user chose a shared signal over a local-only effect.
Evidence/context: user question-box answers 2026-11-29;
`presentation-authority-boundary.md`; `issue-7451c3a8f6bb`.

### 2026-11-30 — Remaining decisions settled (question box)
Decision: maxCatchUpTicks 3 ticks / 50 ms; health applied from the snapshot at
or before the render tick; local player keeps the existing queue for now; omit
extra per-entity diagnostics; keep NPC health in all snapshots; hold last health
when tick history is missing.
Rationale: user chose the recommended options for all six.
Evidence/context: user question-box answers 2026-11-30;
`issue-7451c3a8f6bb`.

### 2026-11-30 — Reaffirm no normal damage backlog

Decision: preserve the single-clock snapshot-health direction; ordinary damage
must become visible on its intended timeline rather than accumulating for a
later batch/flush. The existing bounded overflow path remains an exceptional
failure signal, not the normal damage path. Correlate client-visible shot,
server acceptance, health change, and any overflow event before changing the
contract.
Rationale: delayed all-at-once damage and a visual rocket firing without an
accepted server shot are user-visible disagreements, not acceptable smoothing.
Evidence/context: `ctx-ac600809297f`; `issue-7451c3a8f6bb`.
