// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Review wake authentication failure routing

# Task

- Task ID: session-5ee42118fda2
- Session ID: session-5ee42118fda2
- Owner: agent-mimita-overseer
- Focus: issue-36579a10979a
- Summary: Verified a launched issue-review-sweeper wake ended with OpenCode provider.auth 401 api_key_expired and no live child process. Linked the exact wake prompt to issue-04079f42c6f9, appended the occurrence to existing issue-36579a10979a, and notified its owner. The fallback attempt remains unknown. No source/config, build, or runtime changes.
- Status: wake-failure-recorded-awaiting-owner
- Date, time, timezone: 2026-12-08T00:20:30+00:00
- Branch: codex/creative-studio
- Base commit: 85edd64bb811f53c4cd04ce12a2ecf770c0998be
- Final commit: 85edd64bb811f53c4cd04ce12a2ecf770c0998be

# Pre-existing changes

- Exact status output: The generated workspace snapshot contains concurrent source/config and documentation changes. This activation changed only coordinator issue/context records and this changelog; it made no source/config/runtime changes.
- Files not created or modified by this session: All source/config paths listed in the captured snapshot; their authorship and earlier contents were not reconstructed.

# Requested behavior

# Decision record

## Change: Issue-only failure evidence and context routing; no source/config changes
- Problem and observed evidence: Wake wake-afdca1b66e05 for issue-review-sweeper was marked launched at 00:17:07Z, but its log ended with provider.auth 401 api_key_expired and its recorded child PID 24624 is absent. The wake context was not linked to the target issue until this activation. Configured fallback attempt remains unknown.
- Options considered:
  1. Re-run the review or force a provider fallback immediately - rejected because current wake status is still launched and fallback state is unknown, so a second launch could duplicate work.
  2. Link the exact wake context, record the auth failure in the existing issue, and ask its owner to reconcile state before retry - chosen.
- Why this option: It preserves the exact work request, routes the known error to its existing issue, and avoids duplicate review work while retaining the uncertainty about fallback.
- Falsifiable check: The coordinator reports the wake in a terminal status with a recorded fallback attempt or explicit failure, and the target issue has one completed review rather than duplicate launches.
- Rollback: Append a correction if reconciliation proves fallback completed; no source or live behavior changed.

# Specification alignment

- Current specification paths:
- Exact requirements:
- Why the change follows the specification:
- Conflicts or decisions:

# Exact implementation changes

## File: `path/to/file`

