# NPC brain and server tick contract

Status: normative. Gate: `AGENTS.md` section 0e. Owner lane:
`npc-server-perf`. Companion specs:
[npc behavior](npc-behavior.md),
[server tick budget](../performance/server-tick-budget.md),
[actor presets](../actor-presets/actor-presets.md).

## Purpose

Define one shared actor decision boundary (`NpcBrain`) and one reconciled NPC
timing family so the provider of NPC decisions and the server fixed tick can
both be measured against the same numbers. The desired behavior is: any actor
controller may select the NPC brain, the brain returns an `ActorIntent`, the
shared execution path still owns physics/weapons/network, and the dedicated
server produces at least 59 fixed ticks per wall second with the NPC phase inside
the tick budget.

## Scope

In scope: the brain decision boundary and its persistent state, the NPC
sub-phase window, the think budget, and the server NPC tick cost.

Out of scope: client rendering, movement/collision formulas, damage formulas,
and the payload behavior policy (owned by the payload NPC lane).

## Rules

### R-NPC-BRAIN-01 - One shared decision boundary

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | all actors that select an NPC controller | npc-server-perf; `src/npc/npc-brain.h`, `src/npc/npc-brain.cpp` | - | 2026-12-06 |

An actor controller supplies a read-only `ActorView`, a `Perception` snapshot,
the group `Objective`, and a `WorldQuery`, and receives an `ActorIntent` from
`NpcBrain::decide`. The brain MUST own the intent and facing transition and MUST
NOT write authoritative physics, weapon, damage, or network state. NPC, player,
replica, and replay controllers MUST use the same `ActorIntent` adapter to reach
the execution path; a controller MUST NOT duplicate the intent-to-input
translation.

Numbers: `aimAtTargetMin`, `aimAtTargetMax`, `faceMovementMin`,
`faceMovementMax`, `turnSpeed` (`config/npc-difficulty.json`).

Good events: `npc.server-phase-window` with `actor_updates > 0` on a server
tick; `server.tick.rate` with `hz >= 59`.
Bad events: `npc.slow-update` for a single actor over the fixed-tick budget;
`server.tick.catchup` with `dropped_steps > 0`.
Falsifier: an actor controller that writes body position, health, or a weapon
result directly instead of returning an `ActorIntent`.

### R-NPC-TICK-WINDOW-01 - One reconciled NPC timing family

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | dedicated and listen server NPC simulation | npc-server-perf; `src/network/server-npcs.cpp`, `src/npc/npc.cpp` | - | 2026-12-06 |

The NPC tick owner MUST emit one one-second window as two views of the same
drained data: `npc.server-phase-window` reports the whole NPC simulation
(`npc_sim_ms`), the server decision loop (`npc_ai_ms`), the summed per-actor
update cost (`actor_update_ms`), the non-actor stages (pair, respawn, rebuild,
ground clamp, recovery, prelude), and an explicit `other_ms` remainder;
`npc.phase-window` reports the per-actor sub-phases for the same window. Known
stages plus `other_ms` MUST equal `npc_sim_ms`; both views MUST carry the same
`window_ticks` and `reconciles=true` when the remainder is within tolerance.
Neither view MAY be produced from an independent timer.

Numbers: `-` (the reconciliation tolerance is the fixed 0.5 ms window
remainder reported by the event).
Good events: `npc.server-phase-window` with `reconciles=true`,
`actor_updates > 0`, and all stage fields present; `npc.phase-window` with the
same `window_ticks` and `npc_sim_ms`.
Bad events: either view with `reconciles=false`; two views whose
`window_ticks` or `npc_sim_ms` differ over the same range; `npc.tick-cost`
without the `window_*` fields.
Falsifier: two one-second windows whose `npc_sim_ms` and actor `total_ms`
disagree by more than 0.5 ms over the same tick range.

### R-NPC-SERVER-60HZ-01 - Fixed-tick production gate

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | server fixed tick with NPC actors | npc-server-perf; `src/network/server.cpp`, `src/network/server-npcs.cpp` | - | 2026-12-06 |

The server MUST produce at least 59 fixed ticks per wall second on the
representative 24-actor payload scene (`mimita-pipes`, 23 NPCs plus one client)
and the NPC phase MUST stay inside the per-tick think budget. A single produced
tick over 16.667 ms is a budget miss to instrument, not a pass; catch-up MUST
stay capped at one produced step per outer loop.

