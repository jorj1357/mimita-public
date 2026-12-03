# Peer authority: serverless, tickless, projection-space networking

Status: DRAFT — for review. No implementation is authorized.
Owner: networking (proposed).
Companions:
`docs/specs/networking/networking.md`,
`docs/specs/networking/contact-authority.md`,
`docs/specs/networking/presentation-authority-boundary.md`,
`docs/specs/networking/network-event-contract.md`,
`docs/specs/architecture/nodes-and-connections.md`,
`docs/specs/simulation/time-and-ordering.md`,
`docs/specs/simulation/unified-substrate.md`,
`docs/specs/performance/performance.md`.

## Purpose

Define a networking contract in which there is:

- **no global tick rate** — time is causal event order, and the tick is only a
  local integration/rendering boundary;
- **no central server** — authority is a role distributed by per-fact ownership;
- **no fundamental dimensions** — spatial coordinates are a projection of facts,
  and 2D/3D/N-D are views;
- **one thing** — an append-only owned-fact log plus local rules and
  projections, from which movement, rendering, damage, packets, and the world
  emerge.

The target behavior: two or more peers see each other move smoothly, agree on
contested outcomes, survive partitions and ownership handoff, and replay the
same macro outcome from the merged fact log, with no dedicated server and no
global simulation clock.

This spec does not authorize an engine rewrite. It defines a target contract and
a migration path that must respect the existing owners.

## Scope / does not

In scope:

- the owned-fact log and its event schema;
- the ownership law, ownership epochs, and handoff;
- causal time, ordering, stability, and replay;
- client-authoritative movement and remote interpolation;
- the claim/adjudicate protocol for contested facts (contacts, damage, deaths,
  objective state);
- projection space (dimension-agnostic spatial facts);
- relevance, N-peer scaling, partitions, healing;
- security tiers and privileged facts (admin powers);
- transport-agnostic peer discovery/relay roles.

Does not own / does not authorize:

- replacing the ECS, physics, collision, packet, or dev-loop owners;
- the shipping server-authoritative 60 Hz path; this is a parallel research
  branch until a phase is proven and approved;
- anti-cheat enforcement beyond the declared tiers;
- production deployment, protocol/ABI changes, or shared-authority changes
  without a separate reviewed plan.

## Spec as a magic wand

This spec states desired behavior and the events that prove it. Engineering
chooses the mechanism. If the spec is implemented 1:1, every good event is seen
with the expected fields, no bad event appears outside a defined failure path,
and the behavior is observed and felt. If that is untrue, this spec is wrong and
must be amended.

## Evidence contract

Events are bounded: change-edge, sampled, or 1 Hz aggregate. They use the common
envelope in `network-event-contract.md`.

### Good events

| Event | When | Required fields | Proves |
|---|---|---|---|
| `peer.log.append` | a local fact is authored (sampled + change-edge) | origin_peer, origin_seq, entity, fact_kind, causal_clock | a fact entered the log deterministically |
| `peer.event.received` | a remote fact arrives (sampled) | origin_peer, origin_seq, bytes, transit_ms | replication is flowing |
| `peer.event.applied` | a remote fact is applied in causal order | origin_peer, origin_seq, entity, applied_clock | replicas converge |
| `peer.event.buffered` | a fact arrives ahead of its cause | origin_peer, origin_seq, missing_cause | out-of-order is handled, not dropped |
| `peer.owner.assigned` | an entity gets an owner | entity, owner, epoch, reason | ownership is explicit |
| `peer.owner.transfer` | ownership moves | entity, from, to, old_epoch, new_epoch | handoff is atomic and ordered |
| `peer.claim.emitted` | a peer claims a contested outcome | claim_id, claimant, target, kind, evidence | a non-authoritative claim exists |
| `peer.claim.adjudicated` | the target owner decides | claim_id, verdict, reason, resulting_facts | contested facts resolve without a server |
| `peer.interp.sample` | a remote entity is interpolated (sampled 1 Hz) | entity, from_seq, to_seq, delay_ms, error_m | remote motion is smooth and bounded |
| `peer.relevance.update` | a peer's interest set changes | peer, added, removed, bytes_saved | replication is relevance-gated |
| `peer.partition.detected` | a peer stops hearing another | peer, silent_ms, threshold_ms | partitions are visible |
| `peer.partition.healed` | logs merge after a partition | peers, merged_events, conflicts, resolution | healing is safe |
| `peer.replay.digest` | a replay checkpoint is taken | log_digest, state_digest, tick_hint | the log reproduces state |
| `peer.privileged.adjudicated` | a privileged claim is decided | actor, target, action, capability, verdict | admin powers follow the same law |

