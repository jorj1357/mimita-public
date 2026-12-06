# Agent 2 — `npc-server-perf` handoff

Read first: `AGENTS.md`, `docs/ROUTER.md`, `docs/handoffs/2026-12-06-performance-program-master.md`, this file.

## Mission
Extract the shared NPC decision owner (`NpcBrain::decide`) behind `ActorIntent`, prove NPC behavior unchanged, then instrument and fix the server NPC tick to sustain 60 Hz.

## Locked behavior (user 2026-12-06)
- The controller is a selectable input source; any actor may use `NpcBrain`.
- Follow objective = group objective (payload cart); client actor is a full participant; third-person camera; generalized for normal play.
- Recorded in `docs/specs/actor-presets/actor-presets.md` Decision log.

## Current state
- Server 60 Hz is not met: run `20261205_235042` median ~48 Hz, NPC ~18 ms/tick; 99-NPC run `20261205_193453` ~22 Hz.
- Phase 0 instrumentation exists: `server.tick.rate`, `performance.server-tick-window`, `npc.tick-cost`, `npc.budget.window`, `server.tick.catchup`.
- `docs/specs/npc-behavior/npc-behavior.md` is leased by another agent (`spec-governance-npc-nav`); coordinate before editing it.

## Owned files
`src/npc/**` (including the new `src/npc/npc-brain.h`), `src/network/server-npcs.cpp`, `src/network/server.cpp` (coordinate), `config/behavior-profiles.json`, `config/npc-difficulty.json`, `config/gamemodes/payload*.json`.
Do not edit `src/render/**`, `src/actor/player-ai.*`, or `devscripts/**`.

## Steps
1. **Extract `NpcBrain::decide(ActorView self, Perception, Objective) -> ActorIntent`** from the NPC decision path, keeping `npc.cpp:1123` routing through `ActorIntentAdapter`. Publish `src/npc/npc-brain.h`. Prove NPC behavior unchanged on a pinned NPC run (A/B).
2. **Instrument NPC sub-phases** via `npc.tick-cost`: nav/pathfind, movement, combat, collision, animation, per-actor worst. Make the phase window reconcile with the canonical tick window.
3. **Budget**: cadence/time-slice per `docs/specs/performance/server-tick-budget.md` (10 ms target, 6 ms think pool, deferred decide queue).
4. **Parallel per-actor AI** only if still over 16.67 ms, with deterministic ordering proof (sim thread owns state; workers return immutable results).
5. **Proof**: `server.tick.rate` >= 59 Hz, `npc_avg` < 8 ms, zero `server.tick.catchup` skips, no authoritative deferral, on the representative 24-NPC Payload run.

## Shared interface contract
- `NpcBrain` is the single decision owner; `ActorIntent` is the boundary; the execution path (physics/weapons/network) is unchanged.
- Agent 1 consumes `npc-brain.h`; do not break its signature without messaging Agent 1.
- Decisions/tuning numbers stay in JSON; the brain owns the logic.

## Build/run
- One build at a time; note + request + approve + launch; delegate the wait.
- The server can be measured on the same representative run Agent 1 produces; record run/generation identity.

## Cautions
- Do not change NPC behavior while extracting; A/B it.
- `src/network/server.cpp` is shared; coordinate before editing.
- Code without a runtime event is "code only".

## First action
Extract `NpcBrain::decide` and publish `src/npc/npc-brain.h`; message Agent 1 when the header is ready.

## Progress 2026-12-06 05:20Z (agent `npc-server-perf`)

