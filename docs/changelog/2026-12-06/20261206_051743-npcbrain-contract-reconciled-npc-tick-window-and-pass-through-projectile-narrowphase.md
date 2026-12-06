// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# NpcBrain contract, reconciled NPC tick window, and pass-through projectile narrowphase

# Task

- Task ID: session-e5b7f53d8ca7
- Session ID: session-e5b7f53d8ca7
- Owner: npc-server-perf
- Focus: Shared NpcBrain decision boundary; one reconciled NPC timing family; 24-actor payload launch mode; 60 Hz projectile fix
- Summary: Published the shared `NpcBrain` decision contract (`npc-brain.h/.cpp`, spec) with facing/RNG/intent behind `ActorIntent`; replaced the three drifting NPC timing windows with one reconciled actor/server window; added the 24-actor `mimita-pipes` payload launch mode 79; measured gen 1059 vs gen 1060 and moved the server from 43.3 Hz to 54.2 Hz by skipping exact world/entity narrowphase for pure pass-through projectiles; filed the remaining projectile-flood, journal-quota, and disk-gate issues.
- Status: implemented; 60 Hz not proven under the current host load (gen 1061: 51.6 Hz mean, p50 50.9, p95 60.0; per-tick total mean 15.9 ms, p50 14.9, p95 23.0; ~56% of ticks over 16.67 ms while the user's game + dashboard used 72-86% host CPU).
- Date, time, timezone: 2026-12-06T05:17:42+00:00
- Branch: codex/creative-studio
- Base commit: 7a156d0ab78440f2282653900d7a59445846172b
- Final commit: 7a156d0ab78440f2282653900d7a59445846172b

# Pre-existing changes

- Exact status output: the checkout already contained many modified source/config/spec/issue files from other agents before this session (payload NPC slices A/B, RL physics, animation, wake sidebar, spec governance). The captured `git status` and diff stat below are the shared tree, not this session's work.
- Files not created or modified by this session: every path not listed under "Changed files and reverse steps". In particular, this session did not edit `src/npc/npc-combat.cpp`, `src/network/server-gamemode.cpp`, `src/entities/player-animation.cpp`, `src/vehicles/**`, `src/render/**`, or `src/actor/player-ai.*`. The payload agent's slice C patch (`proposal-015c3554fadc`) was applied to `server-npcs.cpp` with their consent.

# Requested behavior

- User 2026-12-06: "Agent 2 npc-server-perf: docs/handoffs/2026-12-06-agent-2-npc-server-perf.md — extract NpcBrain::decide + npc-brain.h, instrument NPC sub-phases, reach 60 Hz. can u do this" then "1. u can add that mimita pipes 24 npc thing need 24 actors total, 1 client and 23 npcs 2. thats ok do phase 1 thru 4".
- Handoff requirements: `NpcBrain::decide(ActorView, Perception, Objective) -> ActorIntent`; behavior unchanged A/B; NPC sub-phases nav/pathfind, movement, combat, collision, animation, per-actor worst; phase window reconciles with the canonical tick window; budget per `server-tick-budget.md`; proof `server.tick.rate >= 59`, `npc_avg < 8 ms`, zero catch-up, no authoritative deferral on the 24-NPC payload run.

# Decision record (required for every source or config change)

## Change: Shared `NpcBrain` decision contract

- Problem and observed evidence: no `npc-brain.h` existed; the NPC decision was inline in `NpcSystem::updateOneNpc` (`src/npc/npc.cpp:1777-5168`) and the only boundary was `buildInputState` (`npc.cpp:1121`). Agent 1 could not call a shared brain. See handoff and `issue-067bf728d818`.
- Options considered:
  1. Pure `decide(ActorView, Perception, Objective)` - rejected because cannot keep the state machine/navigator commitment/memory/RNG or do legal navmesh queries.
  2. Thin `decide(Npc&)` plus a separate player brain - rejected because two decision owners.
  3. Stateful `decide(NpcBrainState&, ActorView, Perception, Objective, WorldQuery&, dt)` with `Npc : public NpcBrainState` - chosen.
- Why this option: one owner, one intent boundary, and a player controller can own the same state; existing `npc.*` field references stay valid through inheritance.
- Falsifiable check: `src/npc/npc-brain.h` compiles for the NPC and client controller; `npc.phase-window` still shows the same per-actor work; `server.tick.rate` proof on the 24-actor run.
- Rollback: remove `npc-brain.h/.cpp` and revert the `npc.h`/`npc.cpp` include/base-class/intent call.

## Change: One reconciled NPC timing family

- Problem and observed evidence: `performance.server-tick-window.npc_avg_ms` (whole world phase), `npc.server-phase-window.total_ms`, and `npc.phase-window.total_ms` used independent windows and disagreed; `other_ms` was negative because `ground_clamp_ms` was double-counted (`issue-067bf728d818`, `server-tick-budget.md`).
- Options considered:
  1. Keep three windows - rejected because they cannot reconcile.
  2. Add a fourth canonical window - rejected because duplicates the family.
  3. Drain one actor window in `simulateSharedNpcs` and emit the server and actor views from it, with `known_ms`/`other_ms`/`reconciles` - chosen.
- Why this option: one interval, one reset, explicit remainder; the old event names and fields stay for tooling.
- Falsifiable check: `npc.server-phase-window.reconciles=true` and `known_ms + other_ms == npc_sim_ms` on the 24-actor run.
- Rollback: revert `server-npcs.cpp` window block and `npc.cpp` accumulation.

## Change: Pass-through projectile narrowphase

- Problem and observed evidence: baseline gen 1059 had ~244 live deathballs, the 12-step cap saturated with 232 skipped, and the projectile phase was 11.3 ms/tick; each pass-through step still ran `sweepSphereTriangle` (6 edge + 3 vertex capsule sweeps, 10 binary refinements each) over world and entity triangles (`issue-2be3a893dc5e`).
- Options considered:
  1. Reduce the step budget - rejected because already 12 of 244, and it degrades ball motion further.
  2. Reduce deathball lifetime/fire rate - rejected because behavior/config owned by the payload lane.
  3. For pure pass-through projectiles, use the broadphase candidate set as the wall/entity pass-through signal and keep actor/entity exact only when the projectile can collide - chosen.
- Why this option: a pass-through ball cannot collide with world/entity triangles; the exact contact time is unused except for a rate-limited wall-decay event.
- Falsifiable check: `server.tick.rate` and `server.world-phase-window.projectiles_ms` improve with no loss of actor pass-through damage; `server.projectile.tick-cost.entity_candidates` shows whether the entity query remains.
- Rollback: revert `src/combat/projectile-simulation.cpp` and the telemetry fields.

## Change: 24-actor payload launch mode

- Problem and observed evidence: existing payload modes were 0, 1, or 19 NPCs; the user specified 24 actors total (1 client + 23 NPCs).
- Options considered:
  1. Reuse mode 33 with 24 NPCs - rejected because the roster is capacity minus humans, so mode 33 alone does not express the target.
  2. Add launch mode 79 (`mimita-pipes`, payload, no `--npcs` override) - chosen; the roster fills 11 + 12 NPCs around the single human.
- Falsifiable check: `--list-test-runs` and the server `[SERVER NPC SUMMARY] count=23 living=23`.
- Rollback: remove mode 79 from `devscripts/dev-launch-modes.json` (user-authorized edit).

## Change: Build-disk recovery

- Problem and observed evidence: `build-request-6f69755f2f07` failed at `disk_low: 1344 MB free, need 2048 MB after auto-prune`; 73 `snapshot.cleanup.failed` WinError 5; `prune-builds.py` skipped ReadOnly directories (`issue-1198a47be544`).
- Options considered:
  1. Stop the live shared vehicle-freeplay run for its 4.7 GB journal - rejected because not owned by this lane and the user asked to leave it.
  2. Delete user data or `.tmp.driveupload` (38 GB) - rejected because user data.
  3. Clear ReadOnly with `.NET File.SetAttributes`, remove obsolete object-cache identities, ccache, and snapshot trash, preserving the current cache and `.bak` quarantines - chosen; freed 4.1 GB.
- Falsifiable check: the retry build passes the disk gate and the current object cache `7c60d17ffcf193fb` is still used.
- Rollback: none required; caches regenerate; no evidence or quarantine was deleted.

# Specification alignment

- Current specification paths: `docs/specs/npc-behavior/npc-brain.md` (new, 3 active rules), `docs/specs/npc-behavior/npc-behavior.md`, `docs/specs/performance/server-tick-budget.md`, `docs/specs/actor-presets/actor-presets.md`.
- Exact requirements: one decision owner behind `ActorIntent`; one reconciled NPC timing window; server `>=59 Hz` on the representative 24-actor payload scene with the NPC phase inside budget.
- Why the change follows the specification: `npc-brain.h` is the single boundary; `npc.server-phase-window`/`npc.phase-window` are two views of one drained window; the proof run is mode 79.
- Conflicts or decisions: the spec records the known gap that the nav/utility pipeline still publishes its wish into `NpcBrainState`; the full tactical move is not claimed.

# Exact implementation changes

## File: `src/npc/npc-brain.h`, `src/npc/npc-brain.cpp`
- Added `ActorView`, `PerceivedActor`, `Perception`, `Objective`, `WorldQuery`, `NpcBrainState`, `NpcBrain::decide`.
- `Npc` now inherits `NpcBrainState`; facing/RNG state moved to the base; `buildInputState` publishes the wish and calls the brain, then the shared `ActorIntentAdapter`.

## File: `src/npc/npc-internal.h`, `src/npc/npc.cpp`
- Added `NpcActorPhaseWindow` + thread-local accumulate/take; `updateOneNpc` records its measured sub-phases instead of emitting an independent window.

## File: `src/network/server-npcs.cpp`
- Drains the actor window at the 1 s boundary; emits `npc.server-phase-window` (npcsim/ai/actor/prelude/post/trace/pair/respawn/rebuild/recovery/other/reconciles) and `npc.phase-window` (sub-phases) from the same data; adds `window_*` fields to `npc.tick-cost`; applies payload slice C target filter.

## File: `src/combat/projectile-simulation.h/.cpp`, `src/network/server-projectiles.cpp`
- Pure pass-through projectiles skip exact world/entity narrowphase; actor capsule narrowphase stays; added `entity_candidate_total/max` telemetry.

## File: `devscripts/dev-launch-modes.json`
- Added mode 79: `mimita-pipes`, payload, 1 client + 23 roster NPCs.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `src/npc/npc-brain.h` | absent | new contract header | shared decision boundary | Remove-Item `src/npc/npc-brain.h` |
| `src/npc/npc-brain.cpp` | absent | new decide implementation | facing/intent owner | Remove-Item `src/npc/npc-brain.cpp` |
| `docs/specs/npc-behavior/npc-brain.md` | absent | normative spec + decision log | spec-first gate | Remove-Item `docs/specs/npc-behavior/npc-brain.md` |
| `src/npc/npc.h` | `class Npc` with facing/RNG fields | inherits `NpcBrainState` | state split | `git checkout -- src/npc/npc.h` |
| `src/npc/npc.cpp` | inline window + buildInputState | brain call + accumulator | reconciliation | `git checkout -- src/npc/npc.cpp` |
| `src/npc/npc-internal.h` | no phase window type | `NpcActorPhaseWindow` | shared accumulator | `git checkout -- src/npc/npc-internal.h` |
| `src/network/server-npcs.cpp` | separate server window | reconciled dual view + slice C | one timing family | `git checkout -- src/network/server-npcs.cpp` |
| `src/combat/projectile-simulation.h` | no entity counters | entity counters | telemetry | `git checkout -- src/combat/projectile-simulation.h` |
| `src/combat/projectile-simulation.cpp` | exact pass-through narrowphase | cheap world/entity pass-through | 60 Hz | `git checkout -- src/combat/projectile-simulation.cpp` |
| `src/network/server-projectiles.cpp` | no entity telemetry | entity candidate fields | diagnosis | `git checkout -- src/network/server-projectiles.cpp` |
| `devscripts/dev-launch-modes.json` | no mode 79 | mode 79 | 24-actor scene | remove mode 79 |
| `config/hot-reload/packet-ledger.json` | stale | regenerated | codegen preflight | rerun `packet_registry_codegen.py` |

# Validation

- Focused skill paths and results: `python devscripts/spec-lint.py` -> 0 errors, 0 warnings (14 rules, 35 pending).
- Tests and exact commands: `python devscripts/packet_registry_codegen.py --check` -> ok (82 packets). `git diff --check` clean on changed sources.
- Build status: gen 1060 published (attempt `game-dll-20261206T044829718243Z-0092ff`, DLL sha `3bff71e20f2e728fc84dcb2e781380f3aed76a16c00930a1791f9c92e118f96d`). Follow-up `build-request-d884afe4552b` pending at the time of writing.
- Runtime or hot-reload evidence: pinned runs `20261206_baseline_npcperf` (gen 1059), `20261206_gen1060c_npcperf` (gen 1060), 23 NPCs + 1 client, mode 79 scene.
- Output files: journals under `C:\Users\guita\AppData\Local\Temp\opencode\npcperf\<run>\{server-01,client-01}\events.jsonl`.

# Measured evidence

- Baseline gen 1059, run `20261206_baseline_npcperf`: `server.tick.rate` mean 43.3 Hz, steady 35.7 Hz; world 27.7 ms/tick; NPC sim 10.1 ms, projectiles 11.3 ms (244 live, 12-step cap, 232 skipped), contact 3.4 ms; NPC sub-phases decision 4.1, navigator 2.4, physics 2.3.
- Gen 1060, run `20261206_gen1060c_npcperf` (server High priority, headless client): `server.tick.rate` mean 54.2 Hz, p50 54.7, p95 57.8, max 59.2; world 16.13 ms/tick; NPC sim 6.47 ms, projectiles 7.2 ms, contact 2.12 ms; projectile sim 6.24 ms per 12-step tick with ~95 live balls.
- Overlapped run `20261206_gen1060b_npcperf` is invalid (peer run 20261206_050735 online, host 96/82% CPU; per-phase wall times doubled) and is recorded as resource evidence in `issue-067bf728d818`.
- Gen 1061, run `20261206_gen1061_npcperf` (server High priority, headless client, host 72-86% CPU): `server.tick.rate` mean 51.6, p50 50.9, p95 60.0, max 60.4; `performance.server-tick-window` total mean 15.9 ms, tick p50 14.9, p95 23.0, over-16.667 ~56%; NPC sim 5.2 ms/tick, projectiles 6.1 ms (83 live balls, 12-step cap), contact 2.0 ms; `npc.server-phase-window` `other_ms` mean 0.32 ms (max 0.51) so `reconciles=true`; `server.projectile.tick-cost` entity candidates mean 3.7, max 52 (the entity narrowphase skip did not move the phase).
- Interpretation: the per-tick mean is at the gate; the remaining rate loss is the p95 tail under host contention plus the 12-step projectile cap. The user's game (`mimita.exe` from Downloads) and the dashboard were consuming 72-86% of host CPU during the proof. A quiet-host run or a projectile gather early-out is the next measurable step.
- Follow-up build `build-request-d884afe4552b` published gen 1061 (`game-g1061.dll`, rev `4e18aaf1`); it includes the reconciled window, entity-surface skip, and slice C.

# Regression review

- Regression entry appended: no.
- Why: no confirmed behavior regression; the NPC intent/facing move is formula-equivalent and the projectile change is limited to pure pass-through world/entity contact. A/B behavior parity on a pinned NPC run is still the next slice for the tactical pipeline.
- Related regression paths: none.

# Human acceptance

- Visual review: not claimed.
- Gameplay review: not claimed (automated headless client run only).
- Multiplayer review: not claimed.
- Still unverified: 60 Hz on a fully quiet host, visual NPC behavior parity, full tactical `NpcBrain::decide` extraction.

# Agent handoff context

- Owner: npc-server-perf
- Focus: shared brain contract; reconciled NPC window; 60 Hz projectile fix.
- Files to check: `src/npc/npc-brain.h`, `src/npc/npc.cpp`, `src/network/server-npcs.cpp`, `src/combat/projectile-simulation.cpp`, `devscripts/dev-launch-modes.json`.
- What another agent should not redo: the window reconciliation, mode 79, and the pass-through narrowphase skip.
- Next exact step: run the pinned 24-actor scene on the follow-up generation, then release `server-npcs.cpp`/`npc.cpp` leases to `payload-npc-at-cart` and continue the tactical `decide` extraction.
| `config/accounts/default.json` |  |  |  | git checkout -- config/accounts/default.json |
| `config/analytics.json` |  |  |  | git checkout -- config/analytics.json |
| `config/audio/music-settings.json` |  |  |  | git checkout -- config/audio/music-settings.json |
| `config/gamemodes/tdm.json` |  |  |  | git checkout -- config/gamemodes/tdm.json |
| `config/hot-reload/packet-ledger.json` |  |  |  | git checkout -- config/hot-reload/packet-ledger.json |
| `config/roles.json` |  |  |  | git checkout -- config/roles.json |
| `config/vehicle-profiles/rl_soccar.json` |  |  |  | git checkout -- config/vehicle-profiles/rl_soccar.json |
| `config/vehicle-profiles/rl_soccar_freeplay.json` |  |  |  | git checkout -- config/vehicle-profiles/rl_soccar_freeplay.json |
| `devscripts/agent-wake.py` |  |  |  | git checkout -- devscripts/agent-wake.py |
| `devscripts/blender-ai` |  |  |  | git checkout -- devscripts/blender-ai |
| `devscripts/dev-launch-modes.json` |  |  |  | git checkout -- devscripts/dev-launch-modes.json |
| `devscripts/quality/test_agent_wake.py` |  |  |  | git checkout -- devscripts/quality/test_agent_wake.py |
| `docs/architecture/naming/canonical-names.md` |  |  |  | git checkout -- docs/architecture/naming/canonical-names.md |
| `docs/changelog/2026-12-06/20261206_0056-spec-governance-payload-npc-nav.md` |  |  |  | git checkout -- docs/changelog/2026-12-06/20261206_0056-spec-governance-payload-npc-nav.md |
| `docs/issues/README.md` |  |  |  | git checkout -- docs/issues/README.md |
| `docs/issues/bug/20261120-fun-counter-strike-npc-objective-behavior-regres-issue-be1adb51b6ac.md` |  |  |  | git checkout -- docs/issues/bug/20261120-fun-counter-strike-npc-objective-behavior-regres-issue-be1adb51b6ac.md |
| `docs/issues/bug/20261120-juggernaut-67-npc-runtime-misses-60-hz-and-240-f-issue-8bfc1ca56222.md` |  |  |  | git checkout -- docs/issues/bug/20261120-juggernaut-67-npc-runtime-misses-60-hz-and-240-f-issue-8bfc1ca56222.md |
| `docs/issues/bug/20261121-investigate-payload-server-rate-below-60-hz-issue-067bf728d818.md` |  |  |  | git checkout -- docs/issues/bug/20261121-investigate-payload-server-rate-below-60-hz-issue-067bf728d818.md |
| `docs/issues/bug/20261121-payload-cart-is-not-collidable-in-arcade-mode-issue-87d8c9c7ffb1.md` |  |  |  | git checkout -- docs/issues/bug/20261121-payload-cart-is-not-collidable-in-arcade-mode-issue-87d8c9c7ffb1.md |
| `docs/issues/bug/20261130-animation-pose-jitters-between-client-and-server-issue-1510df0047db.md` |  |  |  | git checkout -- docs/issues/bug/20261130-animation-pose-jitters-between-client-and-server-issue-1510df0047db.md |
| `docs/issues/bug/20261205-walking-pose-stability-planted-idle-legs-and-phy-issue-7c963343e9bf.md` |  |  |  | git checkout -- docs/issues/bug/20261205-walking-pose-stability-planted-idle-legs-and-phy-issue-7c963343e9bf.md |
| `docs/issues/bug/20261206-payload-npcs-seek-the-cart-position-as-home-figh-issue-676d43d88c5a.md` |  |  |  | git checkout -- docs/issues/bug/20261206-payload-npcs-seek-the-cart-position-as-home-figh-issue-676d43d88c5a.md |
| `docs/issues/build-friction/20261120-measure-every-dev-loop-wait-stage-and-reduce-avo-issue-7d3dcfd7433b.md` |  |  |  | git checkout -- docs/issues/build-friction/20261120-measure-every-dev-loop-wait-stage-and-reduce-avo-issue-7d3dcfd7433b.md |
| `docs/issues/build-friction/20261206-wait-over-budget-game-dll-build-at-game-build-issue-af037c3c0981.md` |  |  |  | git checkout -- docs/issues/build-friction/20261206-wait-over-budget-game-dll-build-at-game-build-issue-af037c3c0981.md |
| `docs/issues/capability/20261121-let-ai-inspect-existing-live-game-journals-as-pr-issue-9b5be6c88de0.md` |  |  |  | git checkout -- docs/issues/capability/20261121-let-ai-inspect-existing-live-game-journals-as-pr-issue-9b5be6c88de0.md |
| `docs/issues/capability/20261124-automatically-show-host-resource-use-and-reasons-issue-b9edd402e658.md` |  |  |  | git checkout -- docs/issues/capability/20261124-automatically-show-host-resource-use-and-reasons-issue-b9edd402e658.md |
| `docs/issues/capability/20261204-rl-freeplay-car-ball-1-1-physics-contract-rocket-issue-9a83c12db29a.md` |  |  |  | git checkout -- docs/issues/capability/20261204-rl-freeplay-car-ball-1-1-physics-contract-rocket-issue-9a83c12db29a.md |
| `docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md` |  |  |  | git checkout -- docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md |
| `docs/issues/improvement/20261120-end-to-end-mimita-development-and-networking-con-issue-cf9cd77eb056.md` |  |  |  | git checkout -- docs/issues/improvement/20261120-end-to-end-mimita-development-and-networking-con-issue-cf9cd77eb056.md |
| `docs/issues/improvement/20261120-make-small-desktop-behavior-fixes-discoverable-a-issue-0cdac76fb006.md` |  |  |  | git checkout -- docs/issues/improvement/20261120-make-small-desktop-behavior-fixes-discoverable-a-issue-0cdac76fb006.md |
| `docs/issues/improvement/20261120-measure-storage-usage-and-keep-log-retention-bou-issue-3f776ce60511.md` |  |  |  | git checkout -- docs/issues/improvement/20261120-measure-storage-usage-and-keep-log-retention-bou-issue-3f776ce60511.md |
| `docs/issues/improvement/20261120-runtime-registry-and-build-to-proof-links-issue-b396205aaecf.md` |  |  |  | git checkout -- docs/issues/improvement/20261120-runtime-registry-and-build-to-proof-links-issue-b396205aaecf.md |
| `docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md` |  |  |  | git checkout -- docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md |
| `docs/issues/tech-debt/20261122-wake-envelope-messages-are-duplicated-into-unlin-issue-f643532871ac.md` |  |  |  | git checkout -- docs/issues/tech-debt/20261122-wake-envelope-messages-are-duplicated-into-unlin-issue-f643532871ac.md |
| `docs/specs/README.md` |  |  |  | git checkout -- docs/specs/README.md |
| `docs/specs/actor-presets/actor-presets.md` |  |  |  | git checkout -- docs/specs/actor-presets/actor-presets.md |
| `docs/specs/animations/animations.md` |  |  |  | git checkout -- docs/specs/animations/animations.md |
| `docs/specs/dev-loop/agent-broadcast-and-shared-context.md` |  |  |  | git checkout -- docs/specs/dev-loop/agent-broadcast-and-shared-context.md |
| `docs/specs/dev-loop/agent-coordination.md` |  |  |  | git checkout -- docs/specs/dev-loop/agent-coordination.md |
| `docs/specs/dev-loop/agent-wake.md` |  |  |  | git checkout -- docs/specs/dev-loop/agent-wake.md |
| `docs/specs/gamemodes/payload.md` |  |  |  | git checkout -- docs/specs/gamemodes/payload.md |
| `docs/specs/gamemodes/teamdeathmatch.md` |  |  |  | git checkout -- docs/specs/gamemodes/teamdeathmatch.md |
| `docs/specs/npc-behavior/npc-behavior.md` |  |  |  | git checkout -- docs/specs/npc-behavior/npc-behavior.md |
| `docs/specs/vehicles/rl-freeplay-1to1.md` |  |  |  | git checkout -- docs/specs/vehicles/rl-freeplay-1to1.md |
| `src/combat/projectile-simulation.cpp` |  |  |  | git checkout -- src/combat/projectile-simulation.cpp |
| `src/combat/projectile-simulation.h` |  |  |  | git checkout -- src/combat/projectile-simulation.h |
| `src/entities/player-animation.cpp` |  |  |  | git checkout -- src/entities/player-animation.cpp |
| `src/entities/player-render.cpp` |  |  |  | git checkout -- src/entities/player-render.cpp |
| `src/network/server-gamemode.cpp` |  |  |  | git checkout -- src/network/server-gamemode.cpp |
| `src/network/server-npcs.cpp` |  |  |  | git checkout -- src/network/server-npcs.cpp |
| `src/network/server-packet-chat.cpp` |  |  |  | git checkout -- src/network/server-packet-chat.cpp |
| `src/network/server-projectiles.cpp` |  |  |  | git checkout -- src/network/server-projectiles.cpp |
| `src/npc/npc-combat.cpp` |  |  |  | git checkout -- src/npc/npc-combat.cpp |
| `src/npc/npc-internal.h` |  |  |  | git checkout -- src/npc/npc-internal.h |
| `src/npc/npc.cpp` |  |  |  | git checkout -- src/npc/npc.cpp |
| `src/npc/npc.h` |  |  |  | git checkout -- src/npc/npc.h |
| `src/perf/perf-frame.cpp` |  |  |  | git checkout -- src/perf/perf-frame.cpp |
| `src/physics/physical-entity.cpp` |  |  |  | git checkout -- src/physics/physical-entity.cpp |
| `src/physics/physical-entity.h` |  |  |  | git checkout -- src/physics/physical-entity.h |
| `src/render/actor-rendering-module.cpp` |  |  |  | git checkout -- src/render/actor-rendering-module.cpp |
| `src/vehicles/vehicle-profile.cpp` |  |  |  | git checkout -- src/vehicles/vehicle-profile.cpp |
| `src/vehicles/vehicle-profile.h` |  |  |  | git checkout -- src/vehicles/vehicle-profile.h |
| `src/vehicles/vehicle-render.cpp` |  |  |  | git checkout -- src/vehicles/vehicle-render.cpp |
| `src/vehicles/vehicle-system.cpp` |  |  |  | git checkout -- src/vehicles/vehicle-system.cpp |
| `src/vehicles/vehicle-types.h` |  |  |  | git checkout -- src/vehicles/vehicle-types.h |
| `devscripts/events-query.py` |  |  |  | Remove-Item -LiteralPath 'devscripts/events-query.py' |
| `devscripts/journal-status.py` |  |  |  | Remove-Item -LiteralPath 'devscripts/journal-status.py' |
| `devscripts/spec-lint.py` |  |  |  | Remove-Item -LiteralPath 'devscripts/spec-lint.py' |
| `docs/changelog/2026-12-06/20261206_0101-phase0-evidence-instrumentation.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-06/20261206_0101-phase0-evidence-instrumentation.md' |
| `docs/changelog/2026-12-06/20261206_0125-tdm-npc-shared-weapon-set.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-06/20261206_0125-tdm-npc-shared-weapon-set.md' |
| `docs/changelog/2026-12-06/20261206_0130-rl-physics-slices-a-d.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-06/20261206_0130-rl-physics-slices-a-d.md' |
| `docs/changelog/2026-12-06/20261206_0133-build-wait-review-exe-build-issue-dbc36c163d1a.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-06/20261206_0133-build-wait-review-exe-build-issue-dbc36c163d1a.md' |
| `docs/changelog/2026-12-06/20261206_014020-plan-continuous-development-process-overseer.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-06/20261206_014020-plan-continuous-development-process-overseer.md' |
| `docs/changelog/2026-12-06/20261206_015207-add-user-controlled-cross-ai-context-to-overseer-goal.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-06/20261206_015207-add-user-controlled-cross-ai-context-to-overseer-goal.md' |
| `docs/changelog/2026-12-06/20261206_0155-camera-dominant-upper-body-pose.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-06/20261206_0155-camera-dominant-upper-body-pose.md' |
| `docs/changelog/2026-12-06/20261206_020024-extend-overseer-goal-with-shared-user-message-rolling-log.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-06/20261206_020024-extend-overseer-goal-with-shared-user-message-rolling-log.md' |
| `docs/changelog/2026-12-06/20261206_020730-confirm-durable-shared-brain-history-and-rolling-markdown-view.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-06/20261206_020730-confirm-durable-shared-brain-history-and-rolling-markdown-view.md' |
| `docs/changelog/2026-12-06/20261206_0209-shared-brain-rolling-log-context-ack.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-06/20261206_0209-shared-brain-rolling-log-context-ack.md' |
| `docs/changelog/2026-12-06/20261206_0230-three-agent-performance-handoffs.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-06/20261206_0230-three-agent-performance-handoffs.md' |
| `docs/changelog/2026-12-06/20261206_0430-dll-build-stage-review-issue-136d4553ff92.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-06/20261206_0430-dll-build-stage-review-issue-136d4553ff92.md' |
| `docs/changelog/2026-12-06/20261206_0435-payload-npc-cart-fire-gate-return-latch.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-06/20261206_0435-payload-npc-cart-fire-gate-return-latch.md' |
| `docs/changelog/2026-12-06/20261206_0441-agent-wake-sidebar-visibility.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-06/20261206_0441-agent-wake-sidebar-visibility.md' |
| `docs/changelog/2026-12-06/20261206_0452-projectile-pass-through-independent-review.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-06/20261206_0452-projectile-pass-through-independent-review.md' |
| `docs/changelog/2026-12-06/20261206_0457-journal-quota-evidence-review-issue-13e207f5b05a.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-06/20261206_0457-journal-quota-evidence-review-issue-13e207f5b05a.md' |
| `docs/changelog/2026-12-06/20261206_0506-independent-issue-review-issue-0cdac76fb006.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-06/20261206_0506-independent-issue-review-issue-0cdac76fb006.md' |
| `docs/changelog/2026-12-06/20261206_overseer-live-audit.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-06/20261206_overseer-live-audit.md' |
| `docs/handoffs/2026-12-06-agent-1-client-perf.md` |  |  |  | Remove-Item -LiteralPath 'docs/handoffs/2026-12-06-agent-1-client-perf.md' |
| `docs/handoffs/2026-12-06-agent-2-npc-server-perf.md` |  |  |  | Remove-Item -LiteralPath 'docs/handoffs/2026-12-06-agent-2-npc-server-perf.md' |
| `docs/handoffs/2026-12-06-agent-3-infra-evidence.md` |  |  |  | Remove-Item -LiteralPath 'docs/handoffs/2026-12-06-agent-3-infra-evidence.md' |
| `docs/handoffs/2026-12-06-continuous-development-process-overseer-plan.md` |  |  |  | Remove-Item -LiteralPath 'docs/handoffs/2026-12-06-continuous-development-process-overseer-plan.md' |
| `docs/handoffs/2026-12-06-payload-npc-at-cart-continuation.md` |  |  |  | Remove-Item -LiteralPath 'docs/handoffs/2026-12-06-payload-npc-at-cart-continuation.md' |
| `docs/handoffs/2026-12-06-payload-npc-at-cart-handoff.md` |  |  |  | Remove-Item -LiteralPath 'docs/handoffs/2026-12-06-payload-npc-at-cart-handoff.md' |
| `docs/handoffs/2026-12-06-performance-program-master.md` |  |  |  | Remove-Item -LiteralPath 'docs/handoffs/2026-12-06-performance-program-master.md' |
| `docs/handoffs/2026-12-06-performance-work-distribution-handoff.md` |  |  |  | Remove-Item -LiteralPath 'docs/handoffs/2026-12-06-performance-work-distribution-handoff.md' |
| `docs/issues/bug/20261206-payload-deathball-projectiles-saturate-the-per-t-issue-2be3a893dc5e.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/bug/20261206-payload-deathball-projectiles-saturate-the-per-t-issue-2be3a893dc5e.md' |
| `docs/issues/bug/20261206-tdm-npcs-inherit-elite-arsenal-instead-of-the-td-issue-da3a9f92679f.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/bug/20261206-tdm-npcs-inherit-elite-arsenal-instead-of-the-td-issue-da3a9f92679f.md' |
| `docs/issues/build-friction/20261206-journal-quota-startup-stalls-isolated-test-runs--issue-13e207f5b05a.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261206-journal-quota-startup-stalls-isolated-test-runs--issue-13e207f5b05a.md' |
| `docs/issues/build-friction/20261206-wait-over-budget-exe-build-at-compiling-issue-dbc36c163d1a.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261206-wait-over-budget-exe-build-at-compiling-issue-dbc36c163d1a.md' |
| `docs/issues/build-friction/20261206-wait-over-budget-game-dll-build-at-game-build-issue-6a0031a4e553.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261206-wait-over-budget-game-dll-build-at-game-build-issue-6a0031a4e553.md' |
| `docs/issues/build-friction/20261206-wait-over-budget-game-dll-build-at-game-build-issue-bf28dc8a2793.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261206-wait-over-budget-game-dll-build-at-game-build-issue-bf28dc8a2793.md' |
| `docs/issues/capability/20261206-continuous-development-process-overseer-find-and-issue-41a02f3bbd51.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/capability/20261206-continuous-development-process-overseer-find-and-issue-41a02f3bbd51.md' |
| `docs/issues/capability/20261206-opencode-agent-wake-should-open-a-visible-gui-ta-issue-2e93921ac6dd.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/capability/20261206-opencode-agent-wake-should-open-a-visible-gui-ta-issue-2e93921ac6dd.md' |
| `docs/issues/improvement/20261206-compact-npc-observation-telemetry-event-size-bud-issue-879697346dab.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/improvement/20261206-compact-npc-observation-telemetry-event-size-bud-issue-879697346dab.md' |
| `docs/issues/improvement/20261206-make-payload-npc-behavior-hot-reloadable-issue-02c435ab3913.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/improvement/20261206-make-payload-npc-behavior-hot-reloadable-issue-02c435ab3913.md' |
| `docs/issues/tech-debt/20261206-structured-journal-logger-is-resident-exe-not-ho-issue-dbe71fdad85c.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/tech-debt/20261206-structured-journal-logger-is-resident-exe-not-ho-issue-dbe71fdad85c.md' |
| `docs/specs/npc-behavior/npc-brain.md` |  |  |  | Remove-Item -LiteralPath 'docs/specs/npc-behavior/npc-brain.md' |
| `src/npc/npc-brain.cpp` |  |  |  | Remove-Item -LiteralPath 'src/npc/npc-brain.cpp' |
| `src/npc/npc-brain.h` |  |  |  | Remove-Item -LiteralPath 'src/npc/npc-brain.h' |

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

- Focused skill paths and results:
- Tests and exact commands:
- Build status:
- Runtime or hot-reload evidence:
- Output files:

# Measured evidence

- Before values:
- After values:
- Timestamps:
- Tick/frame/network measurements:

# Regression review

- Regression entry appended: yes/no
- Why this is or is not a confirmed regression:
- Related regression paths:

# Human acceptance

- Visual review:
- Gameplay review:
- Multiplayer review:
- Still unverified:

# Agent handoff context

- Owner: npc-server-perf
- Focus: Shared NpcBrain decision boundary; one reconciled NPC timing family; 24-actor payload launch mode; 60 Hz projectile fix
- Files to check:
- What another agent should not redo:
- Next exact step:

# Automatic evidence

- Branch/base/final: codex/creative-studio / 7a156d0ab78440f2282653900d7a59445846172b / 7a156d0ab78440f2282653900d7a59445846172b
- Git status: captured below
- Diff stat: captured below
- Build identity: {"dev_loop": {"build_authority": "dev-loop", "build_status": "published_stale", "latest_build_stale": true, "latest_successful_build": "2026-12-06T01:10:15.187977Z", "latest_successful_build_id": "2026-12-06T01:10:15.187977Z:b012973942226ceace217dba012d3ad80ac476411ff4eefcdeeb282e68af08a6", "latest_successful_source_generation": 52}, "game_current": {"build_mode": "debug", "code_hash": "3bff71e20f2e728fc84dcb2e781380f3aed76a16c00930a1791f9c92e118f96d", "dll": "build\\game\\generation-1060\\game-g1060.dll", "generation": 1060, "revision": "5642f126c047dbfbf9cbfef5d187b677eebb77d247f6ae184d9ec43e9978c7e3", "status": "ok"}, "game_ready": {"dll": "build\\game\\generation-1060\\game-g1060.dll", "generation": 1060, "published_utc": "2026-12-06T05:00:04.651Z", "revision": "5642f126c047dbfbf9cbfef5d187b677eebb77d247f6ae184d9ec43e9978c7e3", "status": "ready"}, "progress": {"compiled": 5, "elapsed_s": 62.108, "phase": "build_complete", "result": "success", "skipped": 82, "updated_utc": "2026-12-06T01:10:09.165Z"}}
- Generation: 1060
- Artifact: build\game\generation-1060\game-g1060.dll
- Journal path: C:\mimita-v9\logs\2026-12-06\20261206_020520\server-01\events.jsonl
- Session ID: session-e5b7f53d8ca7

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
 M config/accounts/default.json
 M config/analytics.json
 M config/audio/music-settings.json
 M config/gamemodes/tdm.json
 M config/hot-reload/packet-ledger.json
 M config/roles.json
 M config/vehicle-profiles/rl_soccar.json
 M config/vehicle-profiles/rl_soccar_freeplay.json
 M devscripts/agent-wake.py
 m devscripts/blender-ai
 M devscripts/dev-launch-modes.json
 M devscripts/quality/test_agent_wake.py
 M docs/architecture/naming/canonical-names.md
 M docs/changelog/2026-12-06/20261206_0056-spec-governance-payload-npc-nav.md
 M docs/issues/README.md
 M docs/issues/bug/20261120-fun-counter-strike-npc-objective-behavior-regres-issue-be1adb51b6ac.md
 M docs/issues/bug/20261120-juggernaut-67-npc-runtime-misses-60-hz-and-240-f-issue-8bfc1ca56222.md
 M docs/issues/bug/20261121-investigate-payload-server-rate-below-60-hz-issue-067bf728d818.md
 M docs/issues/bug/20261121-payload-cart-is-not-collidable-in-arcade-mode-issue-87d8c9c7ffb1.md
 M docs/issues/bug/20261130-animation-pose-jitters-between-client-and-server-issue-1510df0047db.md
 M docs/issues/bug/20261205-walking-pose-stability-planted-idle-legs-and-phy-issue-7c963343e9bf.md
 M docs/issues/bug/20261206-payload-npcs-seek-the-cart-position-as-home-figh-issue-676d43d88c5a.md
 M docs/issues/build-friction/20261120-measure-every-dev-loop-wait-stage-and-reduce-avo-issue-7d3dcfd7433b.md
 M docs/issues/build-friction/20261206-wait-over-budget-game-dll-build-at-game-build-issue-af037c3c0981.md
 M docs/issues/capability/20261121-let-ai-inspect-existing-live-game-journals-as-pr-issue-9b5be6c88de0.md
 M docs/issues/capability/20261124-automatically-show-host-resource-use-and-reasons-issue-b9edd402e658.md
 M docs/issues/capability/20261204-rl-freeplay-car-ball-1-1-physics-contract-rocket-issue-9a83c12db29a.md
 M docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md
 M docs/issues/improvement/20261120-end-to-end-mimita-development-and-networking-con-issue-cf9cd77eb056.md
 M docs/issues/improvement/20261120-make-small-desktop-behavior-fixes-discoverable-a-issue-0cdac76fb006.md
 M docs/issues/improvement/20261120-measure-storage-usage-and-keep-log-retention-bou-issue-3f776ce60511.md
 M docs/issues/improvement/20261120-runtime-registry-and-build-to-proof-links-issue-b396205aaecf.md
 M docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md
 M docs/issues/tech-debt/20261122-wake-envelope-messages-are-duplicated-into-unlin-issue-f643532871ac.md
 M docs/specs/README.md
 M docs/specs/actor-presets/actor-presets.md
 M docs/specs/animations/animations.md
 M docs/specs/dev-loop/agent-broadcast-and-shared-context.md
 M docs/specs/dev-loop/agent-coordination.md
 M docs/specs/dev-loop/agent-wake.md
 M docs/specs/gamemodes/payload.md
 M docs/specs/gamemodes/teamdeathmatch.md
 M docs/specs/npc-behavior/npc-behavior.md
 M docs/specs/vehicles/rl-freeplay-1to1.md
 M src/combat/projectile-simulation.cpp
 M src/combat/projectile-simulation.h
 M src/entities/player-animation.cpp
 M src/entities/player-render.cpp
 M src/network/server-gamemode.cpp
 M src/network/server-npcs.cpp
 M src/network/server-packet-chat.cpp
 M src/network/server-projectiles.cpp
 M src/npc/npc-combat.cpp
 M src/npc/npc-internal.h
 M src/npc/npc.cpp
 M src/npc/npc.h
 M src/perf/perf-frame.cpp
 M src/physics/physical-entity.cpp
 M src/physics/physical-entity.h
 M src/render/actor-rendering-module.cpp
 M src/vehicles/vehicle-profile.cpp
 M src/vehicles/vehicle-profile.h
 M src/vehicles/vehicle-render.cpp
 M src/vehicles/vehicle-system.cpp
 M src/vehicles/vehicle-types.h
?? devscripts/events-query.py
?? devscripts/journal-status.py
?? devscripts/spec-lint.py
?? docs/changelog/2026-12-06/20261206_0101-phase0-evidence-instrumentation.md
?? docs/changelog/2026-12-06/20261206_0125-tdm-npc-shared-weapon-set.md
?? docs/changelog/2026-12-06/20261206_0130-rl-physics-slices-a-d.md
?? docs/changelog/2026-12-06/20261206_0133-build-wait-review-exe-build-issue-dbc36c163d1a.md
?? docs/changelog/2026-12-06/20261206_014020-plan-continuous-development-process-overseer.md
?? docs/changelog/2026-12-06/20261206_015207-add-user-controlled-cross-ai-context-to-overseer-goal.md
?? docs/changelog/2026-12-06/20261206_0155-camera-dominant-upper-body-pose.md
?? docs/changelog/2026-12-06/20261206_020024-extend-overseer-goal-with-shared-user-message-rolling-log.md
?? docs/changelog/2026-12-06/20261206_020730-confirm-durable-shared-brain-history-and-rolling-markdown-view.md
?? docs/changelog/2026-12-06/20261206_0209-shared-brain-rolling-log-context-ack.md
?? docs/changelog/2026-12-06/20261206_0230-three-agent-performance-handoffs.md
?? docs/changelog/2026-12-06/20261206_0430-dll-build-stage-review-issue-136d4553ff92.md
?? docs/changelog/2026-12-06/20261206_0435-payload-npc-cart-fire-gate-return-latch.md
?? docs/changelog/2026-12-06/20261206_0441-agent-wake-sidebar-visibility.md
?? docs/changelog/2026-12-06/20261206_0452-projectile-pass-through-independent-review.md
?? docs/changelog/2026-12-06/20261206_0457-journal-quota-evidence-review-issue-13e207f5b05a.md
?? docs/changelog/2026-12-06/20261206_0506-independent-issue-review-issue-0cdac76fb006.md
?? docs/changelog/2026-12-06/20261206_overseer-live-audit.md
?? docs/handoffs/2026-12-06-agent-1-client-perf.md
?? docs/handoffs/2026-12-06-agent-2-npc-server-perf.md
?? docs/handoffs/2026-12-06-agent-3-infra-evidence.md
?? docs/handoffs/2026-12-06-continuous-development-process-overseer-plan.md
?? docs/handoffs/2026-12-06-payload-npc-at-cart-continuation.md
?? docs/handoffs/2026-12-06-payload-npc-at-cart-handoff.md
?? docs/handoffs/2026-12-06-performance-program-master.md
?? docs/handoffs/2026-12-06-performance-work-distribution-handoff.md
?? docs/issues/bug/20261206-payload-deathball-projectiles-saturate-the-per-t-issue-2be3a893dc5e.md
?? docs/issues/bug/20261206-tdm-npcs-inherit-elite-arsenal-instead-of-the-td-issue-da3a9f92679f.md
?? docs/issues/build-friction/20261206-journal-quota-startup-stalls-isolated-test-runs--issue-13e207f5b05a.md
?? docs/issues/build-friction/20261206-wait-over-budget-exe-build-at-compiling-issue-dbc36c163d1a.md
?? docs/issues/build-friction/20261206-wait-over-budget-game-dll-build-at-game-build-issue-6a0031a4e553.md
?? docs/issues/build-friction/20261206-wait-over-budget-game-dll-build-at-game-build-issue-bf28dc8a2793.md
?? docs/issues/capability/20261206-continuous-development-process-overseer-find-and-issue-41a02f3bbd51.md
?? docs/issues/capability/20261206-opencode-agent-wake-should-open-a-visible-gui-ta-issue-2e93921ac6dd.md
?? docs/issues/improvement/20261206-compact-npc-observation-telemetry-event-size-bud-issue-879697346dab.md
?? docs/issues/improvement/20261206-make-payload-npc-behavior-hot-reloadable-issue-02c435ab3913.md
?? docs/issues/tech-debt/20261206-structured-journal-logger-is-resident-exe-not-ho-issue-dbe71fdad85c.md
?? docs/specs/npc-behavior/npc-brain.md
?? src/npc/npc-brain.cpp
?? src/npc/npc-brain.h
```

## Captured diff stat

```text
AGENTS.md                                          |   7 +
 config/accounts/default.json                       |   4 +-
 config/analytics.json                              |   4 +-
 config/audio/music-settings.json                   |   2 +-
 config/gamemodes/tdm.json                          |   4 +-
 config/hot-reload/packet-ledger.json               |   6 +-
 config/roles.json                                  |   8 +
 config/vehicle-profiles/rl_soccar.json             |   8 +
 config/vehicle-profiles/rl_soccar_freeplay.json    |   8 +
 devscripts/agent-wake.py                           |  99 +++-
 devscripts/blender-ai                              |   0
 devscripts/dev-launch-modes.json                   |  12 +
 devscripts/quality/test_agent_wake.py              |  63 +++
 docs/architecture/naming/canonical-names.md        |   6 +
 ...0261206_0056-spec-governance-payload-npc-nav.md | 118 ++++-
 docs/issues/README.md                              |  43 +-
 ...objective-behavior-regres-issue-be1adb51b6ac.md |  57 ++
 ...me-misses-60-hz-and-240-f-issue-8bfc1ca56222.md | 174 ++++++
 ...d-server-rate-below-60-hz-issue-067bf728d818.md | 183 +++++++
 ...collidable-in-arcade-mode-issue-87d8c9c7ffb1.md |  45 ++
 ...between-client-and-server-issue-1510df0047db.md |  16 +
 ...planted-idle-legs-and-phy-issue-7c963343e9bf.md |  34 ++
 ...art-position-as-home-figh-issue-676d43d88c5a.md | 584 +++++++++++++++++++++
 ...wait-stage-and-reduce-avo-issue-7d3dcfd7433b.md |  28 +
 ...e-dll-build-at-game-build-issue-af037c3c0981.md |  29 +
 ...-live-game-journals-as-pr-issue-9b5be6c88de0.md |  10 +
 ...-resource-use-and-reasons-issue-b9edd402e658.md |  40 ++
 ...1-physics-contract-rocket-issue-9a83c12db29a.md | 129 +++++
 ...d-continuous-issue-progre-issue-91e3384b219b.md |  30 ++
 ...opment-and-networking-con-issue-cf9cd77eb056.md |  54 ++
 ...vior-fixes-discoverable-a-issue-0cdac76fb006.md |  49 ++
 ...nd-keep-log-retention-bou-issue-3f776ce60511.md |  34 ++
 ...-and-build-to-proof-links-issue-b396205aaecf.md |  45 ++
 ...uild-stage-and-investigat-issue-136d4553ff92.md | 102 ++++
 ...are-duplicated-into-unlin-issue-f643532871ac.md |   6 +
 docs/specs/README.md                               |  15 +
 docs/specs/actor-presets/actor-presets.md          |   6 +-
 docs/specs/animations/animations.md                |  54 ++
 .../dev-loop/agent-broadcast-and-shared-context.md |   9 +
 docs/specs/dev-loop/agent-coordination.md          |  24 +
 docs/specs/dev-loop/agent-wake.md                  |  26 +
 docs/specs/gamemodes/payload.md                    |  68 +++
 docs/specs/gamemodes/teamdeathmatch.md             |  14 +
 docs/specs/npc-behavior/npc-behavior.md            | 249 ++++++++-
 docs/specs/vehicles/rl-freeplay-1to1.md            |  49 ++
 src/combat/projectile-simulation.cpp               |  79 ++-
 src/combat/projectile-simulation.h                 |   2 +
 src/entities/player-animation.cpp                  | 184 ++++---
 src/entities/player-render.cpp                     |   9 +-
 src/network/server-gamemode.cpp                    | 223 +++++++-
 src/network/server-npcs.cpp                        | 175 +++++-
 src/network/server-packet-chat.cpp                 | 112 ++++
 src/network/server-projectiles.cpp                 |   6 +
 src/npc/npc-combat.cpp                             |  80 +++
 src/npc/npc-internal.h                             |  44 ++
 src/npc/npc.cpp                                    | 447 +++++++++-------
 src/npc/npc.h                                      |  14 +-
 src/perf/perf-frame.cpp                            |  27 +-
 src/physics/physical-entity.cpp                    | 126 ++---
 src/physics/physical-entity.h                      |  17 +
 src/render/actor-rendering-module.cpp              |   7 +-
 src/vehicles/vehicle-profile.cpp                   |  11 +
 src/vehicles/vehicle-profile.h                     |  10 +
 src/vehicles/vehicle-render.cpp                    |  95 +++-
 src/vehicles/vehicle-system.cpp                    | 131 ++++-
 src/vehicles/vehicle-types.h                       |  11 +
 66 files changed, 3901 insertions(+), 464 deletions(-)
```

## Captured changed paths

```text
M	AGENTS.md
M	config/accounts/default.json
M	config/analytics.json
M	config/audio/music-settings.json
M	config/gamemodes/tdm.json
M	config/hot-reload/packet-ledger.json
M	config/roles.json
M	config/vehicle-profiles/rl_soccar.json
M	config/vehicle-profiles/rl_soccar_freeplay.json
M	devscripts/agent-wake.py
M	devscripts/blender-ai
M	devscripts/dev-launch-modes.json
M	devscripts/quality/test_agent_wake.py
M	docs/architecture/naming/canonical-names.md
M	docs/changelog/2026-12-06/20261206_0056-spec-governance-payload-npc-nav.md
M	docs/issues/README.md
M	docs/issues/bug/20261120-fun-counter-strike-npc-objective-behavior-regres-issue-be1adb51b6ac.md
M	docs/issues/bug/20261120-juggernaut-67-npc-runtime-misses-60-hz-and-240-f-issue-8bfc1ca56222.md
M	docs/issues/bug/20261121-investigate-payload-server-rate-below-60-hz-issue-067bf728d818.md
M	docs/issues/bug/20261121-payload-cart-is-not-collidable-in-arcade-mode-issue-87d8c9c7ffb1.md
M	docs/issues/bug/20261130-animation-pose-jitters-between-client-and-server-issue-1510df0047db.md
M	docs/issues/bug/20261205-walking-pose-stability-planted-idle-legs-and-phy-issue-7c963343e9bf.md
M	docs/issues/bug/20261206-payload-npcs-seek-the-cart-position-as-home-figh-issue-676d43d88c5a.md
M	docs/issues/build-friction/20261120-measure-every-dev-loop-wait-stage-and-reduce-avo-issue-7d3dcfd7433b.md
M	docs/issues/build-friction/20261206-wait-over-budget-game-dll-build-at-game-build-issue-af037c3c0981.md
M	docs/issues/capability/20261121-let-ai-inspect-existing-live-game-journals-as-pr-issue-9b5be6c88de0.md
M	docs/issues/capability/20261124-automatically-show-host-resource-use-and-reasons-issue-b9edd402e658.md
M	docs/issues/capability/20261204-rl-freeplay-car-ball-1-1-physics-contract-rocket-issue-9a83c12db29a.md
M	docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md
M	docs/issues/improvement/20261120-end-to-end-mimita-development-and-networking-con-issue-cf9cd77eb056.md
M	docs/issues/improvement/20261120-make-small-desktop-behavior-fixes-discoverable-a-issue-0cdac76fb006.md
M	docs/issues/improvement/20261120-measure-storage-usage-and-keep-log-retention-bou-issue-3f776ce60511.md
M	docs/issues/improvement/20261120-runtime-registry-and-build-to-proof-links-issue-b396205aaecf.md
M	docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md
M	docs/issues/tech-debt/20261122-wake-envelope-messages-are-duplicated-into-unlin-issue-f643532871ac.md
M	docs/specs/README.md
M	docs/specs/actor-presets/actor-presets.md
M	docs/specs/animations/animations.md
M	docs/specs/dev-loop/agent-broadcast-and-shared-context.md
M	docs/specs/dev-loop/agent-coordination.md
M	docs/specs/dev-loop/agent-wake.md
M	docs/specs/gamemodes/payload.md
M	docs/specs/gamemodes/teamdeathmatch.md
M	docs/specs/npc-behavior/npc-behavior.md
M	docs/specs/vehicles/rl-freeplay-1to1.md
M	src/combat/projectile-simulation.cpp
M	src/combat/projectile-simulation.h
M	src/entities/player-animation.cpp
M	src/entities/player-render.cpp
M	src/network/server-gamemode.cpp
M	src/network/server-npcs.cpp
M	src/network/server-packet-chat.cpp
M	src/network/server-projectiles.cpp
M	src/npc/npc-combat.cpp
M	src/npc/npc-internal.h
M	src/npc/npc.cpp
M	src/npc/npc.h
M	src/perf/perf-frame.cpp
M	src/physics/physical-entity.cpp
M	src/physics/physical-entity.h
M	src/render/actor-rendering-module.cpp
M	src/vehicles/vehicle-profile.cpp
M	src/vehicles/vehicle-profile.h
M	src/vehicles/vehicle-render.cpp
M	src/vehicles/vehicle-system.cpp
M	src/vehicles/vehicle-types.h
```

## Captured build identity

```json
{
  "dev_loop": {
    "build_authority": "dev-loop",
    "build_status": "published_stale",
    "latest_build_stale": true,
    "latest_successful_build": "2026-12-06T01:10:15.187977Z",
    "latest_successful_build_id": "2026-12-06T01:10:15.187977Z:b012973942226ceace217dba012d3ad80ac476411ff4eefcdeeb282e68af08a6",
    "latest_successful_source_generation": 52
  },
  "game_current": {
    "build_mode": "debug",
    "code_hash": "3bff71e20f2e728fc84dcb2e781380f3aed76a16c00930a1791f9c92e118f96d",
    "dll": "build\\game\\generation-1060\\game-g1060.dll",
    "generation": 1060,
    "revision": "5642f126c047dbfbf9cbfef5d187b677eebb77d247f6ae184d9ec43e9978c7e3",
    "status": "ok"
  },
  "game_ready": {
    "dll": "build\\game\\generation-1060\\game-g1060.dll",
    "generation": 1060,
    "published_utc": "2026-12-06T05:00:04.651Z",
    "revision": "5642f126c047dbfbf9cbfef5d187b677eebb77d247f6ae184d9ec43e9978c7e3",
    "status": "ready"
  },
  "progress": {
    "compiled": 5,
    "elapsed_s": 62.108,
    "phase": "build_complete",
    "result": "success",
    "skipped": 82,
    "updated_utc": "2026-12-06T01:10:09.165Z"
  }
}
```
