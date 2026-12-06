# Server tick budget and tail determinism

Status: **ACTIVE (implementation authorized 2026-12-06; section 9 records the
relevance-cadence amendment). The older sections remain the target contract.**
Owner (proposed): server fixed-tick simulation/scheduling. Companions:
[performance](../performance/performance.md),
[culling and work avoidance](../performance/culling-and-work-avoidance.md),
[networking](../networking/networking.md),
[presentation authority boundary](../networking/presentation-authority-boundary.md).

## Purpose

Define how the dedicated server reaches and keeps the hard gate:

- **>= 99.99 % of fixed ticks at or below 16.667 ms** over a 10-minute run,
- **zero ticks above 100 ms**,
- no catch-up storm, no silent time loss, no hidden authoritative work moved
  out of the tick.

The measured problem is a **tail**, not the average: at 99 NPCs the average NPC
phase is about 10 ms/tick, but spikes reach 30-100+ ms and 1.4 % of ticks
exceed 100 ms.

The gate has two sides: **tick execution time** and **real tick production**.
Capping catch-up must never hide a server that produces fewer than 60 ticks per
wall second; the same run must report both.

## Scope

In scope: the fixed-tick loop, catch-up policy, per-tick spike sources (config
polls, spawn/respawn/loadout, navmesh rebuild, actor-pair/contact bursts),
per-tick budgets, non-authoritative deferral, and the evidence that proves them.

Out of scope: client rendering (240 FPS owner), build times, network protocol
design, damage/health presentation (see the NPC damage batching spec).

## Spec as a magic wand

State the desired behavior and the events that prove it. Engineering chooses the
mechanism. If the spec is implemented 1:1 and every good event is seen with no
bad event outside the defined failure path, the server must hold 60 Hz with a
stable tail; if it does not, this spec is wrong.

## Evidence contract

All events are bounded (change-edge or 1 Hz aggregate), never per tick.

### Good events (expected behavior)

| Event | When | Required fields | Proves |
|---|---|---|---|
| `server.tick.budget` (extend the existing `performance.server-tick-window`; do not add a parallel timing family) | once per second | ticks, p50/p95/p99/p99.99/max ms, over_16_667, over_100, top phases | the distribution, not just the mean |
| `server.tick.rate` | once per second | ticks_produced, wall_seconds, hz, expected_hz, dropped_steps, accumulator_ms | the server actually produces ~60 ticks/s; catch-up dropping is not hiding slowness |
| `server.tick.phase-window` | once per second | total, npc, snapshot, gamemode, projectile, contact, melee, network/ice, world-impact ms | which phase owns the time, including everything in the tick |
| `server.tick.catchup` | a step is skipped or capped | steps_run, steps_skipped, skipped_ms, accumulator_ms, reason | catch-up is bounded and explicit |
| `server.tick.config` | config poll/reload runs | source, cadence_ms, cost_ms, revision, applied_tick | config work is off the per-tick path |
| `server.tick.spawn-amortized` | spawn/respawn work is deferred to a later tick | queued, spawned_this_tick, cap, oldest_age_ms, phase | spawn bursts are spread, including the match-start roster |
| `server.tick.navmesh-deferred` | a navmesh rebuild is deferred to a worker/budget | dirty_tiles, deferred, stale_ms, fallback | rebuild does not stall the tick |
| `server.tick.deferred` | non-authoritative work was deferred | queue, kind, deferred_ms, dropped | presentation cannot block authority |
| `npc.pair-budget` | pair/contact pass hits its per-tick budget | candidate_pairs, narrow_pairs, resolved, deferred, priority | contact work is bounded without loss |

### Bad events (failure signals)

| Event | When | Means |
|---|---|---|
| `server.tick.stall` (existing `performance.server-tick-stall`) | a tick > 16.667 ms | a budget miss; include top phase and actor/entity |
| `server.tick.stall.severe` (existing >100 ms record) | a tick > 100 ms | the hard gate is broken |
| `server.tick.catchup-storm` | capped catch-up repeats across consecutive outer loops | the loop is spiraling |
| `server.tick.deferred.authoritative` | movement/collision/damage/health work was deferred or dropped | forbidden |
| `server.tick.config-on-tick` | a config poll costs more than the allowed budget on a tick | poll leaked back onto the hot path |
| `server.tick.navmesh-on-tick` | a rebuild runs on the simulation tick | rebuild leaked back |
| `server.tick.spawn-overrun` | spawn work exceeds the per-tick cap | amortization is broken |
| `server.tick.pair-loss` | an authoritative contact was dropped to meet the budget | forbidden |
| `npc.slow-update` (existing) | a single actor exceeds its share | per-actor outlier |

### Accuracy indicators

- Canonical gate metric: **fixed-tick wall time from `performance.server-tick-window`** (extended with percentiles). The phase window is diagnostic and must reconcile with it; if the two disagree, the spec's instrumentation is wrong and must be fixed before acceptance.
- 10 minutes at 60 Hz = 36,000 ticks: **at most 3 ticks over 16.667 ms** (0.01 %) and **0 ticks over 100 ms**.
- Wall-clock production: **>= 59.9 ticks per second** over each 1 s window. The
  only tolerated exception is the **first second after process start** (before
  the match is active), logged explicitly; a persistent dip after that fails
  even if every produced tick is fast. Log dropped steps.
- Match-start spawn: 8 actors/tick, roster filled within **1 s**; a partial
  roster at active start is allowed and must be reported.
- Catch-up: at most one produced step per outer loop; every skipped ms is accounted for in `server.tick.catchup`.
- Zero authoritative deferrals/drops; the deferred queue holds presentation work only.
- NPC phase <= 0.1 ms per NPC per tick in the acceptance workload, or a measured improvement over the pinned baseline.
- Warm-up: the acceptance window starts when the match becomes active. The prewarm/countdown window is measured separately and must be shown to finish before active; it cannot be excluded silently.

## Current state (facts)

Measured on 99 NPCs, `jugger_horde`, generation 893 (run `20261129_190101`):