- Lines/functions/headings:
- Old content or behavior:
- New content or behavior:
- Reason:
- Why unrelated behavior is preserved:

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `ROADMAP.md` |  |  |  | git checkout -- ROADMAP.md |
| `config/analytics.json` |  |  |  | git checkout -- config/analytics.json |
| `config/cameras/vehicle-camera.json` |  |  |  | git checkout -- config/cameras/vehicle-camera.json |
| `config/maps/rl_arena.json` |  |  |  | git checkout -- config/maps/rl_arena.json |
| `config/vehicle-profiles/rl_soccar.json` |  |  |  | git checkout -- config/vehicle-profiles/rl_soccar.json |
| `config/vehicle-profiles/rl_soccar_freeplay.json` |  |  |  | git checkout -- config/vehicle-profiles/rl_soccar_freeplay.json |
| `devscripts/agent_coord.py` |  |  |  | git checkout -- devscripts/agent_coord.py |
| `devscripts/blender-ai` |  |  |  | git checkout -- devscripts/blender-ai |
| `devscripts/dev-launch-modes.json` |  |  |  | git checkout -- devscripts/dev-launch-modes.json |
| `devscripts/dev_loop/gui.py` |  |  |  | git checkout -- devscripts/dev_loop/gui.py |
| `devscripts/game_build_worker.py` |  |  |  | git checkout -- devscripts/game_build_worker.py |
| `devscripts/quality/test_agent_coord.py` |  |  |  | git checkout -- devscripts/quality/test_agent_coord.py |
| `devscripts/rl-events.py` |  |  |  | git checkout -- devscripts/rl-events.py |
| `devscripts/scenarios/suites/rl_gold_baseline_v1.json` |  |  |  | git checkout -- devscripts/scenarios/suites/rl_gold_baseline_v1.json |
| `docs/architecture/naming/canonical-names.md` |  |  |  | git checkout -- docs/architecture/naming/canonical-names.md |
| `docs/changelog/2026-12-07/20261207_193759-overseer-performance-evidence-journal-sample-and-build-request-watch.md` |  |  |  | git checkout -- docs/changelog/2026-12-07/20261207_193759-overseer-performance-evidence-journal-sample-and-build-request-watch.md |
| `docs/issues/README.md` |  |  |  | git checkout -- docs/issues/README.md |
| `docs/issues/architecture/20261120-one-contact-path-with-purpose-and-damage-flags-s-issue-93bd29a36d24.md` |  |  |  | git checkout -- docs/issues/architecture/20261120-one-contact-path-with-purpose-and-damage-flags-s-issue-93bd29a36d24.md |
| `docs/issues/bug/20261120-frame-consistency-no-frame-below-240-fps-issue-549680e53b26.md` |  |  |  | git checkout -- docs/issues/bug/20261120-frame-consistency-no-frame-below-240-fps-issue-549680e53b26.md |
| `docs/issues/bug/20261120-visible-melee-contact-passes-through-and-is-not--issue-04079f42c6f9.md` |  |  |  | git checkout -- docs/issues/bug/20261120-visible-melee-contact-passes-through-and-is-not--issue-04079f42c6f9.md |
| `docs/issues/bug/20261120-wake-adapter-cannot-launch-opencode-api-key-expi-issue-36579a10979a.md` |  |  |  | git checkout -- docs/issues/bug/20261120-wake-adapter-cannot-launch-opencode-api-key-expi-issue-36579a10979a.md |
| `docs/issues/bug/20261121-dev-loop-reliability-degrades-under-high-cpu-or--issue-2a5c5da53565.md` |  |  |  | git checkout -- docs/issues/bug/20261121-dev-loop-reliability-degrades-under-high-cpu-or--issue-2a5c5da53565.md |
| `docs/issues/bug/20261206-payload-npcs-seek-the-cart-position-as-home-figh-issue-676d43d88c5a.md` |  |  |  | git checkout -- docs/issues/bug/20261206-payload-npcs-seek-the-cart-position-as-home-figh-issue-676d43d88c5a.md |
| `docs/issues/bug/20261207-open-the-in-game-console-from-every-window-state-issue-433863e8495b.md` |  |  |  | git checkout -- docs/issues/bug/20261207-open-the-in-game-console-from-every-window-state-issue-433863e8495b.md |
| `docs/issues/build-friction/20261122-wait-over-budget-exe-build-at-setup-issue-34969db31bf6.md` |  |  |  | git checkout -- docs/issues/build-friction/20261122-wait-over-budget-exe-build-at-setup-issue-34969db31bf6.md |
| `docs/issues/capability/20261120-any-device-normalized-input-for-gameplay-and-cre-issue-22e043046cd0.md` |  |  |  | git checkout -- docs/issues/capability/20261120-any-device-normalized-input-for-gameplay-and-cre-issue-22e043046cd0.md |
| `docs/issues/capability/20261121-long-horizon-vr-cross-platform-live-creator-and--issue-5534074d9309.md` |  |  |  | git checkout -- docs/issues/capability/20261121-long-horizon-vr-cross-platform-live-creator-and--issue-5534074d9309.md |
| `docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md` |  |  |  | git checkout -- docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md |
| `docs/issues/capability/20261204-rl-freeplay-car-ball-1-1-physics-contract-rocket-issue-9a83c12db29a.md` |  |  |  | git checkout -- docs/issues/capability/20261204-rl-freeplay-car-ball-1-1-physics-contract-rocket-issue-9a83c12db29a.md |
| `docs/issues/capability/20261206-automated-60-hz-240-fps-acceptance-gate-for-the--issue-e69d9b2c3837.md` |  |  |  | git checkout -- docs/issues/capability/20261206-automated-60-hz-240-fps-acceptance-gate-for-the--issue-e69d9b2c3837.md |
| `docs/issues/capability/20261207-all-mode-performance-and-rocket-league-regressio-issue-f7be57b463a0.md` |  |  |  | git checkout -- docs/issues/capability/20261207-all-mode-performance-and-rocket-league-regressio-issue-f7be57b463a0.md |
| `docs/issues/capability/20261207-rocket-league-end-to-end-implementation-backlog-issue-76c1a6c2ff82.md` |  |  |  | git checkout -- docs/issues/capability/20261207-rocket-league-end-to-end-implementation-backlog-issue-76c1a6c2ff82.md |
| `docs/issues/docs/20261120-spec-review-build-queue-runtime-registry-subagen-issue-394f2607b148.md` |  |  |  | git checkout -- docs/issues/docs/20261120-spec-review-build-queue-runtime-registry-subagen-issue-394f2607b148.md |
| `docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md` |  |  |  | git checkout -- docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md |
| `docs/issues/improvement/20261120-agent-wake-next-work-and-observe-context-bundle-issue-6907072bb155.md` |  |  |  | git checkout -- docs/issues/improvement/20261120-agent-wake-next-work-and-observe-context-bundle-issue-6907072bb155.md |
| `docs/issues/improvement/20261120-end-to-end-mimita-development-and-networking-con-issue-cf9cd77eb056.md` |  |  |  | git checkout -- docs/issues/improvement/20261120-end-to-end-mimita-development-and-networking-con-issue-cf9cd77eb056.md |
| `docs/issues/improvement/20261120-make-small-desktop-behavior-fixes-discoverable-a-issue-0cdac76fb006.md` |  |  |  | git checkout -- docs/issues/improvement/20261120-make-small-desktop-behavior-fixes-discoverable-a-issue-0cdac76fb006.md |
| `docs/issues/improvement/20261120-measure-storage-usage-and-keep-log-retention-bou-issue-3f776ce60511.md` |  |  |  | git checkout -- docs/issues/improvement/20261120-measure-storage-usage-and-keep-log-retention-bou-issue-3f776ce60511.md |
| `docs/issues/improvement/20261120-permit-safe-non-overlapping-section-leases-in-sh-issue-c55b45bd457f.md` |  |  |  | git checkout -- docs/issues/improvement/20261120-permit-safe-non-overlapping-section-leases-in-sh-issue-c55b45bd457f.md |
| `docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md` |  |  |  | git checkout -- docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md |
| `docs/issues/improvement/20261121-automatically-trace-every-client-frame-below-240-issue-13d080318e1c.md` |  |  |  | git checkout -- docs/issues/improvement/20261121-automatically-trace-every-client-frame-below-240-issue-13d080318e1c.md |
| `docs/issues/improvement/20261121-review-and-sort-the-new-autonomy-vehicle-and-pla-issue-4392f56334ef.md` |  |  |  | git checkout -- docs/issues/improvement/20261121-review-and-sort-the-new-autonomy-vehicle-and-pla-issue-4392f56334ef.md |
| `docs/issues/improvement/20261205-queue-build-requests-through-resource-pressure-a-issue-9e89c73e5209.md` |  |  |  | git checkout -- docs/issues/improvement/20261205-queue-build-requests-through-resource-pressure-a-issue-9e89c73e5209.md |
| `docs/issues/improvement/20261206-compact-npc-observation-telemetry-event-size-bud-issue-879697346dab.md` |  |  |  | git checkout -- docs/issues/improvement/20261206-compact-npc-observation-telemetry-event-size-bud-issue-879697346dab.md |
| `docs/issues/improvement/20261206-spec-lint-rule-headers-and-generated-freshness-i-issue-b40f1851af88.md` |  |  |  | git checkout -- docs/issues/improvement/20261206-spec-lint-rule-headers-and-generated-freshness-i-issue-b40f1851af88.md |
| `docs/issues/risk/20261120-risk-premature-hot-layer-migration-without-live--issue-23148d00bf5b.md` |  |  |  | git checkout -- docs/issues/risk/20261120-risk-premature-hot-layer-migration-without-live--issue-23148d00bf5b.md |
| `docs/issues/tech-debt/20261123-header-fan-out-split-high-inclusion-headers-npc--issue-196c3045b4cb.md` |  |  |  | git checkout -- docs/issues/tech-debt/20261123-header-fan-out-split-high-inclusion-headers-npc--issue-196c3045b4cb.md |
| `docs/specs/creator-tools/code-editor.md` |  |  |  | git checkout -- docs/specs/creator-tools/code-editor.md |
| `docs/specs/creators/monster-authoring.md` |  |  |  | git checkout -- docs/specs/creators/monster-authoring.md |
| `docs/specs/dev-loop/agent-coordination.md` |  |  |  | git checkout -- docs/specs/dev-loop/agent-coordination.md |
| `docs/specs/dev-loop/agent-self-improvement.md` |  |  |  | git checkout -- docs/specs/dev-loop/agent-self-improvement.md |
| `docs/specs/dev-loop/build-time-observability.md` |  |  |  | git checkout -- docs/specs/dev-loop/build-time-observability.md |
| `docs/specs/dev-loop/change-to-evidence-latency.md` |  |  |  | git checkout -- docs/specs/dev-loop/change-to-evidence-latency.md |
| `docs/specs/entity-editor/entity-editor.md` |  |  |  | git checkout -- docs/specs/entity-editor/entity-editor.md |
| `docs/specs/gamemodes/rpg-vertical-plan.md` |  |  |  | git checkout -- docs/specs/gamemodes/rpg-vertical-plan.md |
| `docs/specs/input/input-router.md` |  |  |  | git checkout -- docs/specs/input/input-router.md |
| `docs/specs/mods/luau-scripting.md` |  |  |  | git checkout -- docs/specs/mods/luau-scripting.md |
| `docs/specs/vehicles/rl-freeplay-1to1.md` |  |  |  | git checkout -- docs/specs/vehicles/rl-freeplay-1to1.md |
| `docs/specs/vehicles/rocketsim-parity.md` |  |  |  | git checkout -- docs/specs/vehicles/rocketsim-parity.md |
| `docs/specs/world-projects/world-projects.md` |  |  |  | git checkout -- docs/specs/world-projects/world-projects.md |
| `src/camera-collision-probe.h` |  |  |  | git checkout -- src/camera-collision-probe.h |
| `src/camera.cpp` |  |  |  | git checkout -- src/camera.cpp |
| `src/camera.h` |  |  |  | git checkout -- src/camera.h |
| `src/engine/engine-tick-camera.cpp` |  |  |  | git checkout -- src/engine/engine-tick-camera.cpp |
| `src/engine/engine-tick-combat.cpp` |  |  |  | git checkout -- src/engine/engine-tick-combat.cpp |
| `src/gamemode/arena-ball.cpp` |  |  |  | git checkout -- src/gamemode/arena-ball.cpp |
| `src/gamemode/arena-ball.h` |  |  |  | git checkout -- src/gamemode/arena-ball.h |
| `src/gamemode/map-config.cpp` |  |  |  | git checkout -- src/gamemode/map-config.cpp |
| `src/gamemode/map-config.h` |  |  |  | git checkout -- src/gamemode/map-config.h |
| `src/network/multiplayer-physical-entities.cpp` |  |  |  | git checkout -- src/network/multiplayer-physical-entities.cpp |
| `src/network/physical-entity-replication.cpp` |  |  |  | git checkout -- src/network/physical-entity-replication.cpp |
| `src/network/server-packet-chat.cpp` |  |  |  | git checkout -- src/network/server-packet-chat.cpp |
| `src/physics/movement/physics-collision.cpp` |  |  |  | git checkout -- src/physics/movement/physics-collision.cpp |
| `src/physics/physical-entity.cpp` |  |  |  | git checkout -- src/physics/physical-entity.cpp |
| `src/physics/physical-entity.h` |  |  |  | git checkout -- src/physics/physical-entity.h |
| `src/vehicles/vehicle-profile.cpp` |  |  |  | git checkout -- src/vehicles/vehicle-profile.cpp |
| `src/vehicles/vehicle-profile.h` |  |  |  | git checkout -- src/vehicles/vehicle-profile.h |
| `src/vehicles/vehicle-system.cpp` |  |  |  | git checkout -- src/vehicles/vehicle-system.cpp |
| `src/vehicles/vehicle-types.h` |  |  |  | git checkout -- src/vehicles/vehicle-types.h |
| `devscripts/scenarios/rocket_ball_handoff_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/rocket_ball_handoff_v1.json' |
| `devscripts/scenarios/rocket_ball_moving_perf_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/rocket_ball_moving_perf_v1.json' |
| `devscripts/scenarios/rocket_camera_rate_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/rocket_camera_rate_v1.json' |
| `devscripts/scenarios/rocket_dribble_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/rocket_dribble_v1.json' |
| `devscripts/scenarios/rocket_jump_max_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/rocket_jump_max_v1.json' |
| `devscripts/scenarios/rocket_jump_min_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/rocket_jump_min_v1.json' |
| `docs/changelog/2026-12-07/20261207_194901-one-command-240-fps-and-60-hz-test-proposal.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-07/20261207_194901-one-command-240-fps-and-60-hz-test-proposal.md' |
| `docs/changelog/2026-12-07/20261207_200026-rocket-league-journal-volume-and-trace-attribution.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-07/20261207_200026-rocket-league-journal-volume-and-trace-attribution.md' |
| `docs/changelog/2026-12-07/20261207_201044-rl-physics-first-controls-and-performance-handoff.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-07/20261207_201044-rl-physics-first-controls-and-performance-handoff.md' |
| `docs/changelog/2026-12-07/20261207_201336-overseer-rl-journal-growth-follow-up.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-07/20261207_201336-overseer-rl-journal-growth-follow-up.md' |
| `docs/changelog/2026-12-07/20261207_202132-overseer-rl-wall-contact-and-journal-freshness-follow-up.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-07/20261207_202132-overseer-rl-wall-contact-and-journal-freshness-follow-up.md' |
| `docs/changelog/2026-12-07/20261207_202500-controller-shooter-input-spec.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-07/20261207_202500-controller-shooter-input-spec.md' |
| `docs/changelog/2026-12-07/20261207_202558-creator-project-lua-map-editor-and-priority-queue.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-07/20261207_202558-creator-project-lua-map-editor-and-priority-queue.md' |
| `docs/changelog/2026-12-07/20261207_202659-overseer-stale-approved-build-request-review.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-07/20261207_202659-overseer-stale-approved-build-request-review.md' |
| `docs/changelog/2026-12-07/20261207_203500-rl-p0-p6-ball-handoff-jump-cancel-camera.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-07/20261207_203500-rl-p0-p6-ball-handoff-jump-cancel-camera.md' |
| `docs/changelog/2026-12-07/20261207_204900-queue-principles-and-lua-rpg-authoring.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-07/20261207_204900-queue-principles-and-lua-rpg-authoring.md' |
| `docs/changelog/2026-12-07/20261207_211400-controller-input-regression-contract.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-07/20261207_211400-controller-input-regression-contract.md' |
| `docs/changelog/2026-12-07/20261207_212029-human-preference-decision-cards.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-07/20261207_212029-human-preference-decision-cards.md' |
| `docs/changelog/2026-12-07/20261207_213345-build-lifecycle-clocks-and-tu-destination-trace.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-07/20261207_213345-build-lifecycle-clocks-and-tu-destination-trace.md' |
| `docs/changelog/2026-12-07/20261207_214913-overseer-wake-issue-context-repair.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-07/20261207_214913-overseer-wake-issue-context-repair.md' |
| `docs/changelog/2026-12-07/20261207_2157-overseer-risk-framing-and-rl-stale-wait.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-07/20261207_2157-overseer-risk-framing-and-rl-stale-wait.md' |
| `docs/changelog/2026-12-07/20261207_220702-monster-editor-workflow.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-07/20261207_220702-monster-editor-workflow.md' |
| `docs/changelog/2026-12-07/20261207_2215-ball-motion-fps-live-trace.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-07/20261207_2215-ball-motion-fps-live-trace.md' |
| `docs/changelog/2026-12-07/20261207_2229-overseer-gen1101-proof-and-log-volume.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-07/20261207_2229-overseer-gen1101-proof-and-log-volume.md' |
| `docs/changelog/2026-12-07/20261207_2242-overseer-build-gap-and-live-journal.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-07/20261207_2242-overseer-build-gap-and-live-journal.md' |
| `docs/changelog/2026-12-07/20261207_2244-overseer-live-journal-growth.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-07/20261207_2244-overseer-live-journal-growth.md' |
| `docs/changelog/2026-12-07/20261207_2245-overseer-gpu-build-feasibility.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-07/20261207_2245-overseer-gpu-build-feasibility.md' |
| `docs/changelog/2026-12-07/20261207_2246-overseer-vehicle-trace-default.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-07/20261207_2246-overseer-vehicle-trace-default.md' |
| `docs/changelog/2026-12-07/20261207_2248-ball-fps-whole-world-recovery-fix.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-07/20261207_2248-ball-fps-whole-world-recovery-fix.md' |
| `docs/changelog/2026-12-07/20261207_2252-overseer-server-tick-window-size.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-07/20261207_2252-overseer-server-tick-window-size.md' |
| `docs/changelog/2026-12-07/20261207_2254-overseer-approved-camera-build-review.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-07/20261207_2254-overseer-approved-camera-build-review.md' |
| `docs/changelog/2026-12-07/20261207_2305-overseer-melee-issue-context-repair.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-07/20261207_2305-overseer-melee-issue-context-repair.md' |
| `docs/changelog/2026-12-07/20261207_2310-rocket-league-camera-live-tuning.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-07/20261207_2310-rocket-league-camera-live-tuning.md' |
| `docs/changelog/2026-12-07/20261207_232124-overseer-records-expired-wake-auth-and-missed-fallback.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-07/20261207_232124-overseer-records-expired-wake-auth-and-missed-fallback.md' |
| `docs/changelog/2026-12-07/20261207_233313-cpu-build-aggressiveness-and-gpu-feasibility-review.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-07/20261207_233313-cpu-build-aggressiveness-and-gpu-feasibility-review.md' |
| `docs/changelog/2026-12-07/20261207_233744-live-journal-size-follow-up-and-lease-issue-context-repair.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-07/20261207_233744-live-journal-size-follow-up-and-lease-issue-context-repair.md' |
| `docs/changelog/2026-12-07/20261207_234327-stale-build-blocker-and-approved-request-oversight.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-07/20261207_234327-stale-build-blocker-and-approved-request-oversight.md' |
| `docs/changelog/2026-12-07/20261207_234733-contact-authority-issue-context-and-owner-handoff.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-07/20261207_234733-contact-authority-issue-context-and-owner-handoff.md' |
| `docs/changelog/2026-12-07/20261207_235756-performance-issue-completion-and-measured-build-bottleneck-review.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-07/20261207_235756-performance-issue-completion-and-measured-build-bottleneck-review.md' |
| `docs/changelog/2026-12-08/` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-08/' |
| `docs/handoffs/2026-12-07-rl-p0-p6-implementation-handoff.md` |  |  |  | Remove-Item -LiteralPath 'docs/handoffs/2026-12-07-rl-p0-p6-implementation-handoff.md' |
| `docs/handoffs/2026-12-07-rl-physics-first-controls-and-performance-handoff.md` |  |  |  | Remove-Item -LiteralPath 'docs/handoffs/2026-12-07-rl-physics-first-controls-and-performance-handoff.md' |
| `docs/issues/build-friction/20261207-wait-over-budget-game-dll-build-at-game-build-issue-8d465efbe438.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261207-wait-over-budget-game-dll-build-at-game-build-issue-8d465efbe438.md' |
| `docs/issues/build-friction/20261207-wait-over-budget-game-dll-build-at-game-build-issue-a58218e88c37.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261207-wait-over-budget-game-dll-build-at-game-build-issue-a58218e88c37.md' |
| `docs/issues/tech-debt/20261207-coordinator-edit-commit-treats-uppercase-sha-256-issue-98e799cf5be5.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/tech-debt/20261207-coordinator-edit-commit-treats-uppercase-sha-256-issue-98e799cf5be5.md' |
| `docs/workflows/persistent-build-and-fanout-measurement-agent.md` |  |  |  | Remove-Item -LiteralPath 'docs/workflows/persistent-build-and-fanout-measurement-agent.md' |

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

