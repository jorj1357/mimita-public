// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Git issue tracking comparison and focused workflow proposal

# Task

- Task ID: session-dcd37f8e90fc
- Session ID: session-dcd37f8e90fc
- Owner: agent-mimita-overseer
- Focus: Issue tracking and conflict workflow review
- Summary: Compared existing MiMITA issue/conflict tracking with GitHub concepts; added one scoped, measurable refinement to the existing forum issue. No code or shared authority changed.
- Status: proposal
- Date, time, timezone: 2026-12-08T08:04:36+00:00
- Branch: codex/creative-studio
- Base commit: b10ab757e193525c8c6cd9db005939e8d58847dc
- Final commit: b10ab757e193525c8c6cd9db005939e8d58847dc

# Pre-existing changes

- The checkout already contained unrelated source/config and documentation changes before this proposal. The generator's captured status below is a workspace snapshot, not authorship attribution. This session changed only the existing issue discussion and this changelog; no source, config, build, or runtime process was changed.
- Earlier Git-inspired proposals were already present in issue-a07a25102c92. This session added a distinct clarification: separate Git's version history from GitHub's issue/PR workflow, and pilot a cold-readable projection over existing MiMITA records.

# Requested behavior

The user asked to look more at how Git handles conflicts and issue tracking and use useful ideas to improve MiMITA's issue tracking.

# Decision record (no source or config change)

## Change: Append a scoped GitHub-style workflow refinement to issue-a07a25102c92
- Problem and observed evidence: MiMITA already stores exact user context, issue states/owners/tasks, forum proposals, proof, and conflict entries; prior issue proposals already cover typed relations and change-set hashes. A 2026-12-08 audit found the issue can be hard to navigate as one end-to-end record, and current shared-checkout rules do not allow adopting GitHub's branch/PR workflow literally.
- Options considered:
  1. Create a parallel issue tracker or require branches/PRs - rejected because duplication would create another authority and conflicts with the current one-checkout policy.
  2. Append another broad duplicate proposal - rejected because existing issue discussion already contains broad Git-inspired proposals.
  3. Add a focused proposal for one cold-reader issue overview and measurable pilot - chosen because it tests discoverability while reusing existing brain records.
- Why this option: it preserves the human quote and issue history, avoids premature schema/authority changes, and makes the next design decision testable.
- Falsifiable check: on one selected issue, a contributor who did not do the work can locate the exact quote, status/owner/next step, relationships, changed paths/change identity, conflict state, and build/run/proof from the overview; record missing-field rate and time to identify next action.
- Rollback: no source/config rollback; supersede this append-only proposal with a later issue entry if the pilot shows it adds friction.

# Specification alignment

- Current specification paths: `docs/specs/dev-loop/agent-coordination.md`; `docs/specs/dev-loop/issue-forums.md`.
- Exact requirements: the shared brain remains authoritative; issue reports stay verbatim and immutable; discussions are append-only; proof is distinct from status; conflicts and leases retain their existing authority.
- Why the change follows the specification: the proposal reuses the existing records and asks for a read-only projection/pilot before proposing implementation.
- Conflicts or decisions: GitHub-style branches and pull requests are not adopted under the current shared-checkout policy.

# Exact implementation changes

## File: `docs/issues/improvement/20261127-event-driven-build-approval-and-forum-style-issu-issue-a07a25102c92.md`