| Metric | Value |
|---|---|
| `performance.server-tick-window` npc_avg | mean 30.5 ms, p50 24.4, p95 71.2, max 259 |
| ticks > 100 ms | 80/5600 (1.43 %) |
| worst tick | 748 ms at the roster spawn burst |
| `npc.phase-window` per second | collision 207.6 ms, physics 247.2, decision 178.8, navigator 71.8, sense 32.5 |
| `npc.tick-cost` (>50 ms samples) | mean 97 ms, max 808 ms |
| single-spike evidence | respawn 96 ms, navmesh rebuild 49.6 ms, pair 21.2 ms, config poll 7.3 ms |

Loop facts (`src/network/server.cpp`): the dedicated server runs
`while (accumulator >= SERVER_DT && steps < MAX_STEPS)` with **MAX_STEPS = 5**
(listen server `kMaxCatchup = 5`); a late tick therefore runs extra simulation
steps immediately, which is how one stall becomes a burst. `simulateSharedNpcs`
polls `ActorCollisionConfig::pollHotReload` and `NpcDifficultyConfig::pollReload`
every tick; the actor-pair pass is one serial pass (logs `npc.pair-cost` above
20 ms); killed NPCs are respawned in a per-tick loop; geometry changes rebuild
the NPC collision world and Recast dirty tiles.

Two accuracy facts to fix before acceptance:

- The existing NPC metrics disagree (`performance.server-tick-window` npc_avg
  ~30 ms vs `npc.phase-window` totals ~10 ms/tick). The spec must define one
  canonical gate metric and make the instrumentation reconcile; otherwise the
  acceptance number is not trustworthy.
- The gate is the **whole tick**: snapshot build/send, packet drain/ICE,
  projectiles, gamemode, and world-impact flush, not only the NPC phase.
- The worst measured spike (748 ms) happened at the roster spawn while the
  match was becoming active; match-start spawn must be moved into prewarm/
  countdown, not treated as ordinary amortization.

## Terms

- **Tick**: one fixed 1/60 s authoritative simulation step.
- **Outer loop**: the accumulator/sleep loop that decides how many ticks run.
- **Catch-up**: running multiple ticks to repay accumulated time.
- **Tail**: the slowest ticks, which decide the 99.99 % gate.
- **Authoritative work**: movement, collision, contacts, damage, health, death,
  weapon state, target selection outcome.
- **Non-authoritative work**: purely presentational animation, pose, effects,
  audio, cosmetics.

## Design

Ordered by measured value and risk. Each item is its own phase.

### 0. Bound catch-up first (largest cascade)

- Run at most **one** simulation step per outer loop on both the dedicated and
  listen server paths. After that step, if the accumulator still holds more
  than one tick of debt, **clamp it to zero** (drop the excess) and emit
  `server.tick.catchup` with `steps_skipped` and `skipped_ms`.
- Never run 2-5 steps on the same loop to "repay" a stall; that turns 40 ms into
  80-200 ms and hides the original cause.
- **Dropping time is not a pass.** Emit `server.tick.rate` every second; if the
  server produces fewer than 59.9 ticks per wall second, the acceptance fails
  even when every produced tick is fast. The only tolerated exception is the
  single startup transition before the match is active. The cap exists to stop
  the cascade, not to hide slowness.
- Clamping must not discard input: packet drain/ICE still runs each outer loop;
  simulation time is what is skipped, and clients reconcile from the next
  snapshot.
- The event must make the loss visible: `accumulator_ms` before clamp,
  `skipped_ms`, and the reason.
- **Decided (2026-11-29): one step + drop.** There is no two-step catch-up.

### 1. Config reloads off the per-tick path (safest)

- **Decided (2026-11-29): one shared config reload watcher.** A single owner
  watches all configuration files, at 1 Hz, parses off the tick, and publishes
  one revision stream. There are no per-config per-tick polls.
- **Cold/hot boundary (proven 2026-11-30):** `ActorCollisionConfig` and
  `NpcDifficultyConfig` live in the hot game DLL. The cold server loop cannot
  link them: the EXE link failed on `ActorCollisionConfig::instance()` and
  `NpcDifficultyConfig::instance()`. The watcher therefore belongs to the hot
  module, not `server.cpp`: either a hot-module worker thread that parses
  off-tick and publishes an atomic revision, or a 1 Hz hot-module check whose
  parse cost is measured against the tick budget.
- Phase 1 ships the **catch-up cap only**. The config watcher is **phase 1b**
  (hot-module worker) and keeps this same contract: 1 Hz, parse off-tick,
  atomic boundary apply, `server.tick.config` evidence.
- A 1 Hz poll that still parses inside a tick is not acceptable: it would leave
  the 7 ms spike once per second.
- No gameplay state may depend on a config value changing on a specific tick.

### 2. Spawn / respawn / loadout amortization

- **Decided (2026-11-29): stagger match-start spawn on active ticks.** Activate
  at most **8 actors per tick** (and <= 2 ms of spawn work per tick), filling
  the 99-actor roster within **1 second**. A partial roster at active start is
  intentional; the match does not wait for the full roster.
- Prewarm loadout/weapon runtimes, spawn pose, and nav placement before the
  actor becomes active (off the tick), so each activation is cheap.
- Emit `server.tick.spawn-amortized` with `phase`, `queued`,
  `spawned_this_tick`, `cap`, `oldest_age_ms`, `roster_complete`, and `fill_ms`.
- Emit a one-shot `server.spawn.roster-ready` when the roster is complete, with
  `fill_ms` and any deferred actors.
- Respawn and roster reconciliation use the same queue.
- No actor may stay unspawned longer than the configured bound; if the queue is
  full, emit a failure, never silently drop.

### 3. Navmesh rebuild off the tick

- Recast dirty-tile rebuild runs on the existing prewarm/worker path or under a
  strict per-tick ms budget; the tick uses the last published navmesh.
