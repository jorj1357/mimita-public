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
- Summary: Spec-first pass: added active rules for actor relevance cadence (hot 60 Hz / warm ~15 Hz / cold ~1 Hz with per-tick path advance), bounded time-sliced navigation, batched collision (draft), and the pass-through projectile fast path to `npc-brain.md` and `server-tick-budget.md`, with the 2026-12-06 user decision recorded. Implemented the projectile fast path (no world/entity query or narrowphase for pure pass-through, per-tick actor capsule snapshot, O(1) chunk wall-decay signal) and the bounded nav fan (8 samples, 3 probes, 2 ms per-actor per-tick budget, resumable across ticks, AABB ray reject, `npc.nav-budget` event).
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

# Specification alignment

- Current specification paths: `docs/specs/npc-behavior/npc-brain.md` (R-NPC-RELEVANCE-01, R-NPC-NAV-01, R-NPC-COLLISION-01, R-SERVER-PROJECTILE-01, R-NPC-TICK-WINDOW-01, R-NPC-SERVER-60HZ-01), `docs/specs/performance/server-tick-budget.md` (section 9 decision and authority amendment), `config/npc-lod.json`.
- Exact requirements: hot actors 60 Hz authoritative; warm/cold lower cadence with cheap path advance; nav event-driven, capped, time-sliced, never blocking a tick; pass-through projectiles skip exact world/entity narrowphase; acceptance is the tick distribution and zero catch-up.
- Why the change follows the specification: the nav fan is now 8 samples × 3 probes under a 2 ms budget and emits `npc.nav-budget`; the projectile fast path skips the queries and reuses a per-tick capsule snapshot; the relevance rules and the authority amendment are recorded.
- Conflicts or decisions: LOD and batched collision are specified but not implemented in this slice; `R-NPC-RELEVANCE-01`/`R-NPC-COLLISION-01` carry `Pending`/draft status. The old "authority every tick" wording is explicitly amended for cold actors.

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
| `config/npc-lod.json` | absent | proposed LOD/nav numbers | config owner for rules | `Remove-Item config/npc-lod.json` |
| `src/npc/npc-navigator.h` | const unbounded fan | budgeted state fields | bounded nav | `git checkout -- src/npc/npc-navigator.h` |
| `src/npc/npc-navigator.cpp` | 16x stepping fan | 8x3 budgeted/resumable + event | remove 44 ms spike | `git checkout -- src/npc/npc-navigator.cpp` |
| `src/npc/npc-navigation.cpp` | linear ray scan | AABB reject first | cheap probes | `git checkout -- src/npc/npc-navigation.cpp` |
| `src/combat/projectile-simulation.h` | no pass-through flag/virtual | flag + chunk signal | fast path | `git checkout -- src/combat/projectile-simulation.h` |
| `src/combat/projectile-simulation.cpp` | gathers world/entity | skips for pass-through | remove 7.6 ms | `git checkout -- src/combat/projectile-simulation.cpp` |
| `src/network/server-projectiles.cpp` | per-step capsule scan | per-tick snapshot + chunk test + telemetry | remove 7.6 ms | `git checkout -- src/network/server-projectiles.cpp` |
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
- Build status: generation **1071** published (`game-g1071.dll`, rev `c018c6b6`, code hash `bef3db9e`, attempt `game-dll-20261206T184542777284Z-53d5a7`). Attempt `cdc638` compiled the nav/projectile objects but failed coherence; 1071 linked them from cache and published. The `client-perf`/`rl-physics` coherence and `music-manager.cpp` failures are recorded in the issue.
- Runtime or hot-reload evidence: pinned 24-actor `mimita-pipes` payload run `20261206_navproj_g1071` (23 NPCs + 1 headless client, server High priority, generation 1071).
- Output files: `C:\Users\guita\AppData\Local\Temp\opencode\npcperf\20261206_navproj_g1071\server-01\events.jsonl` and `...\client-01\events.jsonl`.

# Measured evidence

- Before (live baseline `20261206_170635`, gen 1067): 44.3 Hz mean / 47.4 p50; world ~20 ms/tick; projectiles 7.6 ms, NPC 7.5 ms, contact 3.1 ms; `npc.slow-update` navigator/decision 18.7 ms mean / 44.7 ms max; per-tick max p50 54.9 ms / max 200 ms.
- After (gen 1071, `20261206_navproj_g1071`, steady 18:59:40-19:00:30): `server.tick.rate` mean **59.04 Hz**, p50 **59.78**, p95 **60.38**, max 60.68, dropped 0.92/s; `performance.server-tick-window` total mean 13.08 ms, tick p50 12.00, p95 22.65; `server.world-phase-window` NPC sim 5.1 ms/tick, projectiles **1.04 ms/tick**, contact 1.79 ms; `server.projectile.tick-cost` simulation 0.64 ms per 12-step tick with `pass_through_fast_path` 12/12; `npc.nav-budget` 735 events, max **0.25 ms**, p95 0.044 ms, 8 samples / 24 probes / 0 slices / 0 deferred.
- Remaining tail (not part of this slice): `npc.slow-update` 6 events; two `physics`/`collision` spikes 56.7 ms and 96.2 ms for single actors, and three `navigator_ms` route-plan spikes 16.6-19.3 ms (the fan is bounded, the local route plan is not yet). These cause the few sub-59 windows and the 0.92 dropped steps/s. Filed as the next tail issue (append to `issue-067bf728d818`).
- Interpretation: the projectile fast path and bounded fan hit their targets (projectiles ~1 ms, nav fan <0.25 ms); the server is at the 60 Hz gate (p50 59.8 / p95 60.4). Consistency still needs the route-plan time slice and the collision spike investigation.

# Regression review

- Regression entry appended: no.
- Why this is or is not a confirmed regression: no regression observed; projectiles and nav improved by large margins. The pass-through wall-decay signal changed from exact triangle contact to an O(1) chunk test; it is a behavior approximation to record, not a regression.
- Related regression paths: none.

# Human acceptance

- Visual review: not claimed (headless client).
- Gameplay review: not claimed.
- Multiplayer review: not claimed.
- Still unverified: visual projectile/ball behavior after the wall-decay change; cold-actor LOD (specified, not implemented); route-plan time slice and collision spike fix.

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
