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

## Decision log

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