- **Decided (2026-11-30): stale limit 1 second.** Actors may use the local
  planner while the navmesh is stale for up to 1 s; beyond that, log a fault
  (`server.tick.navmesh-deferred` with `stale_ms` and `fallback`) and keep the
  rebuild running in the background. Do not block the tick or the actor.
- Emit `server.tick.navmesh-deferred` with dirty tiles, stale_ms, fallback.
- **Lazy graph chunks (measured).** The same contract covers the custom global
  walkable graph: `npc.nav.graph-deferred` (hot module) reports `pending`,
  `built_this_query`, `waited_ticks`, `deferrals`, `resumed_chunks` and
  `budget_ms` while a chunk ring is built across ticks. Actors keep their cached
  route or use the local planner until the ring is complete; `npc.nav.plan-cost`
  and `npc.nav.update-cost` name the planning stage when it is still slow.
- **Measured 2026-11-30: graph chunks, not only dirty tiles.** The 99-NPC run
  showed `npc.nav.graph-query-cost.chunk_build_ms` 30.2 ms for 2 chunks and
  first-query spikes of 0.4-1.5 s, all inside the actor AI update
  (`npc-nav-graph.cpp` builds the requested ring eagerly). The navmesh phase
  must cover both dirty-tile rebuilds and lazy graph-chunk builds: build chunks
  on the prewarm/worker path or under a per-tick budget, and let the actor use
  the local planner for that tick. A partial ring is allowed only with the
  local-planner fallback, never a starved route search.

### 4. Pair / contact budget without loss

- Split the work by authority:
  - **Always this tick:** contacts involving players, and any contact that
    applies or gates damage. These are never deferred.
  - **May defer one tick:** non-damaging NPC-vs-NPC separation, in a bounded
    queue with an oldest-age deadline (max 1 tick). If the deadline is missed,
    it is resolved before any new deferred pair and logged.
- **Decided (2026-11-29): deferral is allowed only for non-damaging NPC-vs-NPC
  separation, for at most one tick.** Player-involved and damage-bearing
  contacts always resolve on the tick.
- Priority order: player-involved > damage-bearing > NPC separation. Resolve
  the highest priority first within the per-tick candidate/narrow budget:
  **4096 candidate pairs and 512 narrow pairs per tick** (tune from the profile).
- Emit `npc.pair-budget` with candidate/narrow/resolved/deferred counts,
  `priority`, and `oldest_deferred_ms`.
- Invariant: no authoritative contact or damage resolution is dropped. If the
  budget cannot be met without dropping, the phase fails and must be optimized
  or parallelized — do not widen the deferral.
- Parallel narrow-phase contacts are the fallback design (separate decision);
  they preserve fixed ordering by resolving serially in a deterministic order.

### 5. Defer only non-authoritative work

- Animation, final-pose visual work, cosmetics, effect bookkeeping and similar
  presentation may go into a per-tick budgeted queue (`server.tick.deferred`).
- **Decided (2026-11-30): queue cap 128 items**, presentation only. When full,
  skip the work and count it; never evict authoritative work into the queue.
- If it cannot run, skip it; it must never change position, health, collision,
  damage, death, or target outcome.
- The existing Arcade capsule/pose rules already make some pose work
  presentation-only; keep that boundary explicit.

### 7. NPC think budget and deferred decide queue (2026-12-04)

The measured payload server (24 NPCs, `mimita-pipes`) spent **48–89 ms/tick in
NPC AI**, with one actor at 34–44 ms, so the 60 Hz loop ran at roughly 10–30 Hz.
The movement/damage/position work must stay 60 Hz; only the **decision** work is
allowed to wait.

**Budget**

- Hard tick target for the acceptance run: **10 ms p99**.
- Non-NPC reserve: **4 ms** (players, physics outside NPCs, damage sync,
  snapshot, gamemode). If the measured reserve is higher, raise it and shrink
  the NPC pool.
- NPC think pool: **6 ms** (the approved 5–7 ms band), configurable.
- Per-NPC credit: `pool / living_npcs`, accumulated every tick and capped at
  `2 × per_npc`. Minimum full-think slice: **0.1 ms**.
- Forced think (target invalidated, no target-scan snapshot) is allowed even
  when the pool is spent; it is correctness-critical and rare.
- Scheduled or pending think is allowed only while `spent_ms < pool`. Otherwise
  the actor is marked **pending** and its think is deferred to the next tick.
- When deferred, the actor still runs movement, collision, physics, damage,
  firing with the last decision, and network snapshots at 60 Hz.
- Pending actors are considered before ordinary scheduled actors on the next
  tick. A pending think never ages past the next tick.

**Deferred decide queue**

- The queue is authoritative only at apply time: the main thread owns all NPC
  state. The first stage is a main-thread deferred queue; a worker pool that
  solves immutable think snapshots is the next stage (phase 2) and must return
  results for main-thread validation.
- Queue entries are per actor; a newer request replaces an older unanswered one.
- Queue and credit state are diagnostics, not gameplay state; dead actors are
  dropped.

**Evidence**

| Event | When | Fields | Proves |
|---|---|---|---|
| `npc.budget.window` | 1 Hz | living_npcs, pool_ms, per_npc_ms, think_count, skipped, deferred, spent_ms, max_think_ms, queue_depth, target_tick_ms | the budget is enforced and decisions are deferred, not lost |
| `npc.think-queue` | a think is deferred, bounded 1/s | actor, reason, credit_ms, spent_ms, pending | which actor waited and why |
| `performance.server-tick-window` | 1 Hz | total p50/p95/p99/max, npc phase | the tick target is met |

Bad indicators: any actor deferred more than one tick; `spent_ms` above the
pool by more than one forced think; movement/damage skipped; a deferred actor
holding a stale target after a target invalidation.

Acceptance: 24 NPCs on `mimita-pipes`: `performance.server-tick-window` p99
<= **10 ms**, zero `performance.server-tick-stall`, `npc.budget.window`
`deferred > 0` only when the pool is exhausted, and movement/damage still run
every tick. If the budget cannot be met without deferring a forced think, the
pool is mis-sized and must be corrected, not the behavior.