### Bad events

| Event | When | Fields | Means |
|---|---|---|---|
| `peer.owner.conflict` | two writers claim one entity at one epoch | entity, epoch, writers | split-brain write |
| `peer.owner.split_brain` | ownership itself forks | entity, epochs, peers | handoff failed |
| `peer.desync` | replica digest mismatch at a stable point | entity, expected, observed | replicas diverged |
| `peer.clock.skew_exceeded` | logical clocks imply an impossible gap | peers, skew_ms, bound_ms | ordering assumptions broken |
| `peer.event.unordered` | an event cannot be ordered within the window | origin_peer, origin_seq, waited_ms | causal buffer overflow |
| `peer.adjudication.late` | a claim is not decided within the deadline | claim_id, waited_ms, deadline_ms | contested fact stalled |
| `peer.adjudication.missing` | no owner exists for a claimed target | claim_id, target | authority gap |
| `peer.interp.extrapolation_exceeded` | remote motion extrapolates past the bound | entity, gap_ms, bound_ms | visual pop / stale replica |
| `peer.relevance.overflow` | interest set or bandwidth exceeds budget | peer, bytes, budget | replication too chatty |
| `peer.privileged.rejected` | a privileged claim lacks capability/authority | actor, action, reason | admin abuse or misconfig |
| `peer.replay.diverged` | replay digest mismatch | expected, observed | non-reproducible history |

### Accuracy indicators

- Ownership conflict rate **0**; split-brain **0** at causal stability.
- Replica digest match **100 %** once a fact is causally stable.
- Interpolation: delay within the configured buffer; positional error below the
  configured tolerance; extrapolation never exceeds the bound.
- Adjudication: **100 %** of valid claims decided within the deadline; every
  rejection carries a stable reason.
- Replay: **100 %** digest match for pinned logs.
- Bandwidth: per-peer bytes within budget; relevance-culled entities produce no
  replication.

## Current state (facts)

- The shipping game is the opposite of this spec: a central `server.cpp`, fixed
  60 Hz authoritative simulation, and UDP snapshots
  (`src/network/server.cpp`, `src/network/snapshot-chunks.*`,
  `src/network/simulation-constants.h`).
- Peer transport already exists: UDP and ICE
  (`src/network/udp-transport.*`, `src/network/server-ice.*`).
- Contact/damage authority already treats the server as a referee rather than a
  second shooter, with client prediction (`contact-authority.md`).
- Visual presentation is already moving client-side
  (`presentation-authority-boundary.md`).
- Space and time are already specified as projections of facts
  (`nodes-and-connections.md`, `time-and-ordering.md` T3/T4).
- `unified-substrate.md` defines the substrate and emergence ladder this spec
  applies to networking.
- No `peer-*` networking module exists yet.

## Terms

- **Fact**: an immutable event in the owned-fact log.
- **Owned-fact log**: the append-only, per-peer log of facts, merged by causal
  order.
- **Owner**: the peer that is the sole writer of an entity's authoritative
  facts.
- **Epoch**: a monotonic ownership generation; stale-epoch writes are rejected.
- **Claim**: a non-authoritative assertion about a contested fact (a hit, a
  death, an objective).
