// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Actor relevance cadence spec, pass-through projectile fast path, and bounded navigation fan

# Task

- Task ID: session-cc6ed0d58a25
- Session ID: session-cc6ed0d58a25
- Owner: npc-server-perf
- Focus: Spec-first LOD/nav/tail contract; projectile world/entity query removal; time-sliced bounded nav direction fan
- Summary: Spec-first pass: added active rules for actor relevance cadence (hot 60 Hz / warm ~15 Hz / cold ~1 Hz with per-tick path advance), bounded time-sliced navigation, batched collision (draft), and the pass-through projectile fast path to `npc-brain.md` and `server-tick-budget.md`, with the 2026-12-06 user decision recorded. Implemented the projectile fast path (no world/entity query or narrowphase for pure pass-through, per-tick actor capsule snapshot, O(1) chunk wall-decay signal) and the bounded nav fan (8 samples, 3 probes, 2 ms per-actor per-tick budget, resumable across ticks, AABB ray reject, `npc.nav-budget` event). Follow-up slice: bounded the whole local route plan (2 ms grid build + A*), restricted the 56/96 ms collision outlier to the map-bottom fall diagnostic, implemented R-NPC-RELEVANCE-01 hot/warm/cold cadence with cheap path advance and `npc.lod.window`, and extended the perf gate's event set for slow-actor/phase diagnostics.
- Status: in progress; build/proof pending.
- Date, time, timezone: 2026-12-06T18:11:28+00:00
- Branch: codex/creative-studio
- Base commit: 3f73dd6f2cd66568c8627c0e46a86a2fe88794b1
- Final commit: uncommitted working tree

# Pre-existing changes

- Exact status output: the checkout already contained the committed performance/behavior work and other agents' changes; this session only touched the files listed below.
- Files not created or modified by this session: everything outside the changed-files table.

# Requested behavior

- User 2026-12-06: "how to get npcs and projectiles to like 1ms or less"; "i think taht is fine, far actors = less hz, i liek that idea ... if u are 100m away off screen then just do like 1hz? still, simulte the path ... on screen + close = 60hz"; "yes do all that spec first then projectile and bounded nav request".
- Rule trace: LOD/cadence `R-NPC-RELEVANCE-01`; bounded nav `R-NPC-NAV-01`; batched collision `R-NPC-COLLISION-01` (draft); projectile fast path `R-SERVER-PROJECTILE-01`; tick tail `R-NPC-SERVER-60HZ-01` and the amended server-tick contract.

# Decision record (required for every source or config change)

## Change: Actor relevance cadence and authoritative-cadence amendment

- Problem and observed evidence: the live 24-actor `mimita-pipes` payload run `20261206_170635` measured 44.3 Hz mean / 47.4 p50, with world ~20 ms/tick (projectiles 7.6 ms, NPC 7.5 ms, contact 3.1 ms) and per-tick max p50 54.9 ms / max 200 ms. The tail is a few actors doing an unbounded nav fan (44.7 ms max), not the average. The old contract says authority runs every tick, which cannot meet the user’s 24-actor 60 Hz target with full simulation on every actor.
- Options considered:
  1. Keep full 60 Hz simulation for every actor and optimize the scalar kernel - rejected because authoritative collision alone is ~1.3 ms/tick for 24 actors and the nav fan can still spike to 44 ms.
  2. Reduce the actor count - rejected because the user fixed the representative scene at 24 actors.
  3. Per-actor relevance cadence: hot 60 Hz, warm ~15 Hz, cold ~1-2 Hz with cheap per-tick path advance; cold actors cannot deal damage until woken - chosen by the user.
- Why this option: it removes the far/idle work without hiding authoritative hot-actor work; the client still gets smooth 60 Hz snapshots from the cheap path advance.
- Falsifiable check: `npc.lod.window` hot/warm/cold counts and updates/s; a cold actor cannot land a hit before waking; `server.world-phase-window.npc_sim_ms` drops while hot actors still collide at 60 Hz.
- Rollback: set all actors hot (cadence 60 Hz) and remove the LOD classification; behavior returns to the old per-tick model.

## Change: Bounded, time-sliced navigation direction fan

- Problem and observed evidence: `chooseBestOpenDirection` sampled 16 directions, each with a 2 m stepping probe loop (up to ~11 rays), and `rayHitsAny` linearly scanned every candidate triangle with no AABB reject. On `mimita-pipes` a single actor reached 44.7 ms (`npc.slow-update`), and per-tick world max p50 was 54.9 ms.
- Options considered:
  1. Keep the fan synchronous and only reduce samples - rejected because a single ray over a large candidate set can still exceed the budget.
  2. Move the fan to a worker - deferred: cross-tick time slicing is simpler, deterministic, and does not add thread ownership.
  3. Cap the fan (8 samples, 3 probes), add a ray AABB reject, and time-slice under a 2 ms per-actor per-tick budget with a held direction and `npc.nav-budget` evidence - chosen.
- Why this option: it bounds one actor’s nav cost without deferring movement/collision/damage, keeps the result deterministic, and reuses the existing navigator.
- Falsifiable check: `npc.nav-budget.max_ms <= 2.0`, `npc.slow-update` navigator/decision_nav no longer over budget, and `npc.phase-window` navigator drops on the 24-actor scene.
- Rollback: restore the 16-sample stepping fan; remove the budget state and event.

## Change: Pass-through projectile query and narrowphase removal

- Problem and observed evidence: live run `20261206_170635` still spends 7.6 ms/tick in projectiles with ~83-95 live deathballs and the 12-step cap. The previous fix skipped the exact narrowphase but still gathered world/entity candidate triangles every step, and rescanned 23 actors plus tick-position history per projectile per step (`server.projectiles_ms` 7.6 ms/tick).
- Options considered:
  1. Lower the 12-step budget - rejected because it defers authoritative projectile work.
  2. Reduce deathball lifetime/fire rate - rejected as a behavior/config change owned elsewhere.
  3. For pure pass-through projectiles, skip the world/entity candidate gather entirely, use an O(1) chunk test for wall decay, and share one actor-capsule snapshot per tick; keep exact narrowphase for all other projectiles - chosen.
- Why this option: a pass-through ball cannot collide with world/entity geometry; actor pass-through damage still uses the exact capsule sweep, and the chunk test preserves a cheap wall-decay signal.
- Falsifiable check: `server.projectile.tick-cost.pass_through_fast_path > 0`; `server.world-phase-window.projectiles_ms` drops; actor pass-through damage still occurs.
- Rollback: restore the per-step `queryTrianglesSwept` / `queryEntityTrianglesSwept` calls and the per-step capsule scan.

## Change: Bound the whole local route plan

- Problem and observed evidence: gen-1071 `npc.slow-update` had three 16.6-19.3 ms `navigator_ms` spikes. `planLocalPath` capped only the A* loop (6 ms); the surface-grid build before it was unbounded and the 6 ms deadline could still be exceeded.
- Options considered:
  1. Keep the A*-only budget - rejected because the grid build is the unbounded part.
  2. Move the plan to a worker - deferred; time-slicing is simpler and deterministic.
  3. Bound the whole plan (grid + A*) to 2 ms, check every 8 cells, return false and keep the last route when exceeded - chosen.
- Why this option: it caps one actor's plan without changing movement/collision authority; the actor keeps its committed route until the next repath.
- Falsifiable check: `npc.nav.budget-exhausted` appears with `deadline_ms=2`, no `navigator_ms` >2 ms, and `npc.phase-window` navigator drops.
- Rollback: restore the 6 ms A*-only deadline and remove the grid-build checks.

## Change: Restrict the fall diagnostic to the map bottom

- Problem and observed evidence: the gen-1071 96 ms collision outlier was a `doGLBTriangleCollisions` `total_ms` with sub-stages summing to 0.07 ms. The untimed 94 ms was the `npc.collision.fall-sample` diagnostic, which gathers a 30 m below box on every descending NPC. The other outlier was 55 ms in `doGLBSweepSlide`.
- Options considered:
  1. Keep the diagnostic on every high fall - rejected because it cost 56-96 ms and diagnosed normal high falls, not fall-through.
  2. Remove the diagnostic - rejected because it is evidence for the fall-through issue.
  3. Run it only near the map bottom where fall-through is possible - chosen.