### 8. Only after the tail is fixed: average cost

- Profile per phase, then reduce per-NPC authoritative cost (cached broadphase,
  scratch reuse, no allocations, candidate caps).
- Deterministic two-phase parallel NPC update (parallel per-actor simulate,
  serial contacts) only with per-thread evidence and fixed ordering.

### 9. Actor relevance cadence and bounded navigation (2026-12-06)

Measured on the live 24-actor `mimita-pipes` payload run `20261206_170635`
(23 NPCs + 1 client): 44.3 Hz mean / 47.4 p50; world phase ~20 ms/tick;
projectiles 7.6 ms, NPC 7.5 ms, contact 3.1 ms; per-tick max world time p50
54.9 ms, p95 102.9 ms, max 200 ms; `npc.slow-update` decision/navigator 18.7 ms
mean and 44.7 ms max. The tail is a few actors doing an unbounded navigation
direction fan, not the average.

Rules:

- **Hot** actors (near a human, in combat, recently damaged, or contesting the
  objective) run full authoritative movement, collision, and damage at 60 Hz.
- **Warm** actors run AI at a reduced cadence (~15 Hz) with cheap collision.
- **Cold** actors (outside the wake radius, not in combat) run AI/collision at
  1-2 Hz but advance along their cached path every tick so snapshots stay
  smooth. A cold actor MUST NOT deal damage; damage, player proximity, objective,
  or route events wake it before interaction.
- A wake MUST blend from the path position; it MUST NOT teleport a visible actor.
- This changes "authority runs every tick" to **authoritative per-actor
  cadence**: hot actors keep the full 60 Hz gate; cold actors keep authoritative
  path progress, not collision/damage.
- The local navigation direction fan MUST be event-driven (blocked/stuck only),
  capped (samples, probes, candidate triangles), and time-sliced under
  `nav_budget_ms`. It MUST NOT block movement, collision, damage, or the tick.
- Pure pass-through projectiles MUST skip world/entity exact narrowphase and
  reuse a per-tick actor capsule snapshot; non-pass-through projectiles keep the
  exact narrowphase.

Evidence: `npc.lod.window` (hot/warm/cold counts and updates/s), `npc.nav-budget`
(samples, probes, candidates, max_ms, slices, deferred), and the existing
`server.world-phase-window`, `server.projectile.tick-cost`, `npc.slow-update`,
`server.tick.rate`, and `server.tick.catchup`. Acceptance is the distribution:
p99 under 16.667 ms, zero catch-up, zero `npc.slow-update` over the per-actor
budget on the representative scene.

## Decision log

- 2026-12-06: User decision (this chat, `issue-067bf728d818`): far/off-screen
  actors may simulate less often (about 1 Hz cold, about 15 Hz warm) while
  still advancing along the cached path; close/on-screen/combat actors stay at
  60 Hz. Navigation planning must be event-driven, bounded, and time-sliced and
  must never block a tick. This is an explicit amendment to the earlier
  "authority every tick" wording: hot actors keep full 60 Hz; cold actors keep
  authoritative path progress only and cannot deal damage until woken. The
  projectile pass-through fast path is approved regardless of host noise.

## Ordering and authority rules

- The fixed tick order is preserved; catch-up cannot reorder or run contacts
  twice.
- Authority for **hot** actors always runs every tick. Warm/cold actors follow
  the relevance cadence in section 9; cold actors keep path progress only and
  cannot deal damage until woken. Deferral of unrelated presentation is still
  the only other allowed deferral.
- No state may depend on a specific wall-clock arrival; all timing is tick-based.
- Every cap/drop is explicit in an event and bounded.

## Failure modes

- Accumulator spirals: cap + reset accumulator, log `catchup-storm`.
- Spawn queue backlog: bounded age; spawn at the next tick; never silently drop.
- Navmesh stale too long: fall back to the local planner and log; no wall-push.
- Pair budget exceeded: prioritize damage/player contacts; carry the rest; never
  allow tunneling.
- Config reload failure: keep the last good revision and log; no tick stall.
- Host pressure from concurrent builds/tests: the acceptance run must be on a
  quiet host; otherwise the numbers are not evidence.

## Performance budgets and evidence

| Metric | Budget |
|---|---|
| tick total | p99.99 <= 16.667 ms, max <= 100 ms |
| NPC think pool | 6 ms/tick; p99 tick <= 10 ms on the 24-NPC acceptance run |
| over-budget | <= 0.01 % over 16.667 ms, 0 over 100 ms |
| catch-up | <= 1 step per outer loop |
| config | <= 0.2 ms per tick amortized (1 Hz) |
| spawn | <= 2 ms per tick, bounded queue age |
| navmesh | 0 ms on the simulation tick |
| pair | explicit budget with no authoritative loss |
| deferral | presentation only, bounded; authority never deferred |

Required evidence: pinned 10-minute 99-NPC run on a quiet host, per-tick
distribution, phase windows, catch-up/deferral events, host CPU/RAM, and the
same run's client result.

## Measurement protocol (quiet host)

A 99.99 % claim is only valid on a quiet host.

- Request a **coordinated 15-minute window** (decided 2026-11-30): broadcast it,
  stop builds and test runs for the window, and record the competing-process
  list and host CPU/RAM at start, middle and end. No other agent's build/test
  may be active.
- Pin and report: build id, game DLL generation, run id, mode/map, NPC count,
  connected human/agent count, host CPU/RAM/GPU, and display refresh.
- Warm-up: the acceptance window begins when the match becomes active. Prewarm/
  countdown is measured separately and must finish before active.
- Run 10 minutes and capture every `server.tick.budget`/rate/catch-up/phase
  window plus host samples. Persist the report with `measure-events.py`.
- A run is **non-evidence** if another build/test was active, free RAM was below
  the configured threshold, unrelated processes saturated the CPU, or the build/
  generation was stale or mixed.

## Dependencies