- Owner: agent-mimita-overseer
- Focus: issue-36579a10979a
- Files to check:
- What another agent should not redo:
- Next exact step:

# Automatic evidence

- Branch/base/final: codex/creative-studio / 85edd64bb811f53c4cd04ce12a2ecf770c0998be / 85edd64bb811f53c4cd04ce12a2ecf770c0998be
- Git status: captured below
- Diff stat: captured below
- Build identity: {"dev_loop": {"build_authority": "dev-loop", "build_status": "published_stale", "latest_build_stale": true, "latest_successful_build": "2026-12-06T19:03:00.569282Z", "latest_successful_build_id": "2026-12-06T19:03:00.569282Z:932e6f5d13b5e7eb074e3fa18d83c02a8a72de1b80bf014ce6ef738165faed2f", "latest_successful_source_generation": 5}, "game_current": {"build_mode": "debug", "code_hash": "eb2db5b1df8a213ec2d8f41207e5243d471ea01e6046934f5edb7febbb8c59a6", "dll": "build\\game\\generation-1103\\game-g1103.dll", "generation": 1103, "revision": "6f86435975b5e16627b85705c7e1f99e2b4b4e514e3ec170896617fcfa405c4d", "status": "ok"}, "game_ready": {"dll": "build\\game\\generation-1103\\game-g1103.dll", "generation": 1103, "published_utc": "2026-12-07T22:36:15.753Z", "revision": "6f86435975b5e16627b85705c7e1f99e2b4b4e514e3ec170896617fcfa405c4d", "status": "ready"}, "progress": {"compiled": 20, "elapsed_s": 262.01, "phase": "build_complete", "result": "success", "skipped": 67, "updated_utc": "2026-12-06T19:02:57.551Z"}}
- Generation: 1103
- Artifact: build\game\generation-1103\game-g1103.dll
- Journal path: C:\mimita-v9\logs\2026-12-07\20261207_220419\server-01\events.jsonl
- Session ID: session-5ee42118fda2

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
M ROADMAP.md
 M config/analytics.json
 M config/cameras/vehicle-camera.json
 M config/maps/rl_arena.json
 M config/vehicle-profiles/rl_soccar.json
 M config/vehicle-profiles/rl_soccar_freeplay.json
 M devscripts/agent_coord.py
 m devscripts/blender-ai
 M devscripts/dev-launch-modes.json
 M devscripts/dev_loop/gui.py
 M devscripts/game_build_worker.py
 M devscripts/quality/test_agent_coord.py
 M devscripts/rl-events.py
 M devscripts/scenarios/suites/rl_gold_baseline_v1.json
 M docs/architecture/naming/canonical-names.md
 M docs/changelog/2026-12-07/20261207_193759-overseer-performance-evidence-journal-sample-and-build-request-watch.md
 M docs/issues/README.md
 M docs/issues/architecture/20261120-one-contact-path-with-purpose-and-damage-flags-s-issue-93bd29a36d24.md
 M docs/issues/bug/20261120-frame-consistency-no-frame-below-240-fps-issue-549680e53b26.md
 M docs/issues/bug/20261120-visible-melee-contact-passes-through-and-is-not--issue-04079f42c6f9.md
 M docs/issues/bug/20261120-wake-adapter-cannot-launch-opencode-api-key-expi-issue-36579a10979a.md
 M docs/issues/bug/20261121-dev-loop-reliability-degrades-under-high-cpu-or--issue-2a5c5da53565.md
 M docs/issues/bug/20261206-payload-npcs-seek-the-cart-position-as-home-figh-issue-676d43d88c5a.md
 M docs/issues/bug/20261207-open-the-in-game-console-from-every-window-state-issue-433863e8495b.md
 M docs/issues/build-friction/20261122-wait-over-budget-exe-build-at-setup-issue-34969db31bf6.md
 M docs/issues/capability/20261120-any-device-normalized-input-for-gameplay-and-cre-issue-22e043046cd0.md
 M docs/issues/capability/20261121-long-horizon-vr-cross-platform-live-creator-and--issue-5534074d9309.md
 M docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md
 M docs/issues/capability/20261204-rl-freeplay-car-ball-1-1-physics-contract-rocket-issue-9a83c12db29a.md
 M docs/issues/capability/20261206-automated-60-hz-240-fps-acceptance-gate-for-the--issue-e69d9b2c3837.md
 M docs/issues/capability/20261207-all-mode-performance-and-rocket-league-regressio-issue-f7be57b463a0.md
 M docs/issues/capability/20261207-rocket-league-end-to-end-implementation-backlog-issue-76c1a6c2ff82.md
 M docs/issues/docs/20261120-spec-review-build-queue-runtime-registry-subagen-issue-394f2607b148.md
 M docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md
 M docs/issues/improvement/20261120-agent-wake-next-work-and-observe-context-bundle-issue-6907072bb155.md
 M docs/issues/improvement/20261120-end-to-end-mimita-development-and-networking-con-issue-cf9cd77eb056.md
 M docs/issues/improvement/20261120-make-small-desktop-behavior-fixes-discoverable-a-issue-0cdac76fb006.md
 M docs/issues/improvement/20261120-measure-storage-usage-and-keep-log-retention-bou-issue-3f776ce60511.md
 M docs/issues/improvement/20261120-permit-safe-non-overlapping-section-leases-in-sh-issue-c55b45bd457f.md
 M docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md
 M docs/issues/improvement/20261121-automatically-trace-every-client-frame-below-240-issue-13d080318e1c.md
 M docs/issues/improvement/20261121-review-and-sort-the-new-autonomy-vehicle-and-pla-issue-4392f56334ef.md
 M docs/issues/improvement/20261205-queue-build-requests-through-resource-pressure-a-issue-9e89c73e5209.md
 M docs/issues/improvement/20261206-compact-npc-observation-telemetry-event-size-bud-issue-879697346dab.md
 M docs/issues/improvement/20261206-spec-lint-rule-headers-and-generated-freshness-i-issue-b40f1851af88.md
 M docs/issues/risk/20261120-risk-premature-hot-layer-migration-without-live--issue-23148d00bf5b.md
 M docs/issues/tech-debt/20261123-header-fan-out-split-high-inclusion-headers-npc--issue-196c3045b4cb.md
 M docs/specs/creator-tools/code-editor.md
 M docs/specs/creators/monster-authoring.md
 M docs/specs/dev-loop/agent-coordination.md
 M docs/specs/dev-loop/agent-self-improvement.md
 M docs/specs/dev-loop/build-time-observability.md
 M docs/specs/dev-loop/change-to-evidence-latency.md
 M docs/specs/entity-editor/entity-editor.md
 M docs/specs/gamemodes/rpg-vertical-plan.md
 M docs/specs/input/input-router.md
 M docs/specs/mods/luau-scripting.md
 M docs/specs/vehicles/rl-freeplay-1to1.md
 M docs/specs/vehicles/rocketsim-parity.md
 M docs/specs/world-projects/world-projects.md
 M src/camera-collision-probe.h
 M src/camera.cpp
 M src/camera.h
 M src/engine/engine-tick-camera.cpp
 M src/engine/engine-tick-combat.cpp
 M src/gamemode/arena-ball.cpp
 M src/gamemode/arena-ball.h
 M src/gamemode/map-config.cpp
 M src/gamemode/map-config.h
 M src/network/multiplayer-physical-entities.cpp
 M src/network/physical-entity-replication.cpp
 M src/network/server-packet-chat.cpp
 M src/physics/movement/physics-collision.cpp
 M src/physics/physical-entity.cpp
 M src/physics/physical-entity.h
 M src/vehicles/vehicle-profile.cpp
 M src/vehicles/vehicle-profile.h
 M src/vehicles/vehicle-system.cpp
 M src/vehicles/vehicle-types.h