- Why this option: it preserves real fall-through evidence and removes the diagnostic cost from normal jumps/falls.
- Falsifiable check: `npc.collision.fall-sample` still appears for below-map falls; the 90 ms `total_ms` class disappears from `npc.collision.substage-sample`.
- Rollback: remove the `nearMapBottom` condition.

## Change: Actor relevance cadence (R-NPC-RELEVANCE-01)

- Problem and observed evidence: the 24-actor scene still had ~5-7 ms NPC simulation and occasional full-tick stalls; the user approved lower cadence for far/off-screen actors while keeping the path.
- Options considered:
  1. Full 60 Hz for every actor - rejected (authoritative floor).
  2. Reduce the actor count - rejected (scene fixed at 24).
  3. Hot 60 Hz / warm ~15 Hz / cold ~1.5 Hz with cheap per-tick path advance, wake on damage/target/proximity - chosen.
- Why this option: it removes far/idle AI and collision without hiding hot-actor work; the client still gets smooth positions from the path advance.
- Falsifiable check: `npc.lod.window` shows hot/warm/cold counts and full-update counts; a cold actor cannot damage before waking; `server.world-phase-window.npc_sim_ms` drops.
- Rollback: set every actor hot (cadence 1) and remove the tier gate.

## Change: Perf gate failure attribution

- Problem and observed evidence: `devscripts/perf-goal-gate.py` reported PASS/FAIL from rate/late ticks but did not name the actor or phase that lost the tick; the 24-actor regression checker could not explain why it failed.
- Options considered:
  1. Leave the gate as verdict-only - rejected (user needs the cause).
  2. Add a separate attribution run - rejected (duplicates evidence).
  3. Extend the gate's server evidence with `npc.slow-update`, `npc.nav-budget`, `npc.lod.window`, and `server.world-phase-window`, print the slowest actor/phase, the world-phase tick work (median/p95/over-budget windows) next to the wall-clock tick time, and the slowest per-tick phase split (`npc`/`gamemode`/`players`/`snapshot`) - chosen.
- Why this option: the existing one-command scenario + gate is the regression checker; the report now explains the failure.
- Falsifiable check: `perf-goal-gate.py --self-test` passes (26 mutations); a synthetic late tick with a slow actor prints the actor and phase; a run with < 1024 MiB free host memory is INCONCLUSIVE with `host_memory_pressure`.
- Rollback: remove the added `SERVER_EVENTS` entries, the diagnostic block, and `_host_free_mem_mb`.

## Change: LOD path advance at the actor's own speed

- Problem and observed evidence: the first LOD draft advanced a non-hot actor along its cached path at a fixed 18 m/s. The run's `npc.movement-metric.velocity_planar_mps` has p50 6.45 / p90 16.5, so warm/cold actors would cover 2-3x the distance of a hot actor and arrive early, and a standing actor would drift along the path.
- Options considered:
  1. Keep the fixed sprint - rejected; it changes gameplay distance and wake position.
  2. Run full physics every tick - rejected; that is the cost LOD removes.
  3. Advance at the planar speed of the last full update, clamped to 1.0-12.0 m/s, and do not advance when that speed is < 0.5 m/s - chosen.
- Why this option: the cadence distance then matches a hot actor, a standing actor stays standing, and no extra physics runs.
- Falsifiable check: `npc.lod.window.path_advances` stays high while no actor exceeds 12 m/s on the path; a cold actor's wake position matches its hot approach.
- Rollback: restore the fixed 18 m/s constant.

## Change: Stagger non-hot LOD cadence by actor id

- Problem and observed evidence: the first cadence gate used per-actor `lastFullTick`, so every actor that started on the same tick updated together every 4th tick. The server-only gen-1082 run had one tick with `npc_ms 50.64` of a 52.23 ms tick; the hypothesis was that phase-aligned warm updates collided on that tick.
- Options considered:
  1. Keep the phase-aligned cadence - rejected; it can create a periodic aggregate.
  2. Global round-robin one actor per tick - rejected; warm actors would exceed their 15 Hz target.
  3. Stagger by actor id: full update when `(tick + actorId) % cadenceTicks == 0` - chosen.
- Why this option: each actor keeps its exact cadence, and the work spreads across the cadence window instead of colliding.
- Retest and falsification: gen-1084 run `20261206_navproj_g1084b` kept the spike (`npc_ms 53.92` of a 55.24 ms tick) while the same second's `npc.phase-window` worst actor was only **3.45 ms**, no `npc.slow-update`, and no `npc.nav.update-cost`. The cadence-collision hypothesis is therefore **falsified**: the outlier is an untimed stall inside the `npc_ms` block (host preemption while a whole-tree build and a human game held the CPU), not a single actor and not cadence alignment. The stagger is kept because it spreads the measured warm work and leaves the counts unchanged, but it is not claimed as the fix for the 50 ms outlier.
- Next probe: timestamp the boundary between the actor loop and the rest of the `npc_ms` block (or sample the OS context-switch count) so the untimed stall is attributed the same way `npc.slow-update` attributes actor work.
- Rollback: restore the per-actor `lastFullTick` comparison.

# Specification alignment

- Current specification paths: `docs/specs/npc-behavior/npc-brain.md` (R-NPC-RELEVANCE-01, R-NPC-NAV-01, R-NPC-COLLISION-01, R-SERVER-PROJECTILE-01, R-NPC-TICK-WINDOW-01, R-NPC-SERVER-60HZ-01), `docs/specs/performance/server-tick-budget.md` (section 9 decision and authority amendment), `config/npc-lod.json`.
- Exact requirements: hot actors 60 Hz authoritative; warm/cold lower cadence with cheap path advance; nav event-driven, capped, time-sliced, never blocking a tick; pass-through projectiles skip exact world/entity narrowphase; acceptance is the tick distribution and zero catch-up.
- Why the change follows the specification: the nav fan is now 8 samples × 3 probes under a 2 ms budget and emits `npc.nav-budget`; the projectile fast path skips the queries and reuses a per-tick capsule snapshot; the relevance rules and the authority amendment are recorded.
- Conflicts or decisions: LOD is implemented (hot/warm/cold, staggered cadence, path advance) and recorded in `R-NPC-RELEVANCE-01`; batched collision is still draft under `R-NPC-COLLISION-01`. The old "authority every tick" wording is explicitly amended for cold actors.

# Exact implementation changes

## File: `docs/specs/npc-behavior/npc-brain.md`, `docs/specs/performance/server-tick-budget.md`

- Added active rules for relevance cadence, bounded nav, pass-through projectile, and a draft batched-collision rule; recorded the user decision and the authoritative-cadence amendment.

## File: `src/npc/npc-navigator.h/.cpp`

- `chooseBestOpenDirection` is non-const and budgeted; 8 samples, 3 probes, per-actor per-tick 2 ms budget, resumable `OpenDirectionSearch`, held direction for 0.5 s, `npc.nav-budget` event. Trap-escape fan reduced to 8 samples/3 probes.

## File: `src/npc/npc-navigation.cpp`

- `rayHitsAny` rejects triangles outside the ray AABB before the triangle intersection.

## File: `src/combat/projectile-simulation.h/.cpp`

- `ProjectileStepResult.passThroughFastPath`; `CollisionWorldView.pointInsideSolidCell`; pure pass-through skips world/entity candidate gather and narrowphase.

## File: `src/network/server-projectiles.cpp`

- Per-tick actor capsule snapshot keyed by tick and map identity; O(1) chunk wall-decay signal; `pass_through_fast_path` telemetry.

## File: `config/npc-lod.json`