- Lines/functions/headings: appended the `GITHUB ISSUE-WORKFLOW COMPARISON` proposal near the end of the issue's agent suggestions.
- Old content or behavior: existing append-only discussion with prior Git-inspired proposals; no text was replaced.
- New content or behavior: clarified the Git versus GitHub distinction and proposed a cold-reader pilot with issue/task/change-set/build-run-proof mapping and measurable missing-field/time-to-next-action outcomes.
- Reason: the user asked to improve issue tracking using useful Git-style practices.
- Why unrelated behavior is preserved: the proposal is advisory only; it changes no coordinator behavior, issue status, ownership, build authority, or source/config.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `config/analytics.json` |  |  |  | git checkout -- config/analytics.json |
| `config/cameras/vehicle-camera.json` |  |  |  | git checkout -- config/cameras/vehicle-camera.json |
| `config/debuglogger.json` |  |  |  | git checkout -- config/debuglogger.json |
| `config/input/gamepad.json` |  |  |  | git checkout -- config/input/gamepad.json |
| `config/vehicle-profiles/rl_soccar.json` |  |  |  | git checkout -- config/vehicle-profiles/rl_soccar.json |
| `config/vehicle-profiles/rl_soccar_freeplay.json` |  |  |  | git checkout -- config/vehicle-profiles/rl_soccar_freeplay.json |
| `devscripts/blender-ai` |  |  |  | git checkout -- devscripts/blender-ai |
| `devscripts/build-report.py` |  |  |  | git checkout -- devscripts/build-report.py |
| `devscripts/dev_loop/game_build.py` |  |  |  | git checkout -- devscripts/dev_loop/game_build.py |
| `devscripts/game_build_worker.py` |  |  |  | git checkout -- devscripts/game_build_worker.py |
| `devscripts/quality/test_agent_coord.py` |  |  |  | git checkout -- devscripts/quality/test_agent_coord.py |
| `devscripts/quality/test_game_build_time_report.py` |  |  |  | git checkout -- devscripts/quality/test_game_build_time_report.py |
| `devscripts/rl-events.py` |  |  |  | git checkout -- devscripts/rl-events.py |
| `devscripts/scenarios/rocket_ball_handoff_v1.json` |  |  |  | git checkout -- devscripts/scenarios/rocket_ball_handoff_v1.json |
| `devscripts/scenarios/rocket_camera_rate_v1.json` |  |  |  | git checkout -- devscripts/scenarios/rocket_camera_rate_v1.json |
| `devscripts/scenarios/suites/rl_gold_baseline_v1.json` |  |  |  | git checkout -- devscripts/scenarios/suites/rl_gold_baseline_v1.json |
| `docs/handoffs/2026-12-07-rl-p0-p6-implementation-handoff.md` |  |  |  | git checkout -- docs/handoffs/2026-12-07-rl-p0-p6-implementation-handoff.md |
| `docs/issues/README.md` |  |  |  | git checkout -- docs/issues/README.md |
| `docs/issues/bug/20261120-visible-melee-contact-passes-through-and-is-not--issue-04079f42c6f9.md` |  |  |  | git checkout -- docs/issues/bug/20261120-visible-melee-contact-passes-through-and-is-not--issue-04079f42c6f9.md |
| `docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-c845e5ba04db.md` |  |  |  | git checkout -- docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-c845e5ba04db.md |
| `docs/issues/build-friction/20261206-journal-quota-startup-stalls-isolated-test-runs--issue-13e207f5b05a.md` |  |  |  | git checkout -- docs/issues/build-friction/20261206-journal-quota-startup-stalls-isolated-test-runs--issue-13e207f5b05a.md |
| `docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md` |  |  |  | git checkout -- docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md |
| `docs/issues/capability/20261207-rocket-league-end-to-end-implementation-backlog-issue-76c1a6c2ff82.md` |  |  |  | git checkout -- docs/issues/capability/20261207-rocket-league-end-to-end-implementation-backlog-issue-76c1a6c2ff82.md |
| `docs/issues/feature/20261120-creator-workflow-end-to-end-implementation-issue-565902eed8a7.md` |  |  |  | git checkout -- docs/issues/feature/20261120-creator-workflow-end-to-end-implementation-issue-565902eed8a7.md |
| `docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md` |  |  |  | git checkout -- docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md |
| `docs/issues/improvement/20261120-measure-storage-usage-and-keep-log-retention-bou-issue-3f776ce60511.md` |  |  |  | git checkout -- docs/issues/improvement/20261120-measure-storage-usage-and-keep-log-retention-bou-issue-3f776ce60511.md |
| `docs/issues/improvement/20261120-permit-safe-non-overlapping-section-leases-in-sh-issue-c55b45bd457f.md` |  |  |  | git checkout -- docs/issues/improvement/20261120-permit-safe-non-overlapping-section-leases-in-sh-issue-c55b45bd457f.md |
| `docs/issues/improvement/20261120-track-agent-work-time-and-phase-latency-issue-89c11130189a.md` |  |  |  | git checkout -- docs/issues/improvement/20261120-track-agent-work-time-and-phase-latency-issue-89c11130189a.md |
| `docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md` |  |  |  | git checkout -- docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md |
| `docs/issues/improvement/20261121-require-shared-issue-updates-for-findings-and-cr-issue-70cbf4d13c02.md` |  |  |  | git checkout -- docs/issues/improvement/20261121-require-shared-issue-updates-for-findings-and-cr-issue-70cbf4d13c02.md |
| `docs/issues/improvement/20261127-event-driven-build-approval-and-forum-style-issu-issue-a07a25102c92.md` |  |  |  | git checkout -- docs/issues/improvement/20261127-event-driven-build-approval-and-forum-style-issu-issue-a07a25102c92.md |
| `docs/issues/improvement/20261206-compact-npc-observation-telemetry-event-size-bud-issue-879697346dab.md` |  |  |  | git checkout -- docs/issues/improvement/20261206-compact-npc-observation-telemetry-event-size-bud-issue-879697346dab.md |
| `docs/specs/README.md` |  |  |  | git checkout -- docs/specs/README.md |
| `docs/specs/animations/animation-editor.md` |  |  |  | git checkout -- docs/specs/animations/animation-editor.md |
| `docs/specs/creator-tools/weapon-authoring.md` |  |  |  | git checkout -- docs/specs/creator-tools/weapon-authoring.md |
| `docs/specs/creators/model-and-texture-editor.md` |  |  |  | git checkout -- docs/specs/creators/model-and-texture-editor.md |
| `docs/specs/creators/monster-authoring.md` |  |  |  | git checkout -- docs/specs/creators/monster-authoring.md |
| `docs/specs/creators/npc-dialogue-and-shop.md` |  |  |  | git checkout -- docs/specs/creators/npc-dialogue-and-shop.md |
| `docs/specs/data-saving/rpg-world-profile-sync.md` |  |  |  | git checkout -- docs/specs/data-saving/rpg-world-profile-sync.md |
| `docs/specs/dev-loop/agent-self-improvement.md` |  |  |  | git checkout -- docs/specs/dev-loop/agent-self-improvement.md |
| `docs/specs/dev-loop/build-time-observability.md` |  |  |  | git checkout -- docs/specs/dev-loop/build-time-observability.md |
| `docs/specs/gamemodes/rpg-vertical-plan.md` |  |  |  | git checkout -- docs/specs/gamemodes/rpg-vertical-plan.md |
| `docs/specs/gamemodes/rpg.md` |  |  |  | git checkout -- docs/specs/gamemodes/rpg.md |
| `docs/specs/mods/luau-scripting.md` |  |  |  | git checkout -- docs/specs/mods/luau-scripting.md |
| `docs/specs/vehicles/rl-freeplay-1to1.md` |  |  |  | git checkout -- docs/specs/vehicles/rl-freeplay-1to1.md |
| `shaders/basic.frag` |  |  |  | git checkout -- shaders/basic.frag |
| `src/engine/engine-tick-camera.cpp` |  |  |  | git checkout -- src/engine/engine-tick-camera.cpp |
| `src/engine/engine-tick-render.cpp` |  |  |  | git checkout -- src/engine/engine-tick-render.cpp |
| `src/input/gamepad-input.h` |  |  |  | git checkout -- src/input/gamepad-input.h |
| `src/network/multiplayer-physical-entities.cpp` |  |  |  | git checkout -- src/network/multiplayer-physical-entities.cpp |
| `src/network/server-packet-chat.cpp` |  |  |  | git checkout -- src/network/server-packet-chat.cpp |
| `src/network/vehicle-networking.cpp` |  |  |  | git checkout -- src/network/vehicle-networking.cpp |
| `src/physics/physical-entity.cpp` |  |  |  | git checkout -- src/physics/physical-entity.cpp |
| `src/physics/physical-entity.h` |  |  |  | git checkout -- src/physics/physical-entity.h |
| `src/vehicles/vehicle-commands.cpp` |  |  |  | git checkout -- src/vehicles/vehicle-commands.cpp |
| `src/vehicles/vehicle-profile.cpp` |  |  |  | git checkout -- src/vehicles/vehicle-profile.cpp |
| `src/vehicles/vehicle-profile.h` |  |  |  | git checkout -- src/vehicles/vehicle-profile.h |
| `src/vehicles/vehicle-system.cpp` |  |  |  | git checkout -- src/vehicles/vehicle-system.cpp |
| `src/vehicles/vehicle-system.h` |  |  |  | git checkout -- src/vehicles/vehicle-system.h |
| `src/world/world-gltf-loader.cpp` |  |  |  | git checkout -- src/world/world-gltf-loader.cpp |
| `devscripts/scenarios/baselines/rl_gold_gen1103_pre.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/baselines/rl_gold_gen1103_pre.json' |
| `devscripts/scenarios/baselines/rl_gold_gen1106_post.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/baselines/rl_gold_gen1106_post.json' |
| `devscripts/scenarios/rocket_air_dribble_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/rocket_air_dribble_v1.json' |
| `devscripts/scenarios/rocket_ball_containment_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/rocket_ball_containment_v1.json' |
| `devscripts/scenarios/rocket_goal_early_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/rocket_goal_early_v1.json' |
| `devscripts/scenarios/rocket_goal_full_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/rocket_goal_full_v1.json' |
| `devscripts/scenarios/rocket_seat_policy_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/rocket_seat_policy_v1.json' |
| `devscripts/scenarios/rocket_wall_climb_speed_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/rocket_wall_climb_speed_v1.json' |
| `docs/changelog/2026-12-08/20261208_0545-rocket-league-spoken-report-intake.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-08/20261208_0545-rocket-league-spoken-report-intake.md' |
| `docs/changelog/2026-12-08/20261208_054800-spec-ideal-and-creator-task-order.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-08/20261208_054800-spec-ideal-and-creator-task-order.md' |
| `docs/changelog/2026-12-08/20261208_055234-git-style-issue-and-conflict-workflow-review.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-08/20261208_055234-git-style-issue-and-conflict-workflow-review.md' |
| `docs/changelog/2026-12-08/20261208_055702-conflict-ledger-audit.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-08/20261208_055702-conflict-ledger-audit.md' |
| `docs/changelog/2026-12-08/20261208_060938-live-rl-event-size-and-conflict-tracking-evidence.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-08/20261208_060938-live-rl-event-size-and-conflict-tracking-evidence.md' |
| `docs/changelog/2026-12-08/20261208_062235-overseer-live-journal-and-build-reservation-follow-up.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-08/20261208_062235-overseer-live-journal-and-build-reservation-follow-up.md' |
| `docs/changelog/2026-12-08/20261208_063232-git-inspired-issue-and-conflict-workflow-proposal.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-08/20261208_063232-git-inspired-issue-and-conflict-workflow-proposal.md' |
| `docs/changelog/2026-12-08/20261208_065101-route-rocket-league-context-and-record-shared-prompt-gap.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-08/20261208_065101-route-rocket-league-context-and-record-shared-prompt-gap.md' |
| `docs/changelog/2026-12-08/20261208_070000-build-millisecond-ledger-and-phase-accounting.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-08/20261208_070000-build-millisecond-ledger-and-phase-accounting.md' |
| `docs/changelog/2026-12-08/20261208_070100-git-inspired-issue-mergeability-and-isolated-run-failures.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-08/20261208_070100-git-inspired-issue-mergeability-and-isolated-run-failures.md' |
| `docs/changelog/2026-12-08/20261208_071000-overseer-journal-volume-and-duplicate-wait-evidence.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-08/20261208_071000-overseer-journal-volume-and-duplicate-wait-evidence.md' |
| `docs/changelog/2026-12-08/20261208_0715-rl-camera-seat-dribble-goal-smoothing-wall.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-08/20261208_0715-rl-camera-seat-dribble-goal-smoothing-wall.md' |
| `docs/changelog/2026-12-08/20261208_071500-rpg-ideal-and-agent-handoffs.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-08/20261208_071500-rpg-ideal-and-agent-handoffs.md' |
| `docs/changelog/2026-12-08/20261208_071800-overseer-failed-build-and-live-journal-update.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-08/20261208_071800-overseer-failed-build-and-live-journal-update.md' |
| `docs/changelog/2026-12-08/20261208_073416-git-inspired-issue-intake-and-generation-1108-proof-follow-up.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-08/20261208_073416-git-inspired-issue-intake-and-generation-1108-proof-follow-up.md' |
| `docs/changelog/2026-12-08/20261208_074025-generation-1108-containment-evidence-handoff.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-08/20261208_074025-generation-1108-containment-evidence-handoff.md' |
| `docs/changelog/2026-12-08/20261208_074823-live-rocket-league-journal-contributor-sample.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-08/20261208_074823-live-rocket-league-journal-contributor-sample.md' |
| `docs/changelog/2026-12-08/20261208_075405-git-style-conflict-record-schema-audit.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-08/20261208_075405-git-style-conflict-record-schema-audit.md' |
| `docs/changelog/2026-12-08/20261208_075743-repeat-stale-active-coordinator-records.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-08/20261208_075743-repeat-stale-active-coordinator-records.md' |
| `docs/issues/build-friction/20261208-wait-over-budget-game-dll-build-at-game-build-issue-80753e6bcf74.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261208-wait-over-budget-game-dll-build-at-game-build-issue-80753e6bcf74.md' |
| `docs/issues/build-friction/20261208-wait-over-budget-game-dll-build-at-game-build-issue-c28142be575d.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261208-wait-over-budget-game-dll-build-at-game-build-issue-c28142be575d.md' |
| `docs/issues/build-friction/20261208-wait-over-budget-game-dll-build-at-game-build-issue-c2eac683a94b.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261208-wait-over-budget-game-dll-build-at-game-build-issue-c2eac683a94b.md' |
| `docs/measurements/20261208_0602-rl-freeplay-client-journal-size.json` |  |  |  | Remove-Item -LiteralPath 'docs/measurements/20261208_0602-rl-freeplay-client-journal-size.json' |
| `docs/measurements/20261208_0602-rl-freeplay-server-journal-size.json` |  |  |  | Remove-Item -LiteralPath 'docs/measurements/20261208_0602-rl-freeplay-server-journal-size.json' |
| `docs/measurements/20261208_0619-rl-freeplay-client-active-segment.json` |  |  |  | Remove-Item -LiteralPath 'docs/measurements/20261208_0619-rl-freeplay-client-active-segment.json' |
| `docs/measurements/20261208_0619-rl-freeplay-server-active-segment.json` |  |  |  | Remove-Item -LiteralPath 'docs/measurements/20261208_0619-rl-freeplay-server-active-segment.json' |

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
- Focus: Issue tracking and conflict workflow review
- Files to check:
- What another agent should not redo:
- Next exact step:

# Automatic evidence

- Branch/base/final: codex/creative-studio / b10ab757e193525c8c6cd9db005939e8d58847dc / b10ab757e193525c8c6cd9db005939e8d58847dc
- Git status: captured below
- Diff stat: captured below
- Build identity: {"dev_loop": {"build_authority": "dev-loop", "build_status": "published_stale", "latest_build_stale": true, "latest_successful_build": "2026-12-06T19:03:00.569282Z", "latest_successful_build_id": "2026-12-06T19:03:00.569282Z:932e6f5d13b5e7eb074e3fa18d83c02a8a72de1b80bf014ce6ef738165faed2f", "latest_successful_source_generation": 5}, "game_current": {"build_mode": "debug", "code_hash": "ccffc93f0a251899584d64b0d8a2a1057f3717f3b46597b7222704d5f1b42609", "dll": "build\\game\\generation-1108\\game-g1108.dll", "generation": 1108, "revision": "c67cf6f2383fc8f1cf1551bd5dd07a4a404036776a464c9d3ae0a909b7977b16", "status": "ok"}, "game_ready": {"dll": "build\\game\\generation-1108\\game-g1108.dll", "generation": 1108, "published_utc": "2026-12-08T07:30:06.525Z", "revision": "c67cf6f2383fc8f1cf1551bd5dd07a4a404036776a464c9d3ae0a909b7977b16", "status": "ready"}, "progress": {"compiled": 20, "elapsed_s": 262.01, "phase": "build_complete", "result": "success", "skipped": 67, "updated_utc": "2026-12-06T19:02:57.551Z"}}
- Generation: 1108
- Artifact: build\game\generation-1108\game-g1108.dll
- Journal path: C:\mimita-v9\logs\2026-12-08\20261208_075749\server-01\events.jsonl
- Session ID: session-dcd37f8e90fc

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
M config/analytics.json
 M config/cameras/vehicle-camera.json
 M config/debuglogger.json
 M config/input/gamepad.json
 M config/vehicle-profiles/rl_soccar.json
 M config/vehicle-profiles/rl_soccar_freeplay.json
 m devscripts/blender-ai
 M devscripts/build-report.py
 M devscripts/dev_loop/game_build.py
 M devscripts/game_build_worker.py
 M devscripts/quality/test_agent_coord.py
 M devscripts/quality/test_game_build_time_report.py
 M devscripts/rl-events.py
 M devscripts/scenarios/rocket_ball_handoff_v1.json
 M devscripts/scenarios/rocket_camera_rate_v1.json
 M devscripts/scenarios/suites/rl_gold_baseline_v1.json
 M docs/handoffs/2026-12-07-rl-p0-p6-implementation-handoff.md
 M docs/issues/README.md
 M docs/issues/bug/20261120-visible-melee-contact-passes-through-and-is-not--issue-04079f42c6f9.md
 M docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-c845e5ba04db.md
 M docs/issues/build-friction/20261206-journal-quota-startup-stalls-isolated-test-runs--issue-13e207f5b05a.md
 M docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md
 M docs/issues/capability/20261207-rocket-league-end-to-end-implementation-backlog-issue-76c1a6c2ff82.md
 M docs/issues/feature/20261120-creator-workflow-end-to-end-implementation-issue-565902eed8a7.md
 M docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md
 M docs/issues/improvement/20261120-measure-storage-usage-and-keep-log-retention-bou-issue-3f776ce60511.md
 M docs/issues/improvement/20261120-permit-safe-non-overlapping-section-leases-in-sh-issue-c55b45bd457f.md
 M docs/issues/improvement/20261120-track-agent-work-time-and-phase-latency-issue-89c11130189a.md
 M docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md
 M docs/issues/improvement/20261121-require-shared-issue-updates-for-findings-and-cr-issue-70cbf4d13c02.md
 M docs/issues/improvement/20261127-event-driven-build-approval-and-forum-style-issu-issue-a07a25102c92.md
 M docs/issues/improvement/20261206-compact-npc-observation-telemetry-event-size-bud-issue-879697346dab.md
 M docs/specs/README.md
 M docs/specs/animations/animation-editor.md
 M docs/specs/creator-tools/weapon-authoring.md
 M docs/specs/creators/model-and-texture-editor.md
 M docs/specs/creators/monster-authoring.md
 M docs/specs/creators/npc-dialogue-and-shop.md
 M docs/specs/data-saving/rpg-world-profile-sync.md
 M docs/specs/dev-loop/agent-self-improvement.md
 M docs/specs/dev-loop/build-time-observability.md
 M docs/specs/gamemodes/rpg-vertical-plan.md
 M docs/specs/gamemodes/rpg.md
 M docs/specs/mods/luau-scripting.md
 M docs/specs/vehicles/rl-freeplay-1to1.md
 M shaders/basic.frag
 M src/engine/engine-tick-camera.cpp
 M src/engine/engine-tick-render.cpp
 M src/input/gamepad-input.h
 M src/network/multiplayer-physical-entities.cpp
 M src/network/server-packet-chat.cpp
 M src/network/vehicle-networking.cpp
 M src/physics/physical-entity.cpp
 M src/physics/physical-entity.h
 M src/vehicles/vehicle-commands.cpp
 M src/vehicles/vehicle-profile.cpp
 M src/vehicles/vehicle-profile.h
 M src/vehicles/vehicle-system.cpp
 M src/vehicles/vehicle-system.h
 M src/world/world-gltf-loader.cpp