- Phase 1 shipped: `src/npc/npc-brain.h` + `npc-brain.cpp`; `Npc : public NpcBrainState`; facing/RNG/intent boundary moved behind `NpcBrain::decide(NpcBrainState&, ActorView, Perception, Objective, WorldQuery&, dt)`. Spec: `docs/specs/npc-behavior/npc-brain.md` (lint 0 errors/0 warnings). Known gap: the nav/utility pipeline still publishes its wish into `NpcBrainState`; the full tactical move is the next slice.
- Phase 2 shipped in gen 1060: one actor phase window drained by `simulateSharedNpcs`; `npc.server-phase-window` (npc_sim/ai/actor/prelude/pair/respawn/rebuild/recovery/other/reconciles) and `npc.phase-window` (actor sub-phases) are two views of the same window; `npc.tick-cost` carries `window_*` fields. A follow-up build fixes the clamp double-count and adds `post_ms`/`trace_ms` so `other_ms` reconciles.
- Launch mode 79: `mimita-pipes`, payload, 1 client + 23 roster NPCs.
- Measured gen 1061, run `20261206_gen1061_npcperf` (server High priority, headless client, host 72-86% CPU): 51.6 Hz mean, p50 50.9, p95 60.0; per-tick total mean 15.9 ms, p50 14.9, p95 23.0; NPC sim 5.2 ms, projectiles 6.1 ms, contact 2.0 ms; `npc.server-phase-window.other_ms` 0.32 ms mean so `reconciles=true`. Gen 1060 clean run `20261206_gen1060c_npcperf` was 54.2 Hz / 16.13 ms world with NPC 6.47 / projectiles 7.2 / contact 2.12. Baseline gen 1059 `20261206_baseline_npcperf`: 43.3 Hz mean, world 27.7 ms, NPC sim 10.1, projectiles 11.3 (244 live, 232 skipped), contact 3.4.
- 60 Hz status: per-tick mean is at the gate; the loss is the p95 tail under host contention (user game + dashboard 72-86% CPU) plus the saturated 12-step projectile budget. Not proven at 59 Hz. Next measurable step: a quiet-host run, or an early-out world broadphase for pass-through projectiles (the entity narrowphase skip did not move the phase; entity candidates mean 3.7).
- Leases released after gen 1061: `server-npcs.cpp`, `npc.cpp`, `npc-internal.h`, `projectile-simulation.cpp` are with `payload-npc-at-cart`/free. This lane keeps `src/npc/npc-brain.h/.cpp`.
- 60 Hz gap: projectile simulation still 6.2 ms/tick at the 12-step cap with ~95 active deathballs. Follow-up build `build-request-6f69755f2f07` skips exact entity narrowphase for pure pass-through projectiles (cart/entity surfaces) and instruments `entity_candidates`.
- Blockers filed: `issue-13e207f5b05a` (15.9 GB logs make logger quota startup exceed the isolated-run 25 s wait), `issue-2be3a893dc5e` (deathball projectile flood/budget). Host measurement must be serialized; peer run overlap doubles wall-time phases.
- Open: entity-skip proof; reconcile `other_ms`; remaining ~1.5 ms/tick to 60 Hz; full tactical `NpcBrain::decide` extraction; release server-npcs/npc.cpp leases to `payload-npc-at-cart` after the build.

## Progress 2026-12-06 18:15Z — spec-first LOD/nav/projectile slice

- Spec first (lint 0 errors/0 warnings): `npc-brain.md` gained active `R-NPC-RELEVANCE-01` (hot 60 / warm ~15 / cold ~1-2 Hz with per-tick path advance), `R-NPC-NAV-01` (event-driven, capped, time-sliced fan), draft `R-NPC-COLLISION-01`, and `R-SERVER-PROJECTILE-01`; `server-tick-budget.md` gained section 9 and the decision log that amends “authority every tick” to authoritatively per-actor cadence. `config/npc-lod.json` holds the proposed numbers.
- Live baseline `20261206_170635`: 44.3 Hz mean / 47.4 p50, world ~20 ms/tick (projectiles 7.6, NPC 7.5, contact 3.1), per-tick max p50 54.9 ms / max 200 ms; nav fan spike 44.7 ms. The tail is nav, not the mean.
- Implemented `R-NPC-NAV-01`: 8 samples, 3 probes, 2 ms per-actor per-tick budget, resumable `OpenDirectionSearch`, held direction 0.5 s, `npc.nav-budget` event; trap-escape fan capped; `rayHitsAny` AABB reject.
- Implemented `R-SERVER-PROJECTILE-01`: pure pass-through skips world/entity candidate gather and narrowphase, O(1) chunk wall-decay signal, per-tick actor capsule snapshot keyed by tick/map, `pass_through_fast_path` telemetry.
- Build `build-request-8a4399417b92` queued (100-TU `npc-navigator.h` fanout). Proof target: `npc.nav-budget.max_ms <= 2`, no nav `npc.slow-update`, projectiles < 3 ms/tick, `server.tick.rate` up.
- Note: the `client-perf` build `b3b169ac52d3` failed coherence because these edits landed after its snapshot; they were notified and asked to requeue after this generation.

## Proof 2026-12-06 19:05Z — gen 1071 (R-NPC-NAV-01 + R-SERVER-PROJECTILE-01)

- Build: generation **1071** published (`game-g1071.dll`, rev `c018c6b6`, code hash `bef3db9e`); attempt `cdc638` compiled the objects, `53d5a7` published from the current tree after the `music-manager.cpp` fix and ledger regen.
- Pinned run `20261206_navproj_g1071` (24 actors, mimita-pipes payload, server High priority, headless client), steady 18:59:40-19:00:30:
  - `server.tick.rate` mean **59.04 Hz**, p50 **59.78**, p95 **60.38**, max 60.68, dropped 0.92/s.
  - `server.world-phase-window`: NPC sim 5.1 ms/tick, **projectiles 1.04 ms/tick**, contact 1.79 ms.
  - `server.projectile.tick-cost`: simulation 0.64 ms per 12-step tick, `pass_through_fast_path` 12/12.
  - `npc.nav-budget`: max **0.25 ms**, p95 0.044 ms, 8 samples/24 probes, 0 slices/deferred.
  - `performance.server-tick-window`: total mean 13.08 ms, tick p50 12.00, p95 22.65, over-16667 ~8.7/window.
- Remaining tail (next slice): two `npc.slow-update` collision/physics spikes (56.7 ms and 96.2 ms) and three `navigator_ms` route-plan spikes (16.6-19.3 ms; the fan is bounded but the local route plan is not). These cause the sub-59 windows. LOD is specified (R-NPC-RELEVANCE-01) but not implemented.