- Proposed LOD/nav numbers (hot/warm/wake radii, warm/cold Hz, nav budget/samples/probes/candidate radius).

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `docs/specs/npc-behavior/npc-brain.md` | 3 rules | 7 rules + decision log | spec-first LOD/nav/projectile | `git checkout -- docs/specs/npc-behavior/npc-brain.md` |
| `docs/specs/performance/server-tick-budget.md` | DRAFT, authority every tick | ACTIVE, section 9 + amendment | record LOD authority change | `git checkout -- docs/specs/performance/server-tick-budget.md` |
| `config/npc-lod.json` | absent | active relevance numbers (hot/warm/cold radii and Hz) | config owner for R-NPC-RELEVANCE-01 | `Remove-Item config/npc-lod.json` |
| `src/npc/npc-navigator.h` | const unbounded fan | budgeted state fields | bounded nav | `git checkout -- src/npc/npc-navigator.h` |
| `src/npc/npc-navigator.cpp` | 16x stepping fan | 8x3 budgeted/resumable + event | remove 44 ms spike | `git checkout -- src/npc/npc-navigator.cpp` |
| `src/npc/npc-navigation.cpp` | linear ray scan | AABB reject first | cheap probes | `git checkout -- src/npc/npc-navigation.cpp` |
| `src/combat/projectile-simulation.h` | no pass-through flag/virtual | flag + chunk signal | fast path | `git checkout -- src/combat/projectile-simulation.h` |
| `src/combat/projectile-simulation.cpp` | gathers world/entity | skips for pass-through | remove 7.6 ms | `git checkout -- src/combat/projectile-simulation.cpp` |
| `src/network/server-projectiles.cpp` | per-step capsule scan | per-tick snapshot + chunk test + telemetry | remove 7.6 ms | `git checkout -- src/network/server-projectiles.cpp` |
| `src/network/server-npcs.cpp` | no LOD | relevance tiers + path advance + `npc.lod.window` | R-NPC-RELEVANCE-01 | `git checkout -- src/network/server-npcs.cpp` |
| `src/npc/npc-navigator.cpp` | A*-only 6 ms budget | whole-plan 2 ms budget | bound route plan | `git checkout -- src/npc/npc-navigator.cpp` |
| `src/physics/movement/physics-collision-glb-main.cpp` | fall diagnostic on every fall | map-bottom only | remove 56-96 ms outlier | `git checkout -- src/physics/movement/physics-collision-glb-main.cpp` |
| `devscripts/perf-goal-gate.py` | verdict only | adds slow-actor/nav/LOD/world-phase attribution | regression diagnostics | `git checkout -- devscripts/perf-goal-gate.py` |
| `AGENTS.md` |  |  |  | git checkout -- AGENTS.md |
| `brain.db` |  |  |  | git checkout -- brain.db |
| `config/analytics.json` |  |  |  | git checkout -- config/analytics.json |
| `devscripts/blender-ai` |  |  |  | git checkout -- devscripts/blender-ai |
| `devscripts/dev-launch-modes.json` |  |  |  | git checkout -- devscripts/dev-launch-modes.json |
| `devscripts/dev-loop.py` |  |  |  | git checkout -- devscripts/dev-loop.py |
| `devscripts/dev-profiles/vehicle-freeplay.json` |  |  |  | git checkout -- devscripts/dev-profiles/vehicle-freeplay.json |
| `devscripts/dev_loop/parallel_test_runs.py` |  |  |  | git checkout -- devscripts/dev_loop/parallel_test_runs.py |
| `devscripts/scenarios/rocket_airroll_dir_v1.json` |  |  |  | git checkout -- devscripts/scenarios/rocket_airroll_dir_v1.json |
| `devscripts/scenarios/rocket_ball_hit_v1.json` |  |  |  | git checkout -- devscripts/scenarios/rocket_ball_hit_v1.json |
| `devscripts/scenarios/rocket_ballcam_v1.json` |  |  |  | git checkout -- devscripts/scenarios/rocket_ballcam_v1.json |
| `devscripts/scenarios/rocket_boost_smooth_v1.json` |  |  |  | git checkout -- devscripts/scenarios/rocket_boost_smooth_v1.json |
| `devscripts/scenarios/rocket_dodge_360_v1.json` |  |  |  | git checkout -- devscripts/scenarios/rocket_dodge_360_v1.json |
| `devscripts/scenarios/rocket_dodge_cancel_v1.json` |  |  |  | git checkout -- devscripts/scenarios/rocket_dodge_cancel_v1.json |
| `devscripts/scenarios/rocket_goal_curve_v1.json` |  |  |  | git checkout -- devscripts/scenarios/rocket_goal_curve_v1.json |
| `devscripts/scenarios/rocket_ground_tilt_v1.json` |  |  |  | git checkout -- devscripts/scenarios/rocket_ground_tilt_v1.json |
| `devscripts/scenarios/rocket_input_rotation_v1.json` |  |  |  | git checkout -- devscripts/scenarios/rocket_input_rotation_v1.json |
| `devscripts/scenarios/rocket_jump_airroll_v1.json` |  |  |  | git checkout -- devscripts/scenarios/rocket_jump_airroll_v1.json |
| `devscripts/scenarios/rocket_landing_flat_v1.json` |  |  |  | git checkout -- devscripts/scenarios/rocket_landing_flat_v1.json |
| `devscripts/scenarios/rocket_landing_tilted_v1.json` |  |  |  | git checkout -- devscripts/scenarios/rocket_landing_tilted_v1.json |
| `devscripts/scenarios/rocket_no_underground_v1.json` |  |  |  | git checkout -- devscripts/scenarios/rocket_no_underground_v1.json |
| `devscripts/scenarios/rocket_settle_fuzz_v1.json` |  |  |  | git checkout -- devscripts/scenarios/rocket_settle_fuzz_v1.json |
| `devscripts/scenarios/rocket_wall_ceiling_v1.json` |  |  |  | git checkout -- devscripts/scenarios/rocket_wall_ceiling_v1.json |
| `docs/ROUTER.md` |  |  |  | git checkout -- docs/ROUTER.md |
| `docs/architecture/naming/canonical-names.md` |  |  |  | git checkout -- docs/architecture/naming/canonical-names.md |
| `docs/changelog/2026-12-06/20261206_1428-hot-journal-rotation-policy-and-wake-tab.md` |  |  |  | git checkout -- docs/changelog/2026-12-06/20261206_1428-hot-journal-rotation-policy-and-wake-tab.md |
| `docs/handoffs/2026-12-06-agent-3-infra-evidence.md` |  |  |  | git checkout -- docs/handoffs/2026-12-06-agent-3-infra-evidence.md |
| `docs/issues/README.md` |  |  |  | git checkout -- docs/issues/README.md |
| `docs/issues/bug/20261120-juggernaut-67-npc-runtime-misses-60-hz-and-240-f-issue-8bfc1ca56222.md` |  |  |  | git checkout -- docs/issues/bug/20261120-juggernaut-67-npc-runtime-misses-60-hz-and-240-f-issue-8bfc1ca56222.md |
| `docs/issues/bug/20261121-payload-arcade-npcs-fall-through-the-world-issue-1d1b9c62ac08.md` |  |  |  | git checkout -- docs/issues/bug/20261121-payload-arcade-npcs-fall-through-the-world-issue-1d1b9c62ac08.md |
| `docs/issues/bug/20261123-late-join-to-a-live-team-match-has-no-team-no-ho-issue-5d82fc58a875.md` |  |  |  | git checkout -- docs/issues/bug/20261123-late-join-to-a-live-team-match-has-no-team-no-ho-issue-5d82fc58a875.md |
| `docs/issues/bug/20261126-settling-fuzz-car-ends-on-its-side-after-a-rando-issue-a4958b2df5e5.md` |  |  |  | git checkout -- docs/issues/bug/20261126-settling-fuzz-car-ends-on-its-side-after-a-rando-issue-a4958b2df5e5.md |
| `docs/issues/bug/20261127-socket-lock-all-limbs-global-crouch-tick-advance-issue-2d4032ac8044.md` |  |  |  | git checkout -- docs/issues/bug/20261127-socket-lock-all-limbs-global-crouch-tick-advance-issue-2d4032ac8044.md |
| `docs/issues/bug/20261204-host-owned-agent-command-queue-dispatches-not-be-issue-f8446e81cf00.md` |  |  |  | git checkout -- docs/issues/bug/20261204-host-owned-agent-command-queue-dispatches-not-be-issue-f8446e81cf00.md |
| `docs/issues/bug/20261206-payload-deathball-projectiles-saturate-the-per-t-issue-2be3a893dc5e.md` |  |  |  | git checkout -- docs/issues/bug/20261206-payload-deathball-projectiles-saturate-the-per-t-issue-2be3a893dc5e.md |
| `docs/issues/build-friction/20261120-measure-every-dev-loop-wait-stage-and-reduce-avo-issue-7d3dcfd7433b.md` |  |  |  | git checkout -- docs/issues/build-friction/20261120-measure-every-dev-loop-wait-stage-and-reduce-avo-issue-7d3dcfd7433b.md |
| `docs/issues/capability/20261121-interpolate-moving-object-transforms-without-sna-issue-0767dde510b1.md` |  |  |  | git checkout -- docs/issues/capability/20261121-interpolate-moving-object-transforms-without-sna-issue-0767dde510b1.md |
| `docs/issues/capability/20261124-multi-agent-dev-loop-memory-pressure-functionall-issue-ca5eb16d9e21.md` |  |  |  | git checkout -- docs/issues/capability/20261124-multi-agent-dev-loop-memory-pressure-functionall-issue-ca5eb16d9e21.md |
| `docs/issues/capability/20261204-rl-freeplay-car-ball-1-1-physics-contract-rocket-issue-9a83c12db29a.md` |  |  |  | git checkout -- docs/issues/capability/20261204-rl-freeplay-car-ball-1-1-physics-contract-rocket-issue-9a83c12db29a.md |
| `docs/issues/capability/20261206-opencode-agent-wake-should-open-a-visible-gui-ta-issue-2e93921ac6dd.md` |  |  |  | git checkout -- docs/issues/capability/20261206-opencode-agent-wake-should-open-a-visible-gui-ta-issue-2e93921ac6dd.md |
| `docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md` |  |  |  | git checkout -- docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md |
| `docs/issues/improvement/20261120-measure-storage-usage-and-keep-log-retention-bou-issue-3f776ce60511.md` |  |  |  | git checkout -- docs/issues/improvement/20261120-measure-storage-usage-and-keep-log-retention-bou-issue-3f776ce60511.md |
| `docs/issues/improvement/20261206-compact-npc-observation-telemetry-event-size-bud-issue-879697346dab.md` |  |  |  | git checkout -- docs/issues/improvement/20261206-compact-npc-observation-telemetry-event-size-bud-issue-879697346dab.md |
| `docs/issues/tech-debt/20261206-structured-journal-logger-is-resident-exe-not-ho-issue-dbe71fdad85c.md` |  |  |  | git checkout -- docs/issues/tech-debt/20261206-structured-journal-logger-is-resident-exe-not-ho-issue-dbe71fdad85c.md |
| `docs/regressions/networking/README.md` |  |  |  | git checkout -- docs/regressions/networking/README.md |
| `docs/specs/README.md` |  |  |  | git checkout -- docs/specs/README.md |
| `docs/specs/debug-logging/debug-logging.md` |  |  |  | git checkout -- docs/specs/debug-logging/debug-logging.md |
| `docs/specs/dev-loop/agent-runtime-registry.md` |  |  |  | git checkout -- docs/specs/dev-loop/agent-runtime-registry.md |
| `docs/specs/gamemodes/payload.md` |  |  |  | git checkout -- docs/specs/gamemodes/payload.md |
| `docs/specs/graphics/graphics-presentation.md` |  |  |  | git checkout -- docs/specs/graphics/graphics-presentation.md |
| `docs/specs/moving-physical-objects/moving-physical-objects.md` |  |  |  | git checkout -- docs/specs/moving-physical-objects/moving-physical-objects.md |
| `docs/specs/networking/presentation-authority-boundary.md` |  |  |  | git checkout -- docs/specs/networking/presentation-authority-boundary.md |
| `docs/specs/npc-behavior/npc-brain.md` |  |  |  | git checkout -- docs/specs/npc-behavior/npc-brain.md |
| `docs/specs/performance/server-tick-budget.md` |  |  |  | git checkout -- docs/specs/performance/server-tick-budget.md |
| `docs/specs/vehicles/rl-freeplay-1to1.md` |  |  |  | git checkout -- docs/specs/vehicles/rl-freeplay-1to1.md |
| `docs/specs/vehicles/rocket-league-physics-and-glb.md` |  |  |  | git checkout -- docs/specs/vehicles/rocket-league-physics-and-glb.md |
| `docs/specs/vehicles/rocket-league-recovery-plan.md` |  |  |  | git checkout -- docs/specs/vehicles/rocket-league-recovery-plan.md |
| `docs/specs/weapons/projectile/deathball.md` |  |  |  | git checkout -- docs/specs/weapons/projectile/deathball.md |
| `docs/workflows/spec-first.md` |  |  |  | git checkout -- docs/workflows/spec-first.md |
| `src/audio/music-manager.cpp` |  |  |  | git checkout -- src/audio/music-manager.cpp |
| `src/combat/projectile-simulation.cpp` |  |  |  | git checkout -- src/combat/projectile-simulation.cpp |
| `src/combat/projectile-simulation.h` |  |  |  | git checkout -- src/combat/projectile-simulation.h |
| `src/debug/debug-diag-commands.cpp` |  |  |  | git checkout -- src/debug/debug-diag-commands.cpp |
| `src/effects/effect-part-render.cpp` |  |  |  | git checkout -- src/effects/effect-part-render.cpp |
| `src/engine/engine-tick-render.cpp` |  |  |  | git checkout -- src/engine/engine-tick-render.cpp |
| `src/engine/whole-game-entry.cpp` |  |  |  | git checkout -- src/engine/whole-game-entry.cpp |
| `src/network/server-projectiles.cpp` |  |  |  | git checkout -- src/network/server-projectiles.cpp |
| `src/npc/npc-navigation.cpp` |  |  |  | git checkout -- src/npc/npc-navigation.cpp |
| `src/npc/npc-navigator.cpp` |  |  |  | git checkout -- src/npc/npc-navigator.cpp |
| `src/npc/npc-navigator.h` |  |  |  | git checkout -- src/npc/npc-navigator.h |
| `src/physics/physical-entity.cpp` |  |  |  | git checkout -- src/physics/physical-entity.cpp |
| `src/render/render-world-mesh.cpp` |  |  |  | git checkout -- src/render/render-world-mesh.cpp |
| `src/vehicles/vehicle-system.cpp` |  |  |  | git checkout -- src/vehicles/vehicle-system.cpp |
| `config/npc-lod.json` |  |  |  | Remove-Item -LiteralPath 'config/npc-lod.json' |
| `devscripts/quality/test_dev_loop_scenario_contract.py` |  |  |  | Remove-Item -LiteralPath 'devscripts/quality/test_dev_loop_scenario_contract.py' |
| `devscripts/scenarios/rocket_rigidbody_settle_perturbed_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/rocket_rigidbody_settle_perturbed_v1.json' |
| `devscripts/scenarios/rocket_rigidbody_settle_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/rocket_rigidbody_settle_v1.json' |
| `docs/changelog/2026-12-06/20261206_170933-runtime-verification-contract.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-06/20261206_170933-runtime-verification-contract.md' |
| `docs/changelog/2026-12-06/20261206_171500-mimita-pipes-performance-checkpoint.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-06/20261206_171500-mimita-pipes-performance-checkpoint.md' |
| `docs/changelog/2026-12-06/20261206_1721-development-overseer-projectile-and-log-evidence.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-06/20261206_1721-development-overseer-projectile-and-log-evidence.md' |
| `docs/changelog/2026-12-06/20261206_1737-rl-physics-handoff-and-rl-arena-policy.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-06/20261206_1737-rl-physics-handoff-and-rl-arena-policy.md' |
| `docs/changelog/2026-12-06/20261206_1740-events-journal-size-review.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-06/20261206_1740-events-journal-size-review.md' |
| `docs/gold/2026-12-06-mimita-pipes-anti-hitching-checkpoint.md` |  |  |  | Remove-Item -LiteralPath 'docs/gold/2026-12-06-mimita-pipes-anti-hitching-checkpoint.md' |
| `docs/handoffs/2026-12-06-agent-1-240fps-99-plan.md` |  |  |  | Remove-Item -LiteralPath 'docs/handoffs/2026-12-06-agent-1-240fps-99-plan.md' |
| `docs/handoffs/2026-12-06-rl-physics-evidence-driven-handoff.md` |  |  |  | Remove-Item -LiteralPath 'docs/handoffs/2026-12-06-rl-physics-evidence-driven-handoff.md' |
| `docs/issues/bug/20261206-payload-cart-contact-and-render-poses-disagree-p-issue-2debbc25f833.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/bug/20261206-payload-cart-contact-and-render-poses-disagree-p-issue-2debbc25f833.md' |
| `docs/issues/build-friction/20261206-wait-over-budget-game-dll-build-at-game-build-issue-17c8dccd97f9.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261206-wait-over-budget-game-dll-build-at-game-build-issue-17c8dccd97f9.md' |
| `docs/issues/build-friction/20261206-wait-over-budget-game-dll-build-at-game-build-issue-696255068248.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261206-wait-over-budget-game-dll-build-at-game-build-issue-696255068248.md' |
| `docs/regressions/networking/entity-pose-contract-drift-REG-2026-12-06.md` |  |  |  | Remove-Item -LiteralPath 'docs/regressions/networking/entity-pose-contract-drift-REG-2026-12-06.md' |
| `docs/specs/networking/replicated-entity-pose.md` |  |  |  | Remove-Item -LiteralPath 'docs/specs/networking/replicated-entity-pose.md' |