?? devscripts/scenarios/baselines/rl_gold_gen1103_pre.json
?? devscripts/scenarios/baselines/rl_gold_gen1106_post.json
?? devscripts/scenarios/rocket_air_dribble_v1.json
?? devscripts/scenarios/rocket_ball_containment_v1.json
?? devscripts/scenarios/rocket_goal_early_v1.json
?? devscripts/scenarios/rocket_goal_full_v1.json
?? devscripts/scenarios/rocket_seat_policy_v1.json
?? devscripts/scenarios/rocket_wall_climb_speed_v1.json
?? docs/changelog/2026-12-08/20261208_0545-rocket-league-spoken-report-intake.md
?? docs/changelog/2026-12-08/20261208_054800-spec-ideal-and-creator-task-order.md
?? docs/changelog/2026-12-08/20261208_055234-git-style-issue-and-conflict-workflow-review.md
?? docs/changelog/2026-12-08/20261208_055702-conflict-ledger-audit.md
?? docs/changelog/2026-12-08/20261208_060938-live-rl-event-size-and-conflict-tracking-evidence.md
?? docs/changelog/2026-12-08/20261208_062235-overseer-live-journal-and-build-reservation-follow-up.md
?? docs/changelog/2026-12-08/20261208_063232-git-inspired-issue-and-conflict-workflow-proposal.md
?? docs/changelog/2026-12-08/20261208_065101-route-rocket-league-context-and-record-shared-prompt-gap.md
?? docs/changelog/2026-12-08/20261208_070000-build-millisecond-ledger-and-phase-accounting.md
?? docs/changelog/2026-12-08/20261208_070100-git-inspired-issue-mergeability-and-isolated-run-failures.md
?? docs/changelog/2026-12-08/20261208_071000-overseer-journal-volume-and-duplicate-wait-evidence.md
?? docs/changelog/2026-12-08/20261208_0715-rl-camera-seat-dribble-goal-smoothing-wall.md
?? docs/changelog/2026-12-08/20261208_071500-rpg-ideal-and-agent-handoffs.md
?? docs/changelog/2026-12-08/20261208_071800-overseer-failed-build-and-live-journal-update.md
?? docs/changelog/2026-12-08/20261208_073416-git-inspired-issue-intake-and-generation-1108-proof-follow-up.md
?? docs/changelog/2026-12-08/20261208_074025-generation-1108-containment-evidence-handoff.md
?? docs/changelog/2026-12-08/20261208_074823-live-rocket-league-journal-contributor-sample.md
?? docs/changelog/2026-12-08/20261208_075405-git-style-conflict-record-schema-audit.md
?? docs/changelog/2026-12-08/20261208_075743-repeat-stale-active-coordinator-records.md
?? docs/issues/build-friction/20261208-wait-over-budget-game-dll-build-at-game-build-issue-80753e6bcf74.md
?? docs/issues/build-friction/20261208-wait-over-budget-game-dll-build-at-game-build-issue-c28142be575d.md
?? docs/issues/build-friction/20261208-wait-over-budget-game-dll-build-at-game-build-issue-c2eac683a94b.md
?? docs/measurements/20261208_0602-rl-freeplay-client-journal-size.json
?? docs/measurements/20261208_0602-rl-freeplay-server-journal-size.json
?? docs/measurements/20261208_0619-rl-freeplay-client-active-segment.json
?? docs/measurements/20261208_0619-rl-freeplay-server-active-segment.json
```

## Captured diff stat

```text
config/analytics.json                              |   2 +-
 config/cameras/vehicle-camera.json                 |   8 +
 config/debuglogger.json                            |   4 +-
 config/input/gamepad.json                          |   2 +
 config/vehicle-profiles/rl_soccar.json             |   2 +
 config/vehicle-profiles/rl_soccar_freeplay.json    |   3 +-
 devscripts/blender-ai                              |   0
 devscripts/build-report.py                         | 305 ++++++++++++++++++-
 devscripts/dev_loop/game_build.py                  |  38 ++-
 devscripts/game_build_worker.py                    | 151 +++++++---
 devscripts/quality/test_agent_coord.py             |  30 +-
 devscripts/quality/test_game_build_time_report.py  | 105 +++++++
 devscripts/rl-events.py                            |   4 +
 devscripts/scenarios/rocket_ball_handoff_v1.json   |   6 +
 devscripts/scenarios/rocket_camera_rate_v1.json    | 107 ++++++-
 .../scenarios/suites/rl_gold_baseline_v1.json      |  32 +-
 .../2026-12-07-rl-p0-p6-implementation-handoff.md  |  60 ++++
 docs/issues/README.md                              |  27 +-
 ...asses-through-and-is-not--issue-04079f42c6f9.md |  30 ++
 ...e-dll-build-at-game-build-issue-c845e5ba04db.md |   6 +
 ...talls-isolated-test-runs--issue-13e207f5b05a.md |  12 +
 ...onsters-worlds-economy-ch-issue-f671d8d149fd.md |  42 +++
 ...nd-implementation-backlog-issue-76c1a6c2ff82.md | 324 +++++++++++++++++++++
 ...end-to-end-implementation-issue-565902eed8a7.md |   6 +
 ...d-continuous-issue-progre-issue-91e3384b219b.md |  62 ++++
 ...nd-keep-log-retention-bou-issue-3f776ce60511.md |   6 +
 ...ping-section-leases-in-sh-issue-c55b45bd457f.md |  22 ++
 ...rk-time-and-phase-latency-issue-89c11130189a.md |   6 +
 ...uild-stage-and-investigat-issue-136d4553ff92.md |  94 ++++++
 ...dates-for-findings-and-cr-issue-70cbf4d13c02.md |  18 ++
 ...oval-and-forum-style-issu-issue-a07a25102c92.md |  52 ++++
 ...-telemetry-event-size-bud-issue-879697346dab.md |  54 ++++
 docs/specs/README.md                               |  17 ++
 docs/specs/animations/animation-editor.md          |  27 +-
 docs/specs/creator-tools/weapon-authoring.md       |  18 +-
 docs/specs/creators/model-and-texture-editor.md    |  70 ++---
 docs/specs/creators/monster-authoring.md           |  45 ++-
 docs/specs/creators/npc-dialogue-and-shop.md       |   5 +
 docs/specs/data-saving/rpg-world-profile-sync.md   |  33 ++-
 docs/specs/dev-loop/agent-self-improvement.md      |  54 ++++
 docs/specs/dev-loop/build-time-observability.md    |  60 ++++
 docs/specs/gamemodes/rpg-vertical-plan.md          |  40 +--
 docs/specs/gamemodes/rpg.md                        |  94 +++++-
 docs/specs/mods/luau-scripting.md                  |  82 +++---
 docs/specs/vehicles/rl-freeplay-1to1.md            |  86 +++++-
 shaders/basic.frag                                 |  17 ++
 src/engine/engine-tick-camera.cpp                  | 162 +++++++++--
 src/engine/engine-tick-render.cpp                  |   4 +
 src/input/gamepad-input.h                          |   3 +
 src/network/multiplayer-physical-entities.cpp      |   8 +
 src/network/server-packet-chat.cpp                 |  88 ++++++
 src/network/vehicle-networking.cpp                 |  33 ++-
 src/physics/physical-entity.cpp                    | 137 ++++++++-
 src/physics/physical-entity.h                      |  11 +
 src/vehicles/vehicle-commands.cpp                  |  28 ++
 src/vehicles/vehicle-profile.cpp                   |   8 +
 src/vehicles/vehicle-profile.h                     |  12 +
 src/vehicles/vehicle-system.cpp                    | 123 +++++++-
 src/vehicles/vehicle-system.h                      |  15 +
 src/world/world-gltf-loader.cpp                    |  23 ++
 60 files changed, 2618 insertions(+), 305 deletions(-)