Numbers: `-` (the 10 ms tick target, 4 ms core reserve, and 6 ms think pool
are fixed constants in `src/network/server-npcs.cpp` and are reported by
`npc.budget.window`).
Good events: `server.tick.rate` with `hz >= 59`, `npc.phase-window` with
`npc_sim_ms` under the per-tick NPC budget, `server.tick.catchup` absent.
Bad events: `server.tick.catchup` with `dropped_steps > 0`; `npc.tick-cost`
above 50 ms; `npc.budget.window` with `deferred > 0` for authoritative actors.
Falsifier: a 24-actor payload run whose `server.tick.rate` stays below 59 Hz
while every emitted window reports `reconciles=true`.

### R-NPC-RELEVANCE-01 - Per-actor relevance cadence

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | server NPC simulation | npc-server-perf; `src/npc/npc.cpp`, `src/npc/npc-navigator.cpp` | - | 2026-12-06 |

The server MUST classify each living actor into a relevance tier and simulate it
at that tier's cadence. Hot actors (near a human player, in combat, recently
damaged, or contesting the group objective) MUST run full authoritative
movement, collision, and damage at 60 Hz. Warm actors MAY run AI at a reduced
cadence with cheap collision. Cold actors (outside the wake radius, not in
combat) MUST run AI and collision at 1-2 Hz but MUST advance along their cached
path every tick so snapshots stay smooth. Path advance MUST use the planar speed
of the last full update, clamped to 1.0-12.0 m/s, so warm/cold actors cover the
same distance as a hot actor and a standing actor stays standing. Non-hot full
updates MUST be staggered by actor id so a cadence boundary never lands every
warm or cold actor on the same tick. A cold actor
MUST NOT deal damage; damage, player proximity, an objective change, or route
end MUST wake it before it can interact. A wake MUST blend from the path
position, never teleport a visible actor.

Numbers: `hot_radius_m` (60), `warm_radius_m` (150), `wake_radius_m` (75),
`warm_hz` (15), `cold_hz` (1.5) in `config/npc-lod.json`; path advance speed
1.0-12.0 m/s from the last full update. The navigation budgets are code
constants in `src/npc/npc-navigator.cpp`: 2.0 ms whole plan, 8 fan samples,
3 probes, 12 m candidate radius.
Good events: `npc.lod.window` with hot/warm/cold counts and updates per second;
`server.world-phase-window` with `npc_sim_ms` inside the tick budget.
Bad events: a cold actor damages a player; a hot actor misses a 60 Hz
collision; `npc.slow-update` on a hot actor; a cold actor moves faster than
12 m/s or drifts while standing; one tick carrying the full-update cost of
every warm actor.
Falsifier: a cold actor lands a hit before waking.

### R-NPC-NAV-01 - Event-driven, bounded navigation

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | server NPC local navigation | npc-server-perf; `src/npc/npc.cpp`, `src/npc/npc-navigator.cpp` | - | 2026-12-06 |

The local direction fan MUST NOT run every decision tick. It MUST run only when
the committed route or direction is blocked, or the actor is stuck, and MUST be
bounded by a fixed per-tick budget: a capped number of sample directions, a
capped number of probes per sample, and ray probes that reject candidates
outside the ray AABB. If the budget is exhausted, the search MUST keep its
best-so-far and continue on a later tick. It MUST NOT block movement, collision,
damage, or the fixed tick. The local route plan (surface grid + A*) MUST also be
bounded by the same per-tick budget; an over-budget plan MUST keep the last
route and retry later rather than completing on the tick. The chosen direction
MUST be held for a short commitment window and reused until blocked.

Numbers: 2.0 ms whole-plan budget, 8 fan samples, 3 probes per sample, and a
12 m candidate radius, all code constants in
`src/npc/npc-navigator.cpp`; plus the existing candidateDistanceMeters and
wallCastDistance navigation settings.
Good events: `npc.nav-budget` with `samples_run`, `probes_run`, `candidates`,
`max_ms`, `slices`, `deferred_this_tick`; `npc.nav.budget-exhausted` for an
over-budget route plan; `npc.phase-window` navigator inside budget.
Bad events: `npc.slow-update` with `navigator_ms` or `decision_nav_ms` over the
budget; a direction fan run on every think.
Falsifier: any single actor navigation step exceeds `nav_budget_ms`.

### R-NPC-COLLISION-01 - Batched actor broadphase

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | server NPC collision | npc-server-perf; `src/npc/npc.cpp`, `src/network/server-npcs.cpp` | - | 2026-12-06 |