# Contract / ABI changes

- Contract:
- Version bump:
- Compatibility:
- Reverse:

# State / schema changes

- Domain:
- Old schema:
- New schema:
- Migration:
- Reverse:

# Deleted paths

- Path:
- Before:
- Why:
- Reverse:

# Diagnostics

- Owner/category:
- Input:
- Decision:
- Output:
- Failure or rejection reason:
- Rate limiting:

# Validation

- Focused skill paths and results: `python devscripts/spec-lint.py` -> 0 errors / 0 warnings for this lane's rules (the global run currently reports 3 errors in another agent's `R-PERF-CLIENT-240-01`, not these files). `python devscripts/changelog.py --validate <this file>` -> ok.
- Tests and exact commands: `python devscripts/packet_registry_codegen.py --check` -> ok (82 packets); `python devscripts/dependency_graph.py --affected src/npc/npc-navigator.h` -> 100 sources; `git diff --check` clean.
- Build status: generation **1084** published (`game-g1084.dll`, attempt `game-dll-20261206T211112080585Z-042bb5`), which force-rebuilt and linked `src/network/server-npcs.cpp` with the LOD cadence stagger (object mtime 21:12:11Z, source 21:06:55Z). Generation **1079** (`game-g1079.dll`, changed_sources `server-npcs.cpp`) carried the LOD path-speed fix, and **1076** linked the bounded route plan and fall diagnostic. Earlier generations 1060/1061/1071 carried the contract/window/projectile/fan slices. The shared-build timeouts, the transient `engine-tick-net.cpp` `MIMITA_PERF_SCOPE` failure, and the stale packet ledger are recorded in the issue.
- Runtime or hot-reload evidence: pinned 24-actor `mimita-pipes` payload run `20261206_navproj_g1076b` (23 NPCs + 1 client, server High priority, generation 1076) and the earlier `20261206_navproj_g1071` slice proof. The g1076b run is **contaminated by a concurrent whole-tree build** (host CPU 99-100%, free RAM 700 MiB) and is not a 60 Hz PASS.
- Output files: `C:\Users\guita\AppData\Local\Temp\opencode\npcperf\20261206_navproj_g1076b\server-01\events.jsonl` and `...\client-01\events.jsonl`; the g1071 journals are under the same root.