```

## Captured changed paths

```text
M	config/analytics.json
M	config/cameras/vehicle-camera.json
M	config/debuglogger.json
M	config/input/gamepad.json
M	config/vehicle-profiles/rl_soccar.json
M	config/vehicle-profiles/rl_soccar_freeplay.json
M	devscripts/blender-ai
M	devscripts/build-report.py
M	devscripts/dev_loop/game_build.py
M	devscripts/game_build_worker.py
M	devscripts/quality/test_agent_coord.py
M	devscripts/quality/test_game_build_time_report.py
M	devscripts/rl-events.py
M	devscripts/scenarios/rocket_ball_handoff_v1.json
M	devscripts/scenarios/rocket_camera_rate_v1.json
M	devscripts/scenarios/suites/rl_gold_baseline_v1.json
M	docs/handoffs/2026-12-07-rl-p0-p6-implementation-handoff.md
M	docs/issues/README.md
M	docs/issues/bug/20261120-visible-melee-contact-passes-through-and-is-not--issue-04079f42c6f9.md
M	docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-c845e5ba04db.md
M	docs/issues/build-friction/20261206-journal-quota-startup-stalls-isolated-test-runs--issue-13e207f5b05a.md
M	docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md
M	docs/issues/capability/20261207-rocket-league-end-to-end-implementation-backlog-issue-76c1a6c2ff82.md
M	docs/issues/feature/20261120-creator-workflow-end-to-end-implementation-issue-565902eed8a7.md
M	docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md
M	docs/issues/improvement/20261120-measure-storage-usage-and-keep-log-retention-bou-issue-3f776ce60511.md
M	docs/issues/improvement/20261120-permit-safe-non-overlapping-section-leases-in-sh-issue-c55b45bd457f.md
M	docs/issues/improvement/20261120-track-agent-work-time-and-phase-latency-issue-89c11130189a.md
M	docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md
M	docs/issues/improvement/20261121-require-shared-issue-updates-for-findings-and-cr-issue-70cbf4d13c02.md
M	docs/issues/improvement/20261127-event-driven-build-approval-and-forum-style-issu-issue-a07a25102c92.md
M	docs/issues/improvement/20261206-compact-npc-observation-telemetry-event-size-bud-issue-879697346dab.md
M	docs/specs/README.md
M	docs/specs/animations/animation-editor.md
M	docs/specs/creator-tools/weapon-authoring.md
M	docs/specs/creators/model-and-texture-editor.md
M	docs/specs/creators/monster-authoring.md
M	docs/specs/creators/npc-dialogue-and-shop.md
M	docs/specs/data-saving/rpg-world-profile-sync.md
M	docs/specs/dev-loop/agent-self-improvement.md
M	docs/specs/dev-loop/build-time-observability.md
M	docs/specs/gamemodes/rpg-vertical-plan.md
M	docs/specs/gamemodes/rpg.md
M	docs/specs/mods/luau-scripting.md
M	docs/specs/vehicles/rl-freeplay-1to1.md
M	shaders/basic.frag
M	src/engine/engine-tick-camera.cpp
M	src/engine/engine-tick-render.cpp
M	src/input/gamepad-input.h
M	src/network/multiplayer-physical-entities.cpp
M	src/network/server-packet-chat.cpp
M	src/network/vehicle-networking.cpp
M	src/physics/physical-entity.cpp
M	src/physics/physical-entity.h
M	src/vehicles/vehicle-commands.cpp
M	src/vehicles/vehicle-profile.cpp
M	src/vehicles/vehicle-profile.h
M	src/vehicles/vehicle-system.cpp
M	src/vehicles/vehicle-system.h
M	src/world/world-gltf-loader.cpp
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
    "code_hash": "ccffc93f0a251899584d64b0d8a2a1057f3717f3b46597b7222704d5f1b42609",
    "dll": "build\\game\\generation-1108\\game-g1108.dll",
    "generation": 1108,
    "revision": "c67cf6f2383fc8f1cf1551bd5dd07a4a404036776a464c9d3ae0a909b7977b16",
    "status": "ok"
  },
  "game_ready": {
    "dll": "build\\game\\generation-1108\\game-g1108.dll",
    "generation": 1108,
    "published_utc": "2026-12-08T07:30:06.525Z",
    "revision": "c67cf6f2383fc8f1cf1551bd5dd07a4a404036776a464c9d3ae0a909b7977b16",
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