- Coordination/dev-loop quiet-window policy for acceptance.
- Extension of the existing `performance.server-tick-window` (one timing owner).
- Server outer loop and catch-up path (`server.cpp`, listen server path).
- Config owners (`ActorCollisionConfig`, `NpcDifficultyConfig`).
- Spawn/respawn/roster reconciliation paths.
- Recast prewarm/worker path and navmesh publish.
- Actor-pair/contact owner (`contact-authority.md`).
- Presentation/authority spec for the deferral item.

## Risks and rollback

| Phase | Risk | Rollback |
|---|---|---|
| catch-up cap | simulation time lags wall time; gameplay slows in a severe stall | restore multi-step catch-up behind a flag |
| config off-tick | a reload is applied one tick later than before | restore per-tick poll behind a flag |
| spawn amortization | match start or respawn delayed | increase the cap or restore immediate spawn |
| navmesh deferral | stale routes / local fallback | restore on-tick rebuild |
| pair budget | separation artifacts or tunneling if the invariant breaks | disable deferral, restore full pass |
| presentation deferral | visual stutter | disable deferral |

Each phase ships behind its own flag/config, **default off until proven**
(decided 2026-11-30), and is A/B measured; one variable per build. Proposed
names: `server_tick_catchup_cap`, `server_tick_config_watcher`,
`server_tick_spawn_stagger`, `server_tick_navmesh_defer`,
`server_tick_pair_budget`.

Phase 1 exception (2026-11-30): the isolated test harness cannot inject per-run
environment into the server, so the catch-up cap ships **enabled by default**
with `MIMITA_SERVER_TICK_CATCHUP_CAP=0` to disable it for A/B. The config
watcher moved to phase 1b (hot-module worker) because the cold EXE cannot link
the config singletons; config-backed default-off flags are the follow-up once
they can be toggled at runtime.

## Test matrix

- NPC counts: 59 and 99 (and the configured Horde roster).
- Modes: Horde and TDM; Arcade and non-Arcade collision.
- Lifecycle: match start/prewarm, respawn wave, round restart, reconnect,
  hot-swap.
- Network: loopback and a lossy/high-latency preset.
- Host: quiet (evidence) and contended (non-evidence, used only to show the
  failure mode).

## Acceptance

1. Pinned 99-NPC run, 10 minutes, quiet host per the measurement protocol,
   recorded human/agent count, one build/generation.
2. **At most 3 ticks over 16.667 ms in 36,000** and **0 ticks over 100 ms**.
3. Wall-clock production **>= 59.9 ticks/s** in every 1 s window; the only
   tolerated exception is the single startup transition before the match is
   active. Sustained drops fail the run.
4. Catch-up never produces more than one step per outer loop; every skipped ms
   is logged.
5. Config parse, navmesh rebuild and spawn work never exceed their on-tick
   budget or appear as a spike.
6. Match start: roster fills at <= 8 actors/tick within 1 s; a partial roster at
   active start is reported; no spawn tick exceeds 2 ms.
7. No authoritative deferral/drop event (`deferred.authoritative`,
   `pair-loss`); non-damaging NPC separation defers at most one tick.
8. The canonical metric reconciles with the phase window; a mismatch fails the
   instrumentation check before behavior is judged.
9. The client result from the same run is reported and does not regress its
   240 FPS gate.
10. A/B against the pinned baseline with the same workload, flags and host; the
    measured improvement is recorded.

## History: attempts and related regressions

- Prior Horde perf work already showed the average is near budget and the tail
  is the failure (1.4 % > 100 ms).
- `performance.server-tick-window` / `performance.server-tick-stall`,
  `npc.tick-cost`, `npc.phase-window`, `npc.pair-cost` and `npc.slow-update`
  already exist and must be reused, not duplicated.
- Build contention repeatedly produced 300-1000 s compiles and invalid
  measurement; the acceptance run must be quiet.
- The Arcade capsule-owner rule already skips body-pose root translation; that
  is authoritative behavior, not something to defer.

## Open decisions

Resolved 2026-11-29/30:

1. Catch-up: one simulation step per outer loop, drop the excess.
2. Gate metric: extend `performance.server-tick-window`; phase window is
   diagnostic. **Gate is total tick only.**
3. Wall-clock gate: >= 59.9 ticks/s; only the **first second after process
   start** is exempt.
4. Config: one shared reload watcher, 1 Hz outer-loop poll, parse off-tick,
   apply at a tick boundary.
5. Match-start spawn: 8 actors/tick, roster within 1 s, partial roster allowed,
   prewarm off-tick.
6. Navmesh: local planner fallback; **stale limit 1 s**, then a logged fault.
7. Pair/contact: player/damage contacts always this tick; non-damaging NPC
   separation may defer one tick; 4096 candidate / 512 narrow pairs per tick.
8. Quiet host: **coordinated 15-minute window**; contended runs are non-evidence.
9. Deferred queue: **128 items**, presentation only.
10. Rollout: per-phase flags, default off; names listed in Risks and rollback.

Remaining:

1. The exact percentile fields and reconciliation rule for the extended
   tick-window (and which phase-window fields are diagnostic).