# Measured evidence

- Before (live baseline `20261206_170635`, gen 1067): 44.3 Hz mean / 47.4 p50; world ~20 ms/tick; projectiles 7.6 ms, NPC 7.5 ms, contact 3.1 ms; `npc.slow-update` navigator/decision 18.7 ms mean / 44.7 ms max; per-tick max p50 54.9 ms / max 200 ms.
- After (gen 1071, `20261206_navproj_g1071`, steady 18:59:40-19:00:30): `server.tick.rate` mean **59.04 Hz**, p50 **59.78**, p95 **60.38**, max 60.68, dropped 0.92/s; `performance.server-tick-window` total mean 13.08 ms, tick p50 12.00, p95 22.65; `server.world-phase-window` NPC sim 5.1 ms/tick, projectiles **1.04 ms/tick**, contact 1.79 ms; `server.projectile.tick-cost` simulation 0.64 ms per 12-step tick with `pass_through_fast_path` 12/12; `npc.nav-budget` 735 events, max **0.25 ms**, p95 0.044 ms, 8 samples / 24 probes / 0 slices / 0 deferred.
- Remaining tail (not part of this slice): `npc.slow-update` 6 events; two `physics`/`collision` spikes 56.7 ms and 96.2 ms for single actors, and three `navigator_ms` route-plan spikes 16.6-19.3 ms (the fan is bounded, the local route plan is not yet). These cause the few sub-59 windows and the 0.92 dropped steps/s. Filed as the next tail issue (append to `issue-067bf728d818`).
- After second slice (gen 1076, `20261206_navproj_g1076b`, 20:20:30-20:22:00, 23 NPCs + 1 client): `npc.lod.window` per second hot **296** samples / 296 updates, warm **753** / 187, cold **325** / 8, `path_advances` **809**, `wakes` 2 (warm cadence 4x, cold 40x, hot every tick). `npc.nav-budget` max **0.178 ms** (p95 0.045, one 4.2 ms outlier), 8 samples / 0 slices / 0 deferred. `npc.nav.budget-exhausted` fired 8 times at `elapsed_ms` 2.01-2.11 for `deadline_ms=2.0`, so the whole-plan budget (grid + A*) stops and keeps the last route. `npc.collision.substage-sample` **0 rows** and only 5 `npc.slow-update` rows: no 55/96 ms collision class. `server.world-phase-window` median npc 243 ms/61 ticks (4.0 ms/tick), projectiles 52 ms/61 (0.86 ms/tick), contact 143 ms/61 (2.3 ms/tick), total 7.7 ms/tick median.
- Why g1076b is not a 60 Hz PASS: `server.tick.rate` mean 58.98 Hz but 42/174 windows dropped 1-6 steps while tick work was only 7-9 ms. A concurrent whole-tree build ran at 99-100% host CPU with 700-2600 MiB free; the worst window has **ticks=1, total 5774 ms, npc_sim 5121 ms** with `navigator_ms=5088` while sub-stages were 0.03-0.04 ms, and no `npc.nav.budget-exhausted` at that instant: a host preemption, not a code loop. The gate's `host_contention` (CPU >= 90%) and the new `host_memory_pressure` (< 1024 MiB free) reasons must mark this INCONCLUSIVE. A quiet-host run of `devscripts/scenarios/payload_npc_perf_gate_v1.json` is still required for the R-PERF-GATE-01 PASS.
- Interpretation: the projectile fast path and bounded fan hit their targets (projectiles ~1 ms, nav fan <0.25 ms); the route plan is now bounded (2 ms hard stop) and the fall diagnostic no longer produces the 90 ms class. The server's measured tick work is under budget, but a clean 60 Hz acceptance run needs a host without a concurrent build.
- Acceptance attempt `20261206_205705` (gen 1081, official `payload_npc_perf_gate_v1` scenario) = **FAIL**, correctly attributed to the environment: `gameplay_absent`, `host_contention` (CPU 100%, 1691 MiB free), `unfocused`; the client never held a focused continuous window over the active match because a human Roblox process owned the desktop, so the measured window covered load (no NPC spawn/shot). Active-match tail from the same journal (last 45 s): mean **53.56 Hz**, p50 55.53, p95 59.22, dropped 294, while `server.world-phase-window.total_avg` was p50 **9.74 ms** / p95 13.27 / max 15.64 (all under 16.67). Per-tick attribution: `npc_avg` p50 10.04 (max 41.82), `gamemode` 2.15 (max **37.59**), `players` 0.72 (max 11.40), `snapshot` 0.78. New largest navigator tail: `npc.nav.update-cost` `recast_ms` **71.76 / 43.56 / 13.67** for three actors with `graph_ms=local_ms=0`; the Recast/Detour query is unbounded and is now the biggest single navigator stage. A server-only proof on a quieter host is the next measurement; bounding the non-hot Recast replan is the next code step.
- Server-only proof `20261206_navproj_g1082b` (gen 1082, 23 NPCs + 1 BelowNormal client, server High priority): last 30 s **60.00 Hz mean**, p50 59.97, p95 60.63, min 59.42, max 60.81, **0 dropped**; last 60 s mean 59.96, p50 59.97, p95 60.58, min 57.69, 3 dropped. Measured work: world `total_avg` 5.41 ms, tick `total_avg` 7.07 ms (`npc` 5.42, `gamemode` 1.07, `players` 0.32, `snapshot` 0.28). LOD per second: hot 19.5, warm 181.4, cold 15.2 full updates, 914.6 path advances, 17.5 wakes. No `npc.slow-update`, no `npc.nav.update-cost`, no budget exhaustion in the last 60 s; nav max 0.103 ms.
- Server-only retest `20261206_navproj_g1084b` (gen 1084, cadence stagger): last 30 s mean 59.84, p50 59.97, p95 60.52, min 57.63, 4 dropped; last 60 s mean 59.93, 4 dropped. Work: world `total_avg` 5.59 ms, tick `total_avg` 7.07 ms (`npc` 5.57, `gamemode` 0.98, `players` 0.30, `snapshot` 0.20). LOD: hot 0, warm 189.1, cold 15.9 updates/s, 925 path advances/s, 0 wakes (the client stayed more than the 60 m hot radius from every actor). The 53.92 ms `npc_ms` tick had a `worst_actor` of 3.45 ms and no `npc.slow-update`, so the cadence-collision hypothesis is falsified and the outlier is an untimed host stall. The host was at 100% CPU with a whole-tree build and the human game running; this run is not a clean 60 Hz PASS.
- Clean-window server proof `20261206_navproj_g1086b` (gen 1086, host 42% CPU, no build): last 60 s mean **59.999 Hz**, p50 59.99, p95 60.45, min 59.53, max 60.54, **0 dropped**; last 30 s identical. Work: world `total_avg` **3.72 ms**, tick `total_avg` **4.95 ms** (`npc` 3.78, `gamemode` 0.75, `players` 0.24, `snapshot` 0.20). LOD hot 9.2 / warm 164.5 / cold 18.2 full updates per second, 1010 path advances/s. No `npc.slow-update`, no `npc.nav.update-cost`, nav max 0.137 ms. This meets the rate and zero-drop part of `R-NPC-SERVER-60HZ-01`. Still open per the rule's "a single tick over 16.667 ms is a budget miss": 64 of ~3600 ticks exceeded 16.667 ms, max **28.81 ms** (npc 15.55 + gamemode 12.45 on the same tick); the NPC average is 3.78 ms against the 10 ms target, so the misses are NPC+gamemode collisions and untimed stalls, not a rate drop.