- **Adjudication**: the owner's authoritative decision on a claim.
- **Causal clock**: a vector clock plus a per-origin sequence; used for ordering
  and conflict detection, never wall time.
- **Causally stable**: an event that no future event can precede.
- **Interpolation**: rendering a remote entity between two known samples.
- **Projection space**: the mapping from spatial facts to a chosen metric space
  (2D/3D/N-D) for a view.
- **Privileged fact**: an admin-class fact gated by capability.

## Design

### The one substrate: the owned-fact log

Every peer keeps an append-only log. A fact is:

```text
fact
  event_id        content-addressed id
  origin_peer     author peer id
  origin_seq      per-origin monotonic sequence
  causal_clock    vector clock {peer -> counter}
  entity          owning entity id (or null for peer/system facts)
  fact_kind       transform | health | inventory | ownership | claim |
                  adjudication | relevance | privileged | lifecycle
  epoch           ownership epoch the fact assumes
  payload         typed data
  provenance      source, confidence, signature (per tier)
  parents         event ids this fact causally follows
```

Rules:

- The log is the only source of truth; snapshots are projections of the log at a
  causal cut.
- A fact is immutable; corrections are new facts, never edits.
- The merged log is deterministic: same facts, same order, same state.

### Ownership law

- Every entity has exactly one owner at any epoch.
- **Only the owner writes authoritative facts** for that entity (transform,
  health, inventory, held action).
- Other peers hold read-only replicas and may emit **claims**, never writes.
- **You own your own body.** In a duel, each peer owns its own actor. Attackers
  claim; the victim's owner adjudicates.
- Ownership of world objects, projectiles, vehicles, and NPCs follows the same
  law; a peer or a delegated role may own them.

This replaces the central server with distributed authority without removing
authority.

### Ownership epochs and handoff

- Each entity carries a monotonic `epoch`.
- A write carries the epoch it assumes; a stale-epoch write is rejected and
  logged.