A single per-tick actor broadphase pass SHOULD gather candidate triangles for
all actors, cache per-cell lists per geometry revision, and share them across
actors; the narrowphase stays per actor. Numbers: proposed:
`broadphase_batch`, `broadphase_cache_revision`. Good events:
`npc.collision.window` with `broadphase_queries`, `cache_hits`,
`narrowphase_count`. Bad events: per-actor full-chunk rescans over budget.
Falsifier: broadphase query count scales with actors instead of cells.

### R-SERVER-PROJECTILE-01 — Pass-through projectile fast path

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | server projectile simulation | npc-server-perf; `src/combat/projectile-simulation.cpp`, `src/network/server-projectiles.cpp` | - | 2026-12-19 |

A projectile that passes through world geometry and actors (no bounce, no
collision) MUST NOT run the exact world or entity triangle narrowphase. It
MUST still run the actor capsule pass-through test for damage and MUST get a
cheap wall-decay signal. Actor capsule candidates SHOULD be built once per tick
and reused by every projectile step. Non-pass-through projectiles MUST keep the
exact narrowphase.

Numbers: `-` (the predicate is `passThroughWorld` + `passThroughActors` +
`maxBounceCount == 0`; the per-tick step cap is in
`src/network/server-projectiles.cpp`).
Good events: `server.world-phase-window` with `projectiles_ms` under the
per-tick budget; `server.projectile.tick-cost` with
`pass_through_fast_path > 0`.
Bad events: lost actor pass-through damage; `server.world-phase-window` with
`projectiles_ms` over budget.
Falsifier: an actor pass-through hit disappears after the fast path.

## Decision log

- 2026-12-19: Raised the bounded per-tick projectile simulation step cap from
  12 to 256 in `src/network/server-projectiles.cpp` for Set 36 direct bullets
  (issue `issue-1c71e7c4bbfa`; run `20261219_184054`). A single 15-pellet NPC
  shotgun volley already exceeded 12 steps; skipped steps accumulated up to 287
  active projectiles and flooded state packets. Simulation cost is ~0.03-0.05
  ms/step, so 256 bounds one concurrent multi-NPC volley burst. Proof:
  `server.projectile.tick-cost` budget skips disappear; world projectile_ms
  remains budgeted; per-pellet diagnostics for direct bullets are now Verbose.
  Chosen over raising the projectile queue cap or dropping pellets, which would
  change authoritative projectile behavior.

- 2026-12-06: User decision (this chat, `issue-067bf728d818`): far/off-screen
  actors may simulate at a lower cadence (about 1 Hz cold, about 15 Hz warm)
  while still advancing along their cached path; close/on-screen/combat actors
  stay at 60 Hz. Navigation planning must be event-driven, bounded, and
  time-sliced, and must never block a tick. This amends "authoritative
  movement/collision every tick" to "authoritative per-actor cadence with cheap
  path integration"; hot actors remain full 60 Hz and cold actors cannot deal
  damage until woken. The projectile pass-through fast path is approved
  regardless of host noise.

- 2026-12-06: The shared boundary is stateful:
  `decide(NpcBrainState&, ActorView, Perception, Objective, WorldQuery&, dt)`.
  A pure three-argument function cannot keep the NPC state machine, navigator
  commitment, target memory, or RNG, and cannot do legal navmesh/LoS queries.
  Chosen over a thin NPC-only adapter so a player controller can select the same
  brain. Context: `ctx-59566398b20b`, handoff
  `docs/handoffs/2026-12-06-agent-2-npc-server-perf.md`.
- 2026-12-06: The contract ships before the full tactical move. The first slice
  moves intent/facing and the persistent facing/RNG state; the nav/utility
  pipeline still publishes its wish into `NpcBrainState` while its remaining
  move is tracked as a known gap. Rationale: publish a stable header for the
  client-measurement lane without a high-risk rewrite of a 3,400-line update.
- 2026-12-06: The representative scene is `mimita-pipes`, payload, 23 NPCs plus
  one client (24 actors), added as dev launch mode 79. Rationale: the user
  specified 24 actors total; existing payload modes had 0, 1, or 19 NPCs.
- 2026-12-06: The uncommitted payload cart-home changes in `src/npc/npc.cpp`
  from the ended `spec-governance-npc-nav` session are adopted as the lane
  baseline (recorded in `issue-676d43d88c5a`). Rationale: they are the current
  intended behavior and gen 1059 does not contain them.