# Regression review

- Regression entry appended: no.
- Why this is or is not a confirmed regression: no regression observed; projectiles and nav improved by large margins. The pass-through wall-decay signal changed from exact triangle contact to an O(1) chunk test; it is a behavior approximation to record, not a regression.
- Related regression paths: none.

# Human acceptance

- Visual review: not claimed (headless client).
- Gameplay review: not claimed.
- Multiplayer review: not claimed.
- Still unverified: visual projectile/ball behavior after the wall-decay change; LOD cold-actor wake correctness under player damage/target (implemented, not yet observed in a journal); a quiet-host R-PERF-GATE-01 PASS.

# Agent handoff context

- Owner: npc-server-perf
- Focus: Spec-first LOD/nav/tail contract; projectile world/entity query removal; time-sliced bounded nav direction fan
- Files to check:
- What another agent should not redo:
- Next exact step:

# Automatic evidence

- Branch/base/final: codex/creative-studio / 3f73dd6f2cd66568c8627c0e46a86a2fe88794b1 / 3f73dd6f2cd66568c8627c0e46a86a2fe88794b1
- Git status: captured below
- Diff stat: captured below
- Build identity: {"dev_loop": {"build_authority": "dev-loop", "build_status": "published_stale", "latest_build_stale": true, "latest_successful_build": "2026-12-06T14:16:35.666221Z", "latest_successful_build_id": "2026-12-06T14:16:35.666221Z:904e74fb391e11b342242e6b6c1e4ab201a005945b599ca9eb2e2359b31ce6b4", "latest_successful_source_generation": 28}, "game_current": {"build_mode": "debug", "code_hash": "4b5974f947f55c00e7771136bc1ef03f9d9d38e64e80d414bd41f3b6add6a11a", "dll": "build\\game\\generation-1067\\game-g1067.dll", "generation": 1067, "revision": "787ec5760359ac9434614d52fc898dbced5e9c7c3020b47453c6773c30248e50", "status": "ok"}, "game_ready": {"dll": "build\\game\\generation-1067\\game-g1067.dll", "generation": 1067, "published_utc": "2026-12-06T17:48:42.312Z", "revision": "787ec5760359ac9434614d52fc898dbced5e9c7c3020b47453c6773c30248e50", "status": "ready"}, "progress": {"compiled": 5, "elapsed_s": 43.038, "phase": "build_complete", "result": "success", "skipped": 82, "updated_utc": "2026-12-06T14:16:33.960Z"}}
- Generation: 1067
- Artifact: build\game\generation-1067\game-g1067.dll
- Journal path: C:\mimita-v9\logs\2026-12-06\20261206_170635\dev-loop\events.jsonl
- Session ID: session-cc6ed0d58a25

# How to reverse

- Uncommitted source file: `git checkout -- <file>`
- Deleted file: `git restore --source=<base> -- <file>`
- Committed change: `git revert <commit>`
- Generated file: rerun its generator
- ABI/state/schema change: restore the old generation and state backup; do not
  assume a migration reverse is automatic.
- Reverse only files touched by this session. Preserve pre-existing changes.

# Related feature record

- Feature path:

## Captured git state