?? devscripts/scenarios/rocket_ball_handoff_v1.json
?? devscripts/scenarios/rocket_ball_moving_perf_v1.json
?? devscripts/scenarios/rocket_camera_rate_v1.json
?? devscripts/scenarios/rocket_dribble_v1.json
?? devscripts/scenarios/rocket_jump_max_v1.json
?? devscripts/scenarios/rocket_jump_min_v1.json
?? docs/changelog/2026-12-07/20261207_194901-one-command-240-fps-and-60-hz-test-proposal.md
?? docs/changelog/2026-12-07/20261207_200026-rocket-league-journal-volume-and-trace-attribution.md
?? docs/changelog/2026-12-07/20261207_201044-rl-physics-first-controls-and-performance-handoff.md
?? docs/changelog/2026-12-07/20261207_201336-overseer-rl-journal-growth-follow-up.md
?? docs/changelog/2026-12-07/20261207_202132-overseer-rl-wall-contact-and-journal-freshness-follow-up.md
?? docs/changelog/2026-12-07/20261207_202500-controller-shooter-input-spec.md
?? docs/changelog/2026-12-07/20261207_202558-creator-project-lua-map-editor-and-priority-queue.md
?? docs/changelog/2026-12-07/20261207_202659-overseer-stale-approved-build-request-review.md
?? docs/changelog/2026-12-07/20261207_203500-rl-p0-p6-ball-handoff-jump-cancel-camera.md
?? docs/changelog/2026-12-07/20261207_204900-queue-principles-and-lua-rpg-authoring.md
?? docs/changelog/2026-12-07/20261207_211400-controller-input-regression-contract.md
?? docs/changelog/2026-12-07/20261207_212029-human-preference-decision-cards.md
?? docs/changelog/2026-12-07/20261207_213345-build-lifecycle-clocks-and-tu-destination-trace.md
?? docs/changelog/2026-12-07/20261207_214913-overseer-wake-issue-context-repair.md
?? docs/changelog/2026-12-07/20261207_2157-overseer-risk-framing-and-rl-stale-wait.md
?? docs/changelog/2026-12-07/20261207_220702-monster-editor-workflow.md
?? docs/changelog/2026-12-07/20261207_2215-ball-motion-fps-live-trace.md
?? docs/changelog/2026-12-07/20261207_2229-overseer-gen1101-proof-and-log-volume.md
?? docs/changelog/2026-12-07/20261207_2242-overseer-build-gap-and-live-journal.md
?? docs/changelog/2026-12-07/20261207_2244-overseer-live-journal-growth.md
?? docs/changelog/2026-12-07/20261207_2245-overseer-gpu-build-feasibility.md
?? docs/changelog/2026-12-07/20261207_2246-overseer-vehicle-trace-default.md
?? docs/changelog/2026-12-07/20261207_2248-ball-fps-whole-world-recovery-fix.md
?? docs/changelog/2026-12-07/20261207_2252-overseer-server-tick-window-size.md
?? docs/changelog/2026-12-07/20261207_2254-overseer-approved-camera-build-review.md
?? docs/changelog/2026-12-07/20261207_2305-overseer-melee-issue-context-repair.md
?? docs/changelog/2026-12-07/20261207_2310-rocket-league-camera-live-tuning.md
?? docs/changelog/2026-12-07/20261207_232124-overseer-records-expired-wake-auth-and-missed-fallback.md
?? docs/changelog/2026-12-07/20261207_233313-cpu-build-aggressiveness-and-gpu-feasibility-review.md
?? docs/changelog/2026-12-07/20261207_233744-live-journal-size-follow-up-and-lease-issue-context-repair.md
?? docs/changelog/2026-12-07/20261207_234327-stale-build-blocker-and-approved-request-oversight.md
?? docs/changelog/2026-12-07/20261207_234733-contact-authority-issue-context-and-owner-handoff.md
?? docs/changelog/2026-12-07/20261207_235756-performance-issue-completion-and-measured-build-bottleneck-review.md
?? docs/changelog/2026-12-08/
?? docs/handoffs/2026-12-07-rl-p0-p6-implementation-handoff.md
?? docs/handoffs/2026-12-07-rl-physics-first-controls-and-performance-handoff.md
?? docs/issues/build-friction/20261207-wait-over-budget-game-dll-build-at-game-build-issue-8d465efbe438.md
?? docs/issues/build-friction/20261207-wait-over-budget-game-dll-build-at-game-build-issue-a58218e88c37.md
?? docs/issues/tech-debt/20261207-coordinator-edit-commit-treats-uppercase-sha-256-issue-98e799cf5be5.md
?? docs/workflows/persistent-build-and-fanout-measurement-agent.md
```

## Captured diff stat

```text
ROADMAP.md                                         | 101 ++-
 config/analytics.json                              |   2 +-
 config/cameras/vehicle-camera.json                 |  39 +-
 config/maps/rl_arena.json                          |   4 +-
 config/vehicle-profiles/rl_soccar.json             |  12 +
 config/vehicle-profiles/rl_soccar_freeplay.json    |  12 +
 devscripts/agent_coord.py                          | 331 ++++++++-
 devscripts/blender-ai                              |   0
 devscripts/dev-launch-modes.json                   |  52 ++
 devscripts/dev_loop/gui.py                         |  16 +-
 devscripts/game_build_worker.py                    |  48 +-
 devscripts/quality/test_agent_coord.py             | 103 +++
 devscripts/rl-events.py                            |  11 +
 .../scenarios/suites/rl_gold_baseline_v1.json      |  30 +
 docs/architecture/naming/canonical-names.md        |   4 +-
 ...dence-journal-sample-and-build-request-watch.md |  43 +-
 docs/issues/README.md                              |  57 +-
 ...urpose-and-damage-flags-s-issue-93bd29a36d24.md |  30 +
 ...cy-no-frame-below-240-fps-issue-549680e53b26.md |  15 +
 ...asses-through-and-is-not--issue-04079f42c6f9.md |  47 ++
 ...nch-opencode-api-key-expi-issue-36579a10979a.md |  24 +
 ...grades-under-high-cpu-or--issue-2a5c5da53565.md |  38 +
 ...art-position-as-home-figh-issue-676d43d88c5a.md |  10 +
 ...e-from-every-window-state-issue-433863e8495b.md |  27 +
 ...budget-exe-build-at-setup-issue-34969db31bf6.md |  30 +
 ...nput-for-gameplay-and-cre-issue-22e043046cd0.md |  12 +
 ...latform-live-creator-and--issue-5534074d9309.md |   6 +
 ...onsters-worlds-economy-ch-issue-f671d8d149fd.md |  12 +
 ...1-physics-contract-rocket-issue-9a83c12db29a.md |  28 +
 ...-acceptance-gate-for-the--issue-e69d9b2c3837.md |  10 +
 ...d-rocket-league-regressio-issue-f7be57b463a0.md |  46 ++
 ...nd-implementation-backlog-issue-76c1a6c2ff82.md | 806 +++++++++++++++++++++
 ...-runtime-registry-subagen-issue-394f2607b148.md |  10 +
 ...d-continuous-issue-progre-issue-91e3384b219b.md |  50 ++
 ...nd-observe-context-bundle-issue-6907072bb155.md |  41 ++
 ...opment-and-networking-con-issue-cf9cd77eb056.md |  69 ++
 ...vior-fixes-discoverable-a-issue-0cdac76fb006.md |  22 +
 ...nd-keep-log-retention-bou-issue-3f776ce60511.md |  94 +++
 ...ping-section-leases-in-sh-issue-c55b45bd457f.md |  12 +
 ...uild-stage-and-investigat-issue-136d4553ff92.md | 185 +++++
 ...ry-client-frame-below-240-issue-13d080318e1c.md |  19 +
 ...-autonomy-vehicle-and-pla-issue-4392f56334ef.md |  12 +
 ...rough-resource-pressure-a-issue-9e89c73e5209.md |  50 ++
 ...-telemetry-event-size-bud-issue-879697346dab.md | 166 +++++
 ...and-generated-freshness-i-issue-b40f1851af88.md |   6 +
 ...r-migration-without-live--issue-23148d00bf5b.md |  22 +
 ...gh-inclusion-headers-npc--issue-196c3045b4cb.md |  67 ++
 docs/specs/creator-tools/code-editor.md            |  66 ++
 docs/specs/creators/monster-authoring.md           |  92 +++
 docs/specs/dev-loop/agent-coordination.md          |  22 +
 docs/specs/dev-loop/agent-self-improvement.md      |  67 ++
 docs/specs/dev-loop/build-time-observability.md    |  26 +
 docs/specs/dev-loop/change-to-evidence-latency.md  |  82 +++
 docs/specs/entity-editor/entity-editor.md          |  96 ++-
 docs/specs/gamemodes/rpg-vertical-plan.md          |  99 ++-
 docs/specs/input/input-router.md                   | 366 ++++++++++
 docs/specs/mods/luau-scripting.md                  | 140 +++-
 docs/specs/vehicles/rl-freeplay-1to1.md            | 228 +++++-
 docs/specs/vehicles/rocketsim-parity.md            |  27 +-
 docs/specs/world-projects/world-projects.md        |  68 ++
 src/camera-collision-probe.h                       |   7 +
 src/camera.cpp                                     |  44 +-
 src/camera.h                                       |   5 +
 src/engine/engine-tick-camera.cpp                  | 480 ++++++++++--
 src/engine/engine-tick-combat.cpp                  |   7 +-
 src/gamemode/arena-ball.cpp                        |  62 +-
 src/gamemode/arena-ball.h                          |   3 +-
 src/gamemode/map-config.cpp                        |   4 +
 src/gamemode/map-config.h                          |   5 +
 src/network/multiplayer-physical-entities.cpp      | 223 +++---
 src/network/physical-entity-replication.cpp        |  12 +-
 src/network/server-packet-chat.cpp                 |  90 ++-
 src/physics/movement/physics-collision.cpp         |  10 +
 src/physics/physical-entity.cpp                    | 403 ++++++++++-
 src/physics/physical-entity.h                      |   8 +
 src/vehicles/vehicle-profile.cpp                   |  17 +
 src/vehicles/vehicle-profile.h                     |  13 +
 src/vehicles/vehicle-system.cpp                    | 222 ++++--
 src/vehicles/vehicle-types.h                       |  11 +
 79 files changed, 5414 insertions(+), 422 deletions(-)