2. Which presentation work is allowed in the 128-item deferred queue (depends on
   the presentation spec's audit).
3. Parallel NPC phases: only after the tail; confirm the two-phase design.
4. The exact prewarm scope for spawn (loadout, pose, nav placement, assets).
5. The coordination-window mechanics: the exact reservation command and the
   non-evidence marker.

## Review checklist

- `performance.md` and `culling-and-work-avoidance.md`: gates and evidence.
- `networking.md` and `network-event-contract.md`: event envelope and rates.
- `contact-authority.md`: contacts/damage must stay in the shared step.
- Code: `server.cpp` (accumulator/MAX_STEPS/sleep), `server-npcs.cpp`
  (config polls, pair pass, respawn, prewarm), `server-damage.cpp`,
  `game_build`/dev-loop only for the quiet-host policy.
- No duplicate timing/event owner; extend the existing windows.

## Migration phases

1. Spec review and decisions.
2. Catch-up cap + `server.tick.catchup` + `server.tick.rate` + extended tick
   window percentiles (phase 1; catch-up only).
3. Config watcher in a hot-module worker + `server.tick.config` (phase 1b).
4. Spawn/respawn amortization + `server.tick.spawn-amortized`.
5. Navmesh deferral + `server.tick.navmesh-deferred`.
6. Pair budget (no-loss) + `npc.pair-budget`.
7. Presentation deferral (only if the presentation spec agrees).
8. Acceptance run and A/B.

## Decision log

### 2026-11-29 — Spec created for review
Decision: define the 60 Hz tail program before implementation; reuse existing
perf events; catch-up cap first.
Rationale: measured average is near budget while the tail breaks the gate.
Evidence/context: user request `ctx-4a262c8f2bac` follow-up; run
`20261129_190101`; `issue-8bfc1ca56222`.

### 2026-11-29 — Review amendments
Decision: add the wall-clock rate gate, canonical metric reconciliation,
countdown/prewarm roster spawn, off-tick config parsing applied at a tick
boundary, concrete pair priority/one-tick deferral, whole-tick phase coverage,
quiet-host measurement protocol, exact acceptance counts, dependencies,
risks/rollback and a test matrix.
Rationale: dropping time to cap catch-up could hide a slow server; the two NPC
metrics disagree; the worst spike is match start; the original pair guidance was
not implementable without a no-loss design.
Evidence/context: user review request 2026-11-29; run `20261129_190101`;
`issue-8bfc1ca56222`.

### 2026-11-29 — Decisions settled (question box)
Decision: catch-up one step + drop; wall-clock >=59.9 Hz with no exceptions
beyond startup; extend `performance.server-tick-window` as the canonical metric;
one shared config reload watcher at 1 Hz off-tick; match-start spawn staggered
8/tick filling within 1 s with a partial roster allowed; navmesh local-planner
fallback; pair caps 4096/512 with one-tick deferral only for non-damaging NPC
separation; coordination-window measurement; per-phase flags off until proven.
Rationale: user chose the recommended options except spawn (stagger) and config
(one watcher).
Evidence/context: user question-box answers 2026-11-29;
`issue-8bfc1ca56222`.

### 2026-11-30 — Remaining decisions settled (question box)
Decision: gate is total tick only; startup exemption is the first second after
process start; navmesh stale limit 1 s; deferred queue 128 items presentation
only; per-phase flags default off; coordinated 15-minute quiet window.
Rationale: user chose the recommended options for all six.
Evidence/context: user question-box answers 2026-11-30;
`issue-8bfc1ca56222`.

### 2026-11-30 — Cold/hot boundary found during phase 1
Decision: phase 1 ships the catch-up cap, `server.tick.rate`, `server.tick.catchup`
and the extended tick-window percentiles. The shared config watcher is moved to
phase 1b in a hot-module worker because the cold EXE cannot link
`ActorCollisionConfig`/`NpcDifficultyConfig`.
Rationale: the EXE link failed with undefined references to both config
singletons; those implementations live in the hot DLL. Calling them from
`server.cpp` is architecturally impossible.
Evidence/context: EXE link failure 2026-11-30 (undefined
`ActorCollisionConfig::instance()`, `NpcDifficultyConfig::instance()`); DLL
generation 927; run `20261130_054559` showed the hot DLL changes but no cold
server-loop events.

### 2026-11-30 — Phase 1 measured; the tail is the synchronous navmesh
Decision: keep phase 1 as the catch-up cap plus honest rate evidence. The next
phase is navmesh deferral, not more loop control.
Measured (run `20261130_070225`, gen 937, 99 NPCs, 1 human):
- `server.tick.rate` p50 **15.66 Hz**, mean 15.74, max 53.36; every window
  dropped the steps it did not produce, so no cascade.
- latest tick window: p50 25.08 ms, p99.99 43.40 ms, 17/18 over 16.7 ms,
  0 over 100 ms; npc 25.92 ms, snapshot 0.31 ms, gamemode 0.87 ms.
- `npc.tick-cost`: ai_update 82.04 ms, worst actor 71.37 ms, pair 0.54 ms.
- `npc.nav.recast-query-breakdown` tick 0: `mesh_setup_ms=1399.58`,
  `full_mesh_build_attempted=true`. `npc.nav.graph-query-cost` tick 4133:
  `chunk_build_ms=30.21` for 2 chunks, inside the query.
Rationale: mesh and graph-chunk construction run synchronously with the actor
AI update, so one actor can consume the whole tick budget. Moving that build
off the fixed tick (last published mesh + local-planner fallback until publish)
is the highest-value next phase; loop control cannot fix a 30-1400 ms single
actor.
Context: `issue-8bfc1ca56222`; signal sent to the nav owners 2026-11-30.

## Loop deadline and precise wait — 2026-12-01

Status: **IMPLEMENTED AND MEASURED (2026-12-02)**. Measured code defect
(audit S1/S2): the dedicated loop resets `accumulator = 0.0` after a step and
then sleeps `SERVER_DT - accumulator`, so every loop period is
`tick_ms + 16.667` (+ OS sleep overshoot). A 1.5 ms tick cannot exceed ~55 Hz, a
12 ms tick ~35 Hz; with the default Windows timer resolution it is lower still.

Rules:

- The loop waits to a **deadline**: `nextTick += SERVER_DT`, then wait until
  `nextTick`. Never sleep a full tick after already ticking.
- If the loop is more than one tick behind, reset the deadline to
  `now + SERVER_DT` (one step + drop, as decided) and log the drop.
- The process enables a 1 ms waitable timer (`timeBeginPeriod(1)` or an
  equivalent high-resolution wait) for the server lifetime.
- The client `FramePacer` uses the same precise-wait helper. Two independent
  pacing implementations are forbidden.

Evidence: `server.tick.rate` (good, 1 Hz), `server.tick.catchup` (bad when it
repeats), and a new `server.loop.phase` (good, 1 Hz) covering poll, receive,
ICE, snapshot send, logger, sleep, and the sum of tick time. The gap
`loop_avg - tick_avg - sleep_avg` must be <= 1 ms.

Acceptance: a 0-NPC and a 9-NPC run produce >= 59.9 ticks/s in every 1 s
window, with tick cost unchanged, and 0 `server.tick.catchup` storms.

### Measured result (2026-12-02)

Implemented in `src/network/server.cpp` (dedicated and listen loops) with the
shared `src/perf/precise-wait.h` also used by `FramePacer` (one pacing
implementation, as required above).

| Run | Workload | Result |
|---|---|---|
| `20261202_064032` | 0 NPCs, atdm | `server.tick.rate` p50 **59.11 Hz**, min 45.9, 19/56 >= 59.9; **0.0 %** of ticks over 16.667 ms; loop 8.80 ms + sleep 9.25 ms |
| `20261202_063240` | 9 NPCs, dust2cyberiav4 | `server.tick.rate` p50 **59.06 Hz**, max 60.96, 34/92 windows >= 59.9 Hz; loop 11.58 ms + sleep 5.77 ms = 17.36 ms period |
| `20261202_063430` | 99 NPCs, jugger_horde | p50 **22.4 Hz** (was 17.6), loop 41.29 ms, **sleep 0.0**, 0 ticks > 100 ms |

Before the fix, 0-NPC runs produced 36-41 Hz with 0 % of ticks over budget;
after it, `sleep_avg_ms` is nonzero only when the work fits the period. At 0
actors the residual is ~1.4 ms/iteration of loop work outside the measured tick
(polls, ICE, logger, stdout flush, 1 Hz reports) — audit S3, to be attributed
with `server.loop.phase`. At 99 actors the loop is no longer the limiter: the
deficit is actor work (`npc_avg_ms` 32.96, 100 % of ticks over 16.667 ms).

Acceptance status: the 0-actor floor now reaches **60.16-60.82 Hz** in
individual windows (`period_avg_ms` 16.41-16.51, 15 ms of the period free for
tick work) after the config-reload finding below. The 99-actor gap is the actor
budget, not loop pacing.

### Config reload was the loop overhead (2026-12-02, second fix)

Sub-phase attribution (`config_avg_ms`, `drain_avg_ms`, `loop_tail_avg_ms` in
`performance.server-loop-window`) showed `serverPolicyPollReload` costing
**5.6-12 ms per outer loop**: it calls 14 config pollers (including
`RoleMovementCache::pollReload` twice) at 60 Hz. The resident loop now calls it
at 1 Hz (dedicated and listen), per the "one reload watcher" decision,
`config_avg_ms` fell to 0.07-0.46 ms, and the 0-actor period fell to 16.41 ms.

Measured 99-actor horde on the quiet host after both fixes: `server.tick.rate`
p50 **36.2 Hz** (17.6 Hz before today), `sleep_avg_ms` 0, tick 37 ms.
Journals: `20261202_071341` (attribution), `20261202_071928` (0-actor floor),
`20261202_072447` (99-actor, quiet). `20261202_072148` is non-evidence (three
of the agent's own test pairs plus the shared run were alive).

## Actor tick budget — 2026-12-01

Status: PROPOSED. The measured tail is one actor consuming the tick.

Two budget kinds, never mixed:

- **Authority** (movement, collision, contacts, damage, death, targeting
  outcome) is bounded by **work caps**, never by a wall-clock abort. Aborting a
  collision or contact mid-step makes the result timing-dependent and
  therefore non-deterministic.
- **Presentation** (animation, aim, pose, cosmetics) may be bounded by a
  wall-clock slice and skipped.

Rules:

- Soft slice 0.5 ms per actor per tick for non-authoritative stages.
- Authority worst case is bounded by explicit caps: <= 64 target candidates,
  <= 2.0 ms of path work per plan tick, and the existing collision candidate
  caps.
- When an actor exceeds its slice, skip only presentation stages; the
  authoritative stages for that tick still complete.
- One slow actor may not extend the tick past the budget: if the caps are hit,
  the work is deferred to the next tick, never silently dropped.
- Emit `npc.actor.slice.exceeded` (bad) with actor, stage, ms, and skipped
  stages, at most once per actor per second.
- Emit `server.tick.deferred.authoritative` (bad) if any authoritative stage is
  ever deferred; acceptance requires zero.

Acceptance: 99 NPCs, 10 minutes: NPC AI + navigation + animation <= 1.0 ms
total per tick; authoritative NPC physics <= 3.0 ms (separate budget); 0
authoritative deferrals; 0 ticks > 100 ms.

## Director and flow field — 2026-12-01

Status: PROPOSED. This is how the group plans without 99 independent planners.

- **One Director** runs at 1-4 Hz and computes the group plan: objective, lane
  assignments, squad focus, cover slots, spawn assignments. It writes a small
  assignment table (`actor -> lane/slot/goal/target hint`).
- **One flow field** per objective and map region gives a direction per
  navigation cell. An actor's route query becomes an O(1) cell lookup; steady
  state has **zero path queries**.
- Per-actor planning is limited to <= 1/s, plus event replans (stuck, damaged,
  target died, objective changed), capped at 2 scheduled + 4 forced plans per
  tick.
- Navigation mesh and graph chunk builds run off the fixed tick (worker or
  <= 2 ms/tick) and publish atomically; actors use the last published mesh and
  the local planner while it is stale (stale limit 1 s).
- Target selection uses one actor table plus a spatial grid built once per
  tick; full-roster scans inside the per-actor loop are forbidden.

Evidence: `npc.plan.budget` (good, 1 Hz: planned, deferred, forced,
oldest_age_ms), `npc.nav.deferred` (good), `npc.flowfield.published` (good).
Bad: `npc.plan.overdue` (oldest plan older than 1.5 s), `npc.nav.on-tick`
(a build ran on the tick).

Acceptance: 99 NPCs: <= 6 plans per tick, 0 path queries in steady state, 0
nav builds on the tick, and the NPC AI/nav budget above holds.

## Decision log

- 2026-12-04 — NPC decisions get a **10 ms tick target / 6 ms think pool** and a
  deferred decide queue. Per-NPC credit is `pool / living_npcs`, minimum think
  0.1 ms, cap 2×. Movement/damage/position stay 60 Hz; when the pool is spent,
  the actor's think is deferred to the next tick with the last decision.
  Forced target-invalidation thinks are never deferred. User direction:
  10 ms hard, 5–7 ms pool, 0.1 ms minimum, queue best. Context
  `ctx-5d54e980011d` follow-up; issues `issue-067bf728d818`,
  `issue-8bfc1ca56222`.

- 2026-12-01 — Loop deadline + precise wait; authority bounded by work caps,
  presentation by slice; one Director plus flow field; plan <= 1/s per actor.
  Rationale: the loop double-sleeps after a tick, and the measured tail is one
  unbounded actor. Context: user direction 2026-12-01; audit S1/S2/N1-N6;
  `issue-8bfc1ca56222`.

- 2026-12-02 — Loop deadline + precise wait implemented and measured
  (`server.cpp`, `src/perf/precise-wait.h`, one implementation shared with
  `FramePacer`). 9-NPC run p50 59.06 Hz; 99-NPC horde 22.4 Hz with zero sleep,
  proving the loop is no longer the limiter. Context: EXE build
  `2026-12-02T06:31:40.956610Z`; runs `20261202_063240`, `20261202_063430`;
  `issue-8bfc1ca56222`.

- 2026-12-02 — Config reload policy is called at 1 Hz, not once per outer loop.
  Rationale: `config_avg_ms` measured 5.6-12 ms per loop (34-70 % of the
  budget) from 14 pollers called at 60 Hz; after the gate `config_avg_ms` is
  0.07-0.46 ms and the 0-actor period is 16.41 ms (60.16-60.82 Hz). Follow-up
  owner: replace the 14 pollers with one shared watcher and drop the duplicate
  `RoleMovementCache::pollReload` call in `server-policy-module.cpp`. Context:
  runs `20261202_071341`, `20261202_071928`, `20261202_072447`.

## Juggernaut 60-second goal evidence — 2026-12-05

Status: **PROPOSED instrumentation contract**, owner review required before
implementation. This is an additional goal-specific run and does not replace
the existing 10-minute tick-tail acceptance.

For the goal's continuous 60-second Horde interval, extend the existing
once-per-second `performance.server-tick-window` with every measured fixed-tick
`total_ms` sample in tick order, including its tick sequence. Carry the exact
sample count, first and last tick, and `window_start_steady_us` and
`window_end_steady_us` using the same host monotonic clock as the client frame
records. Keep the existing whole-tick percentiles, over-budget counts, and
phase attribution. The buffer is bounded at 600 tick samples per record; any
missing, duplicated, reordered, or truncated tick sequence invalidates the
interval.

Extend the existing once-per-second `server.tick.rate` record with first and
last tick sequence and measured `simulation_time_drift_ms` for that window.
Retain `ticks_produced`, measured `wall_seconds`, actual `hz`, dropped steps,
and accumulator state. The report derives minimum and maximum one-second Hz,
total tick count, late/missed ticks, and cumulative simulation-time drift
against the common client/server wall-clock interval. Do not infer actual rate
from a configured 60 Hz label.

The goal-specific server interval must have at least 60 seconds of common
coverage, every fixed tick at or below 16.667 ms, no dropped simulation steps,
and each measured one-second production window at 59.9–60.1 Hz. Include every
tick duration and the exact late/missed count in the report. The general server
acceptance remains at least 99.99% of ticks at or below 16.667 ms and zero ticks
over 100 ms across its stated 10-minute interval.

### Decision log

- 2026-12-05 — Retain every fixed-tick duration and measured one-second
  production rate for the goal's 60-second Juggernaut interval. Rationale: the
  current event retains percentiles and only the 12 slowest tick rows, which is
  insufficient to audit all tick timings or calculate complete wall-clock
  drift. Context: `ctx-5aadcecb7a6f`; issue `issue-8bfc1ca56222`; persistent
  goal in the user's attached objective.
- 2026-12-05 — Include per-tick budget assertions, dropped-step count, and
  common monotonic window bounds in addition to one-second production rate.
  Require each goal tick at or below 16.667 ms and zero dropped steps so a
  catch-up inside a one-second rate window cannot conceal a missed tick.
  Context: issue `issue-8bfc1ca56222`, review by `npc-phase1-proof` on
  2026-12-05.

## Work distribution boundary — 2026-12-06

Status: PROPOSED. Supplements section 7 (NPC think budget) and section 8
(parallel NPC update).

- The sim thread is the only owner of authoritative NPC/player state. Workers
  MUST solve immutable per-actor think snapshots and return results for ordered
  application on the sim thread. A worker MUST NOT mutate authoritative state.
- NPC decisions MAY run on a worker pool; movement, collision, contacts, damage,
  firing, and snapshots MUST still advance every fixed tick with the last
  decision.
- Network packet receive/parse and snapshot serialize/send MAY run off the sim
  thread. All inbound state MUST apply in deterministic tick order on the sim
  thread; a received packet MUST carry its tick/sequence and be applied exactly
  once.
- No worker result may reorder contacts or apply twice. Deterministic ordering
  and the fixed-tick order rules in `time-and-ordering.md` win over any parallel
  speedup.
- The measured gate is unchanged: 24 NPCs on `mimita-pipes` at p99 <= 10 ms and
  59.9-60.1 Hz, with zero authoritative deferral or drop.

Decision log:

- 2026-12-06 — NPC think and network I/O may run off the sim thread only as
  immutable work with ordered apply on the sim thread. Rationale: run
  `20261205_235042` measured NPC ~18 ms of a ~20 ms tick (48 Hz median) with the
  main thread owning everything. Context: `ctx-9bb848f71f7c`,
  `ctx-a3f94c7c9b85`.