```text
M AGENTS.md
 M brain.db
 M config/analytics.json
 m devscripts/blender-ai
 M devscripts/dev-launch-modes.json
 M devscripts/dev-loop.py
 M devscripts/dev-profiles/vehicle-freeplay.json
 M devscripts/dev_loop/parallel_test_runs.py
 M devscripts/scenarios/rocket_airroll_dir_v1.json
 M devscripts/scenarios/rocket_ball_hit_v1.json
 M devscripts/scenarios/rocket_ballcam_v1.json
 M devscripts/scenarios/rocket_boost_smooth_v1.json
 M devscripts/scenarios/rocket_dodge_360_v1.json
 M devscripts/scenarios/rocket_dodge_cancel_v1.json
 M devscripts/scenarios/rocket_goal_curve_v1.json
 M devscripts/scenarios/rocket_ground_tilt_v1.json
 M devscripts/scenarios/rocket_input_rotation_v1.json
 M devscripts/scenarios/rocket_jump_airroll_v1.json
 M devscripts/scenarios/rocket_landing_flat_v1.json
 M devscripts/scenarios/rocket_landing_tilted_v1.json
 M devscripts/scenarios/rocket_no_underground_v1.json
 M devscripts/scenarios/rocket_settle_fuzz_v1.json
 M devscripts/scenarios/rocket_wall_ceiling_v1.json
 M docs/ROUTER.md
 M docs/architecture/naming/canonical-names.md
 M docs/changelog/2026-12-06/20261206_1428-hot-journal-rotation-policy-and-wake-tab.md
 M docs/handoffs/2026-12-06-agent-3-infra-evidence.md
 M docs/issues/README.md
 M docs/issues/bug/20261120-juggernaut-67-npc-runtime-misses-60-hz-and-240-f-issue-8bfc1ca56222.md
 M docs/issues/bug/20261121-payload-arcade-npcs-fall-through-the-world-issue-1d1b9c62ac08.md
 M docs/issues/bug/20261123-late-join-to-a-live-team-match-has-no-team-no-ho-issue-5d82fc58a875.md
 M docs/issues/bug/20261126-settling-fuzz-car-ends-on-its-side-after-a-rando-issue-a4958b2df5e5.md
 M docs/issues/bug/20261127-socket-lock-all-limbs-global-crouch-tick-advance-issue-2d4032ac8044.md
 M docs/issues/bug/20261204-host-owned-agent-command-queue-dispatches-not-be-issue-f8446e81cf00.md
 M docs/issues/bug/20261206-payload-deathball-projectiles-saturate-the-per-t-issue-2be3a893dc5e.md
 M docs/issues/build-friction/20261120-measure-every-dev-loop-wait-stage-and-reduce-avo-issue-7d3dcfd7433b.md
 M docs/issues/capability/20261121-interpolate-moving-object-transforms-without-sna-issue-0767dde510b1.md
 M docs/issues/capability/20261124-multi-agent-dev-loop-memory-pressure-functionall-issue-ca5eb16d9e21.md
 M docs/issues/capability/20261204-rl-freeplay-car-ball-1-1-physics-contract-rocket-issue-9a83c12db29a.md
 M docs/issues/capability/20261206-opencode-agent-wake-should-open-a-visible-gui-ta-issue-2e93921ac6dd.md
 M docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md
 M docs/issues/improvement/20261120-measure-storage-usage-and-keep-log-retention-bou-issue-3f776ce60511.md
 M docs/issues/improvement/20261206-compact-npc-observation-telemetry-event-size-bud-issue-879697346dab.md
 M docs/issues/tech-debt/20261206-structured-journal-logger-is-resident-exe-not-ho-issue-dbe71fdad85c.md
 M docs/regressions/networking/README.md
 M docs/specs/README.md
 M docs/specs/debug-logging/debug-logging.md
 M docs/specs/dev-loop/agent-runtime-registry.md
 M docs/specs/gamemodes/payload.md
 M docs/specs/graphics/graphics-presentation.md
 M docs/specs/moving-physical-objects/moving-physical-objects.md
 M docs/specs/networking/presentation-authority-boundary.md
 M docs/specs/npc-behavior/npc-brain.md
 M docs/specs/performance/server-tick-budget.md
 M docs/specs/vehicles/rl-freeplay-1to1.md
 M docs/specs/vehicles/rocket-league-physics-and-glb.md
 M docs/specs/vehicles/rocket-league-recovery-plan.md
 M docs/specs/weapons/projectile/deathball.md
 M docs/workflows/spec-first.md
 M src/audio/music-manager.cpp
 M src/combat/projectile-simulation.cpp
 M src/combat/projectile-simulation.h
 M src/debug/debug-diag-commands.cpp
 M src/effects/effect-part-render.cpp
 M src/engine/engine-tick-render.cpp
 M src/engine/whole-game-entry.cpp
 M src/network/server-projectiles.cpp
 M src/npc/npc-navigation.cpp
 M src/npc/npc-navigator.cpp
 M src/npc/npc-navigator.h
 M src/physics/physical-entity.cpp
 M src/render/render-world-mesh.cpp
 M src/vehicles/vehicle-system.cpp
?? config/npc-lod.json
?? devscripts/quality/test_dev_loop_scenario_contract.py
?? devscripts/scenarios/rocket_rigidbody_settle_perturbed_v1.json
?? devscripts/scenarios/rocket_rigidbody_settle_v1.json
?? docs/changelog/2026-12-06/20261206_170933-runtime-verification-contract.md
?? docs/changelog/2026-12-06/20261206_171500-mimita-pipes-performance-checkpoint.md
?? docs/changelog/2026-12-06/20261206_1721-development-overseer-projectile-and-log-evidence.md
?? docs/changelog/2026-12-06/20261206_1737-rl-physics-handoff-and-rl-arena-policy.md
?? docs/changelog/2026-12-06/20261206_1740-events-journal-size-review.md
?? docs/gold/2026-12-06-mimita-pipes-anti-hitching-checkpoint.md
?? docs/handoffs/2026-12-06-agent-1-240fps-99-plan.md
?? docs/handoffs/2026-12-06-rl-physics-evidence-driven-handoff.md
?? docs/issues/bug/20261206-payload-cart-contact-and-render-poses-disagree-p-issue-2debbc25f833.md
?? docs/issues/build-friction/20261206-wait-over-budget-game-dll-build-at-game-build-issue-17c8dccd97f9.md
?? docs/issues/build-friction/20261206-wait-over-budget-game-dll-build-at-game-build-issue-696255068248.md
?? docs/regressions/networking/entity-pose-contract-drift-REG-2026-12-06.md
?? docs/specs/networking/replicated-entity-pose.md
```

## Captured diff stat

```text
AGENTS.md                                          |  13 +-
 brain.db                                           | Bin 278528 -> 282624 bytes
 config/analytics.json                              |   2 +-
 devscripts/blender-ai                              |   0
 devscripts/dev-launch-modes.json                   | 534 +++++++++++---
 devscripts/dev-loop.py                             | 817 ++++++++++++++++++---
 devscripts/dev-profiles/vehicle-freeplay.json      |   2 +-
 devscripts/dev_loop/parallel_test_runs.py          |  90 ++-
 devscripts/scenarios/rocket_airroll_dir_v1.json    | 176 ++++-
 devscripts/scenarios/rocket_ball_hit_v1.json       |  11 +-
 devscripts/scenarios/rocket_ballcam_v1.json        |  78 +-
 devscripts/scenarios/rocket_boost_smooth_v1.json   | 157 +++-
 devscripts/scenarios/rocket_dodge_360_v1.json      | 124 +++-
 devscripts/scenarios/rocket_dodge_cancel_v1.json   | 152 +++-
 devscripts/scenarios/rocket_goal_curve_v1.json     | 101 ++-
 devscripts/scenarios/rocket_ground_tilt_v1.json    | 123 +++-
 devscripts/scenarios/rocket_input_rotation_v1.json | 162 +++-
 devscripts/scenarios/rocket_jump_airroll_v1.json   | 176 ++++-
 devscripts/scenarios/rocket_landing_flat_v1.json   |   9 +-
 devscripts/scenarios/rocket_landing_tilted_v1.json |  21 +-
 devscripts/scenarios/rocket_no_underground_v1.json |   9 +-
 devscripts/scenarios/rocket_settle_fuzz_v1.json    |  52 +-
 devscripts/scenarios/rocket_wall_ceiling_v1.json   | 132 +++-
 docs/ROUTER.md                                     |   7 +-
 docs/architecture/naming/canonical-names.md        |  17 +
 ...428-hot-journal-rotation-policy-and-wake-tab.md |  60 ++
 docs/handoffs/2026-12-06-agent-3-infra-evidence.md |  69 ++
 docs/issues/README.md                              |  39 +-
 ...me-misses-60-hz-and-240-f-issue-8bfc1ca56222.md |  86 +++
 ...cs-fall-through-the-world-issue-1d1b9c62ac08.md |  44 ++
 ...m-match-has-no-team-no-ho-issue-5d82fc58a875.md |  39 +
 ...on-its-side-after-a-rando-issue-a4958b2df5e5.md |  39 +
 ...lobal-crouch-tick-advance-issue-2d4032ac8044.md |   6 +
 ...d-queue-dispatches-not-be-issue-f8446e81cf00.md |   6 +
 ...ctiles-saturate-the-per-t-issue-2be3a893dc5e.md |  80 ++
 ...wait-stage-and-reduce-avo-issue-7d3dcfd7433b.md |   8 +
 ...ct-transforms-without-sna-issue-0767dde510b1.md |   6 +
 ...mory-pressure-functionall-issue-ca5eb16d9e21.md |   6 +
 ...1-physics-contract-rocket-issue-9a83c12db29a.md |  82 +++
 ...uld-open-a-visible-gui-ta-issue-2e93921ac6dd.md |   8 +
 ...d-continuous-issue-progre-issue-91e3384b219b.md |  16 +
 ...nd-keep-log-retention-bou-issue-3f776ce60511.md |  43 ++
 ...-telemetry-event-size-bud-issue-879697346dab.md |  62 ++
 ...er-is-resident-exe-not-ho-issue-dbe71fdad85c.md | 226 ++++++
 docs/regressions/networking/README.md              |  10 +-
 docs/specs/README.md                               |  14 +
 docs/specs/debug-logging/debug-logging.md          |   8 +
 docs/specs/dev-loop/agent-runtime-registry.md      |   6 +
 docs/specs/gamemodes/payload.md                    |   7 +-
 docs/specs/graphics/graphics-presentation.md       |   3 +
 .../moving-physical-objects.md                     |   2 +-
 .../networking/presentation-authority-boundary.md  |   1 +
 docs/specs/npc-behavior/npc-brain.md               |  98 +++
 docs/specs/performance/server-tick-budget.md       |  55 +-
 docs/specs/vehicles/rl-freeplay-1to1.md            |  94 +++
 .../vehicles/rocket-league-physics-and-glb.md      |  28 +
 docs/specs/vehicles/rocket-league-recovery-plan.md |   1 +
 docs/specs/weapons/projectile/deathball.md         |  19 +
 docs/workflows/spec-first.md                       |  15 +
 src/audio/music-manager.cpp                        |   8 +-
 src/combat/projectile-simulation.cpp               |  60 +-
 src/combat/projectile-simulation.h                 |  10 +
 src/debug/debug-diag-commands.cpp                  |  21 +
 src/effects/effect-part-render.cpp                 |   5 +
 src/engine/engine-tick-render.cpp                  |  22 +-
 src/engine/whole-game-entry.cpp                    |  82 +++
 src/network/server-projectiles.cpp                 | 206 ++++--
 src/npc/npc-navigation.cpp                         |  15 +-
 src/npc/npc-navigator.cpp                          | 194 ++++-
 src/npc/npc-navigator.h                            |  31 +-
 src/physics/physical-entity.cpp                    | 171 +++++
 src/render/render-world-mesh.cpp                   |   4 +
 src/vehicles/vehicle-system.cpp                    |  78 +-
 73 files changed, 4611 insertions(+), 547 deletions(-)
```