```

## Captured changed paths

```text
M	ROADMAP.md
M	config/analytics.json
M	config/cameras/vehicle-camera.json
M	config/maps/rl_arena.json
M	config/vehicle-profiles/rl_soccar.json
M	config/vehicle-profiles/rl_soccar_freeplay.json
M	devscripts/agent_coord.py
M	devscripts/blender-ai
M	devscripts/dev-launch-modes.json
M	devscripts/dev_loop/gui.py
M	devscripts/game_build_worker.py
M	devscripts/quality/test_agent_coord.py
M	devscripts/rl-events.py
M	devscripts/scenarios/suites/rl_gold_baseline_v1.json
M	docs/architecture/naming/canonical-names.md
M	docs/changelog/2026-12-07/20261207_193759-overseer-performance-evidence-journal-sample-and-build-request-watch.md
M	docs/issues/README.md
M	docs/issues/architecture/20261120-one-contact-path-with-purpose-and-damage-flags-s-issue-93bd29a36d24.md
M	docs/issues/bug/20261120-frame-consistency-no-frame-below-240-fps-issue-549680e53b26.md
M	docs/issues/bug/20261120-visible-melee-contact-passes-through-and-is-not--issue-04079f42c6f9.md
M	docs/issues/bug/20261120-wake-adapter-cannot-launch-opencode-api-key-expi-issue-36579a10979a.md
M	docs/issues/bug/20261121-dev-loop-reliability-degrades-under-high-cpu-or--issue-2a5c5da53565.md
M	docs/issues/bug/20261206-payload-npcs-seek-the-cart-position-as-home-figh-issue-676d43d88c5a.md
M	docs/issues/bug/20261207-open-the-in-game-console-from-every-window-state-issue-433863e8495b.md
M	docs/issues/build-friction/20261122-wait-over-budget-exe-build-at-setup-issue-34969db31bf6.md
M	docs/issues/capability/20261120-any-device-normalized-input-for-gameplay-and-cre-issue-22e043046cd0.md
M	docs/issues/capability/20261121-long-horizon-vr-cross-platform-live-creator-and--issue-5534074d9309.md
M	docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md
M	docs/issues/capability/20261204-rl-freeplay-car-ball-1-1-physics-contract-rocket-issue-9a83c12db29a.md
M	docs/issues/capability/20261206-automated-60-hz-240-fps-acceptance-gate-for-the--issue-e69d9b2c3837.md
M	docs/issues/capability/20261207-all-mode-performance-and-rocket-league-regressio-issue-f7be57b463a0.md
M	docs/issues/capability/20261207-rocket-league-end-to-end-implementation-backlog-issue-76c1a6c2ff82.md
M	docs/issues/docs/20261120-spec-review-build-queue-runtime-registry-subagen-issue-394f2607b148.md
M	docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md
M	docs/issues/improvement/20261120-agent-wake-next-work-and-observe-context-bundle-issue-6907072bb155.md
M	docs/issues/improvement/20261120-end-to-end-mimita-development-and-networking-con-issue-cf9cd77eb056.md
M	docs/issues/improvement/20261120-make-small-desktop-behavior-fixes-discoverable-a-issue-0cdac76fb006.md
M	docs/issues/improvement/20261120-measure-storage-usage-and-keep-log-retention-bou-issue-3f776ce60511.md
M	docs/issues/improvement/20261120-permit-safe-non-overlapping-section-leases-in-sh-issue-c55b45bd457f.md
M	docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md
M	docs/issues/improvement/20261121-automatically-trace-every-client-frame-below-240-issue-13d080318e1c.md
M	docs/issues/improvement/20261121-review-and-sort-the-new-autonomy-vehicle-and-pla-issue-4392f56334ef.md
M	docs/issues/improvement/20261205-queue-build-requests-through-resource-pressure-a-issue-9e89c73e5209.md
M	docs/issues/improvement/20261206-compact-npc-observation-telemetry-event-size-bud-issue-879697346dab.md
M	docs/issues/improvement/20261206-spec-lint-rule-headers-and-generated-freshness-i-issue-b40f1851af88.md
M	docs/issues/risk/20261120-risk-premature-hot-layer-migration-without-live--issue-23148d00bf5b.md
M	docs/issues/tech-debt/20261123-header-fan-out-split-high-inclusion-headers-npc--issue-196c3045b4cb.md
M	docs/specs/creator-tools/code-editor.md
M	docs/specs/creators/monster-authoring.md
M	docs/specs/dev-loop/agent-coordination.md
M	docs/specs/dev-loop/agent-self-improvement.md
M	docs/specs/dev-loop/build-time-observability.md
M	docs/specs/dev-loop/change-to-evidence-latency.md
M	docs/specs/entity-editor/entity-editor.md
M	docs/specs/gamemodes/rpg-vertical-plan.md
M	docs/specs/input/input-router.md
M	docs/specs/mods/luau-scripting.md
M	docs/specs/vehicles/rl-freeplay-1to1.md
M	docs/specs/vehicles/rocketsim-parity.md
M	docs/specs/world-projects/world-projects.md
M	src/camera-collision-probe.h
M	src/camera.cpp
M	src/camera.h
M	src/engine/engine-tick-camera.cpp
M	src/engine/engine-tick-combat.cpp
M	src/gamemode/arena-ball.cpp
M	src/gamemode/arena-ball.h
M	src/gamemode/map-config.cpp
M	src/gamemode/map-config.h
M	src/network/multiplayer-physical-entities.cpp
M	src/network/physical-entity-replication.cpp
M	src/network/server-packet-chat.cpp
M	src/physics/movement/physics-collision.cpp
M	src/physics/physical-entity.cpp
M	src/physics/physical-entity.h
M	src/vehicles/vehicle-profile.cpp
M	src/vehicles/vehicle-profile.h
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
    "latest_successful_build": "2026-12-06T19:03:00.569282Z",
    "latest_successful_build_id": "2026-12-06T19:03:00.569282Z:932e6f5d13b5e7eb074e3fa18d83c02a8a72de1b80bf014ce6ef738165faed2f",
    "latest_successful_source_generation": 5
  },
  "game_current": {
    "build_mode": "debug",
    "code_hash": "eb2db5b1df8a213ec2d8f41207e5243d471ea01e6046934f5edb7febbb8c59a6",
    "dll": "build\\game\\generation-1103\\game-g1103.dll",
    "generation": 1103,
    "revision": "6f86435975b5e16627b85705c7e1f99e2b4b4e514e3ec170896617fcfa405c4d",
    "status": "ok"
  },
  "game_ready": {
    "dll": "build\\game\\generation-1103\\game-g1103.dll",
    "generation": 1103,
    "published_utc": "2026-12-07T22:36:15.753Z",
    "revision": "6f86435975b5e16627b85705c7e1f99e2b4b4e514e3ec170896617fcfa405c4d",
    "status": "ready"
  },
  "progress": {
    "compiled": 20,
    "elapsed_s": 262.01,
    "phase": "build_complete",
    "result": "success",
    "skipped": 67,
    "updated_utc": "2026-12-06T19:02:57.551Z"
  }
}
```