- Handoff is an `ownership` fact with `{entity, from, to, old_epoch, new_epoch}`.
- The new owner may write only after the handoff is causally stable (or after
  the tier's transfer rule completes).
- Split-brain (two owners at one epoch) is resolved by the tier's rule:
  - T0: lowest `origin_peer` id wins deterministically;
  - T1+: the signed handoff with the greater epoch wins, ties by content hash;
  - T3+: 2f+1 quorum confirms the transfer; the losing epoch's writes are
    quarantined and replayed as claims.
- A quarantined write is never silently dropped; it becomes a claim with
  provenance.

### Causal time (no global tick)

- No global wall-clock tick. Each peer integrates its own entities locally and
  samples facts.
- Ordering is by `causal_clock` + `origin_seq`, not by a shared tick.
- **Causally stable** means no future fact can precede the event; replicas may
  be compared for equality only at stable cuts.
- Wall time is used for liveness only: timeouts, keepalive, and interpolation
  delay. It never orders gameplay facts.
- A "tick" is a local batch boundary for integration, sampling, or rendering; it
  is a projection/quality knob, not simulation truth.

### Movement and interpolation

- The owner integrates its own actor locally (fixed or adaptive substep for
  stability) and emits `transform` samples at a configured **sample rate**. The
  sample rate is a bandwidth/quality choice, not a global tick.
- Each sample carries `origin_seq`, `causal_clock`, position/orientation in the
  fact's `spatial` attribute (any dimension), and velocity.
- A remote replica **interpolates** between the last two samples, delayed by a
  configured interpolation buffer to absorb jitter.
- If samples are sparse, it extrapolates with a bounded horizon, then holds the
  last sample; exceeding the bound fires `peer.interp.extrapolation_exceeded`.
- No client ever writes another peer's transform; a remote correction is a new
  fact from the owner, applied as a smooth blend, never a hard snap.

### Contested facts: claim and adjudicate

- Any peer may emit a `claim` with evidence: attacker/victim, weapon/action,
  poses at a declared causal time, and the correlation id.
- The **owner of the affected entity adjudicates**: emits an `adjudication` with
  `accept | reject | correct`, a stable reason, and the resulting facts (damage,
  death, knockback, objective change).
- Adjudication is authoritative because it comes from the owner.
- A claim is never authoritative; a visual prediction is never authoritative.
- Late but plausible claims are accepted within a declared causal window;
  impossible claims are rejected with a reason.
- If no owner exists (authority gap), `peer.adjudication.missing` fires and the
  entity is frozen until ownership is assigned.

### Projection space (no fundamental dimensions)

- Spatial facts are relations/attributes, not axes. A fact may declare
  `spatial: {dim: N, ...}`.
- A **projection** maps spatial facts to a chosen metric space for a view
  (2D board, 3D scene, N-D visualization).
- Collision, culling, and gameplay queries run in the projection's metric, not
  in a fundamental coordinate system.
- `Transform` in hot systems is a **materialized projection cache**, derived
  from spatial facts, never a competing source of truth.
- Switching projection changes presentation only; it never mutates facts.

### Relevance and N-peer scaling

- Each peer declares a **relevance set**: the entities/facts it needs.
- Replication is gated by relevance (ownership, distance/visibility in the
  projection, explicit subscription).
- The relevance set is itself a fact with provenance.
- Scaling target: from 2 peers to a mesh; interest management keeps bandwidth
  bounded as peers grow.
- A **relay/supernode** is a role, not an authority: it forwards facts and can
  help with NAT, but it does not decide gameplay unless explicitly promoted to
  a referee tier.

### Partition and healing

- A peer that stops hearing another for a threshold emits
  `peer.partition.detected`.
- During a partition, each side continues with the owners it can reach;
  unreachable entities are frozen (not guessed).
- On heal, logs merge by causal order. Concurrent authoritative writes cannot
  exist because only owners write; conflicting ownership is resolved by the
  tier's transfer rule.
- Quarantined writes become claims and are replayed through adjudication.
- `peer.partition.healed` records merged events, conflicts, and resolution.

### Determinism and replay

- The merged fact log plus the ownership/adjudication decisions is the replay
  source.
- Replaying the log reproduces the same macro outcome; a mismatch fires
  `peer.replay.diverged`.
- Visual interpolation is deterministic given the log and interpolation policy.
- A replay checkpoint records `log_digest` and `state_digest`.

### Security tiers (capability ladder)

The spec defines the hooks; implementation selects a tier per deployment.

| Tier | Name | Authority rule | Threat model |
|---|---|---|---|
| T0 | Trusted peers | owner self-adjudicates; unsigned | friends, LAN, cooperative |
| T1 | Signed facts | every fact signed; tamper-evident log | casual cheating, log forgery |
| T2 | Witness quorum | adjudications co-signed by k-of-n witnesses | collusion of one peer |
| T3 | Byzantine quorum | deterministic adjudication + 2f+1 transfer | faulty/malicious minority |
| T4 | Open network | T3 + reputation/stake/slashing + replay audits | open, adversarial |

A deployment may start at T0 and raise the tier without changing the fact model;
the fact schema already carries signatures and provenance.

### Privileged facts (admin powers)

- `teleport`, `telekinesis`, spawn, mass-edit, and time-scale are **privileged
  claims**, not special code paths.
- A privileged claim carries `{actor, target, action, args, capability}`.
- The target's owner (or an authority role for world facts) adjudicates; the
  capability must be valid for the tier.
- Accepted privileged claims produce ordinary facts, so they replicate, replay,
  and project like everything else.
- Rejected claims fire `peer.privileged.rejected` with a reason.

### Transport and relay

- The fact exchange is transport-agnostic: UDP, ICE, WebRTC, or a relay.
- Direct peer transport is preferred; a relay is used when NAT traversal fails.
- A relay forwards facts and never rewrites them; any rewrite invalidates the
  content-addressed id.
- Discovery is out of scope for the first phase; loopback/LAN is enough to prove
  the contract.

### What replaces the server

| Server function | Replacement |
|---|---|
| authoritative simulation step | per-owner local integration |
| global snapshot | causal fact exchange + interpolation |
| damage adjudication | victim-owner adjudication |
| spawn/join | `lifecycle` fact + ownership assignment |
| anti-cheat referee | security tier (T1–T4) |
| match rules | gamemode facts owned by an authority role or agreed rule set |

## Ordering / authority / ownership rules

- Only owners write authoritative facts; everyone else claims.
- Causal order is derived from vector clocks and per-origin sequence; wall time
  is liveness only.
- A fact is immutable; corrections are new facts.
- Replicas are compared only at causally stable cuts.
- A projection never mutates facts.
- A relay never rewrites facts.
- A tier may add signatures/quorum but may not change the fact model.

## Failure modes

| Failure | Detection | Recovery |
|---|---|---|
| Split-brain write | `peer.owner.conflict` | reject stale epoch, quarantine, resolve by tier |
| Ownership fork | `peer.owner.split_brain` | tier transfer rule; quarantine losing epoch |
| Replica divergence | `peer.desync` | replay from last stable cut |
| Clock skew | `peer.clock.skew_exceeded` | widen buffer, re-sync, never trust wall order |
| Causal buffer overflow | `peer.event.unordered` | widen window or drop with provenance |
| Stalled adjudication | `peer.adjudication.late` | escalate to tier referee or freeze entity |
| Missing authority | `peer.adjudication.missing` | assign owner; freeze until then |
| Extrapolation overrun | `peer.interp.extrapolation_exceeded` | hold last sample, request resend |
| Relevance overflow | `peer.relevance.overflow` | shrink interest set, lower sample rate |
| Privileged abuse | `peer.privileged.rejected` | reject, log, rate-limit |
| Replay divergence | `peer.replay.diverged` | quarantine the divergent rule/fact |

## Performance budgets and evidence

- Per-peer replication + interpolation work stays within the client presentation
  budget (see `presentation-authority-boundary.md`; default 1.0 ms/frame share).
- Per-peer bandwidth is bounded by the relevance set and sample rate; defaults
  are set per tier and measured.
- No global tick budget exists; each peer measures its own integration, sample,
  and interpolation cost.
- Measurement: `devscripts/measure-events.py` over pinned runs; the persisted
  report is the durable evidence.
- A tier that exceeds budget is demoted until it meets budget.

## Acceptance

The spec is implemented when, for each migration phase, pinned runtime evidence
shows:

- two peers each see the other's actor move smoothly with no hard snaps;
- every authoritative write comes from the current owner; owner conflicts are 0;
- a claim is adjudicated by the target owner with a stable reason;
- replicas match at causally stable cuts;
- partition and heal preserve the merged log with no silent loss;
- replay from the merged log reproduces the same macro outcome;
- privileged facts follow the same ownership/adjudication law.

A phase that compiles but has no journal evidence is not accepted.

## History: attempts and related regressions

- **Rejected: a global tick as truth.** It couples gameplay to a clock and
  cannot survive variable latency; causal order is the agreed alternative.
- **Rejected: a central server as the only authority.** It contradicts the
  "no server" target; per-fact ownership is the agreed alternative.
- **Rejected: coordinates as truth.** It prevents dimension-agnostic views;
  projection space is the agreed alternative.
- **Rejected: client writes to remote actors.** It creates divergent state;
  claims plus owner adjudication is the agreed alternative.
- **Related:** `contact-authority.md` (server-as-referee, client prediction),
  `presentation-authority-boundary.md` (client-owned visuals),
  `networking.md` (snapshot/envelope), `time-and-ordering.md` (event order).

## Open decisions

1. **Clock representation:** vector clock vs Lamport + per-origin sequence.
   Decide before P1.
2. **Interpolation policy:** buffer size, extrapolation horizon, correction
   blend. Decide before P1.
3. **Handoff protocol:** epoch-only vs tier consensus. Decide before P4.
4. **Adjudication deadline and late-claim window.** Decide before P3.
5. **Signature scheme and key distribution** for T1+. Decide before P6.
6. **Relay authority:** forward-only vs optional referee. Decide before P7.
7. **Relevance metric** (distance/visibility/subscription). Decide before P5.
8. **Privileged capability model** and audit. Decide before P8.

These open decisions block calling the spec `AGREED`, not reading it or
implementing a later phase.

## Review checklist

- `networking.md` and `network-event-contract.md` — envelope, rates, snapshot
  ownership.
- `contact-authority.md` — the referee/claim model this extends.
- `presentation-authority-boundary.md` — client-owned visuals and budget.
- `nodes-and-connections.md` — space/time as projections.
- `time-and-ordering.md` — event order, T3/T4.
- `unified-substrate.md` — the substrate and ladder.
- `performance.md` — client/server budgets.
- `AGENTS.md` gates 0, 0b, 0e — build authority, coordination, spec-first.
- Code: `src/network/udp-transport.*`, `src/network/server-ice.*`,
  `src/network/schema/`, `src/network/server.cpp` (the path this spec
  eventually replaces only after a proven phase).

## Migration phases

Each phase is independently buildable and provable. No phase starts before the
previous phase's acceptance evidence exists, and no phase touches the shipping
60 Hz path without a separate reviewed approval.

- **P0 — Spec agreed.** Resolve the open decisions that block P1. No code.
- **P1 — Two-peer loopback.** Ownership assignment, fact log, pose exchange,
  causal ordering, interpolation. Prove both peers see each other move.
- **P2 — Projection render.** Render both actors from the spatial projection;
  prove a 3D view and a 2D/N-D view share the same facts.
- **P3 — Claim/adjudicate.** A hit claim adjudicated by the victim's owner;
  prove acceptance and rejection with reasons.
- **P4 — Handoff and partition.** Ownership transfer, split-brain prevention,
  partition detect/heal, merged-log replay.
- **P5 — Relevance and N peers.** Interest sets and bandwidth bounds with 4+
  peers.
- **P6 — Signed facts.** T1 tamper-evident log; verify signatures.
- **P7 — Relay/referee.** NAT relay role and optional referee tier.
- **P8 — Privileged facts.** Teleport, telekinesis, spawn, mass-edit as
  adjudicated privileged claims.

## Decision log

### 2026-12-02 — Fully serverless ownership
Decision: authority is distributed by per-fact ownership; the owner is the only
writer of an entity's authoritative facts; attackers claim and victims
adjudicate.
Rationale: it removes the dedicated server without removing authority, and it is
consistent with the client-trusting referee direction in `contact-authority.md`.
Evidence/context: user selection this session.
Agreed by: user (pending owner review).

### 2026-12-02 — Client-authoritative movement plus interpolation
Decision: each peer integrates its own actor and samples it; observers
interpolate remote motion with a bounded buffer; no global simulation tick.
Rationale: it is the simplest model that makes two clients see each other move
smoothly without a server or a shared clock.
Evidence/context: user selection this session.
Agreed by: user (pending owner review).

### 2026-12-02 — Spec-only, maximum-scope target
Decision: this phase writes only the spec; it defines the full capability ladder
(T0–T4) and all phases, with no implementation authorized.
Rationale: gate 0e requires an agreed spec before multi-pass, cross-owner work;
the target is stated as powerfully as possible without authorizing unproven
phases.
Evidence/context: user request this session.
Agreed by: user.