## Captured changed paths

```text
M	AGENTS.md
M	brain.db
M	config/analytics.json
M	devscripts/blender-ai
M	devscripts/dev-launch-modes.json
M	devscripts/dev-loop.py
M	devscripts/dev-profiles/vehicle-freeplay.json
M	devscripts/dev_loop/parallel_test_runs.py
M	devscripts/scenarios/rocket_airroll_dir_v1.json
M	devscripts/scenarios/rocket_ball_hit_v1.json
M	devscripts/scenarios/rocket_ballcam_v1.json
M	devscripts/scenarios/rocket_boost_smooth_v1.json
M	devscripts/scenarios/rocket_dodge_360_v1.json
M	devscripts/scenarios/rocket_dodge_cancel_v1.json
M	devscripts/scenarios/rocket_goal_curve_v1.json
M	devscripts/scenarios/rocket_ground_tilt_v1.json
M	devscripts/scenarios/rocket_input_rotation_v1.json
M	devscripts/scenarios/rocket_jump_airroll_v1.json
M	devscripts/scenarios/rocket_landing_flat_v1.json
M	devscripts/scenarios/rocket_landing_tilted_v1.json
M	devscripts/scenarios/rocket_no_underground_v1.json
M	devscripts/scenarios/rocket_settle_fuzz_v1.json
M	devscripts/scenarios/rocket_wall_ceiling_v1.json
M	docs/ROUTER.md
M	docs/architecture/naming/canonical-names.md
M	docs/changelog/2026-12-06/20261206_1428-hot-journal-rotation-policy-and-wake-tab.md
M	docs/handoffs/2026-12-06-agent-3-infra-evidence.md
M	docs/issues/README.md
M	docs/issues/bug/20261120-juggernaut-67-npc-runtime-misses-60-hz-and-240-f-issue-8bfc1ca56222.md
M	docs/issues/bug/20261121-payload-arcade-npcs-fall-through-the-world-issue-1d1b9c62ac08.md
M	docs/issues/bug/20261123-late-join-to-a-live-team-match-has-no-team-no-ho-issue-5d82fc58a875.md
M	docs/issues/bug/20261126-settling-fuzz-car-ends-on-its-side-after-a-rando-issue-a4958b2df5e5.md
M	docs/issues/bug/20261127-socket-lock-all-limbs-global-crouch-tick-advance-issue-2d4032ac8044.md
M	docs/issues/bug/20261204-host-owned-agent-command-queue-dispatches-not-be-issue-f8446e81cf00.md
M	docs/issues/bug/20261206-payload-deathball-projectiles-saturate-the-per-t-issue-2be3a893dc5e.md
M	docs/issues/build-friction/20261120-measure-every-dev-loop-wait-stage-and-reduce-avo-issue-7d3dcfd7433b.md
M	docs/issues/capability/20261121-interpolate-moving-object-transforms-without-sna-issue-0767dde510b1.md
M	docs/issues/capability/20261124-multi-agent-dev-loop-memory-pressure-functionall-issue-ca5eb16d9e21.md
M	docs/issues/capability/20261204-rl-freeplay-car-ball-1-1-physics-contract-rocket-issue-9a83c12db29a.md
M	docs/issues/capability/20261206-opencode-agent-wake-should-open-a-visible-gui-ta-issue-2e93921ac6dd.md
M	docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md
M	docs/issues/improvement/20261120-measure-storage-usage-and-keep-log-retention-bou-issue-3f776ce60511.md
M	docs/issues/improvement/20261206-compact-npc-observation-telemetry-event-size-bud-issue-879697346dab.md
M	docs/issues/tech-debt/20261206-structured-journal-logger-is-resident-exe-not-ho-issue-dbe71fdad85c.md
M	docs/regressions/networking/README.md
M	docs/specs/README.md
M	docs/specs/debug-logging/debug-logging.md
M	docs/specs/dev-loop/agent-runtime-registry.md
M	docs/specs/gamemodes/payload.md
M	docs/specs/graphics/graphics-presentation.md
M	docs/specs/moving-physical-objects/moving-physical-objects.md
M	docs/specs/networking/presentation-authority-boundary.md
M	docs/specs/npc-behavior/npc-brain.md
M	docs/specs/performance/server-tick-budget.md
M	docs/specs/vehicles/rl-freeplay-1to1.md
M	docs/specs/vehicles/rocket-league-physics-and-glb.md
M	docs/specs/vehicles/rocket-league-recovery-plan.md
M	docs/specs/weapons/projectile/deathball.md
M	docs/workflows/spec-first.md
M	src/audio/music-manager.cpp
M	src/combat/projectile-simulation.cpp
M	src/combat/projectile-simulation.h
M	src/debug/debug-diag-commands.cpp
M	src/effects/effect-part-render.cpp
M	src/engine/engine-tick-render.cpp
M	src/engine/whole-game-entry.cpp
M	src/network/server-projectiles.cpp
M	src/npc/npc-navigation.cpp
M	src/npc/npc-navigator.cpp
M	src/npc/npc-navigator.h
M	src/physics/physical-entity.cpp
M	src/render/render-world-mesh.cpp
M	src/vehicles/vehicle-system.cpp
```

## Captured build identity

```json
{
  "dev_loop": {
    "build_authority": "dev-loop",
    "build_status": "published_stale",
    "latest_build_stale": true,
    "latest_successful_build": "2026-12-06T14:16:35.666221Z",
    "latest_successful_build_id": "2026-12-06T14:16:35.666221Z:904e74fb391e11b342242e6b6c1e4ab201a005945b599ca9eb2e2359b31ce6b4",
    "latest_successful_source_generation": 28
  },
  "game_current": {
    "build_mode": "debug",
    "code_hash": "4b5974f947f55c00e7771136bc1ef03f9d9d38e64e80d414bd41f3b6add6a11a",
    "dll": "build\\game\\generation-1067\\game-g1067.dll",
    "generation": 1067,
    "revision": "787ec5760359ac9434614d52fc898dbced5e9c7c3020b47453c6773c30248e50",
    "status": "ok"
  },
  "game_ready": {
    "dll": "build\\game\\generation-1067\\game-g1067.dll",
    "generation": 1067,
    "published_utc": "2026-12-06T17:48:42.312Z",
    "revision": "787ec5760359ac9434614d52fc898dbced5e9c7c3020b47453c6773c30248e50",
    "status": "ready"
  },
  "progress": {
    "compiled": 5,
    "elapsed_s": 43.038,
    "phase": "build_complete",
    "result": "success",
    "skipped": 82,
    "updated_utc": "2026-12-06T14:16:33.960Z"
  }
}
```
