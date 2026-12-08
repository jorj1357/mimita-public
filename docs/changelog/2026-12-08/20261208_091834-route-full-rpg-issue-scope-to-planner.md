// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Route full RPG issue scope to planner

# Task

- Task ID: session-636937dbd35d
- Session ID: session-636937dbd35d
- Owner: agent-mimita-overseer
- Focus: issue-f671d8d149fd
- Summary: Linked the exact new user context to the existing RPG issue and sent the active planner the full-scope request; no specs, source, build, or runtime were changed.
- Status: context routed; planner progress and runtime proof remain pending
- Date, time, timezone: 2026-12-08T09:18:33+00:00
- Branch: codex/creative-studio
- Base commit: b10ab757e193525c8c6cd9db005939e8d58847dc
- Final commit: b10ab757e193525c8c6cd9db005939e8d58847dc

# Pre-existing changes

- The checkout already contained unrelated dirty source/config and documentation paths, as reported by the validator's pre-existing-path scan. This session did not edit those paths. The RPG issue discussion and this changelog are the only repository files changed by this session.
- No source/config changes were made in this session.

# Requested behavior

# Decision record (required for every source or config change)

Repeat this block once per change. A source or config change with no rejected
alternative or no falsifiable check is incomplete.

## Change: Link the exact RPG-first request to its existing issue and planner
- Problem and observed evidence (run/issue link): Context `ctx-4d154a8cddb5` has no prior issue link and ends with the user request `can u do the rpg mode issue total`; board shows `rpg-plan` started on issue `issue-f671d8d149fd` shortly after the context was created.
- Options considered:
  1. Create a new RPG issue or leave the context unlinked - rejected because the context explicitly references the existing RPG issue/task graph and would split or hide the exact wording.
  2. Link the context as primary and notify the active planner - chosen to preserve the quote once and route it to the current owner.
- Why this option: The existing issue already contains the 12-task graph; the user request is to do the total RPG issue, not create a parallel plan.
- Falsifiable check (event or metric that proves it worked): The context remains linked to issue `issue-f671d8d149fd`, and planner activity/issue tasks reflect the requested end-to-end scope; no task is called complete without its required runtime proof.
- Rollback: If routing is wrong, move the context with a reason and notify affected owners; never rewrite or delete the original quote.

# Specification alignment

- Current specification paths:
- Exact requirements:
- Why the change follows the specification:
- Conflicts or decisions:

# Exact implementation changes

## File: `docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md`

- Lines/functions/headings: appended at line 760.
- Old content or behavior: no planner-routing note at this position.
- New content or behavior: carries the linked context ID, exact user request, existing 12-task graph and first unblocked task, and a reminder to separate runtime proof from spec/lint completion.
- Reason: make the human's end-to-end request visible to the active planner and future agents.
- Why unrelated behavior is preserved: no spec, source, config, build, or runtime changes were made.

# Changed files and reverse steps

The pre-existing dirty paths summarized later in this generated record were not touched by this session.

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md` | No routing note at appended position | One planner-routing note at line 760 | Surface the exact scope and proof boundary | Append a correction if needed; retain history |
| `docs/changelog/2026-12-08/20261208_091834-route-full-rpg-issue-scope-to-planner.md` | Did not exist | This session's changelog | Record scope and evidence | Remove only this changelog if the session record is intentionally withdrawn |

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
- Focus: issue-f671d8d149fd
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
- Journal path: C:\mimita-v9\logs\2026-12-08\20261208_075749\client-01\events.jsonl
- Session ID: session-636937dbd35d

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
 M docs/issues/bug/20261204-host-owned-agent-command-queue-dispatches-not-be-issue-f8446e81cf00.md
 M docs/issues/bug/20261206-payload-npcs-seek-the-cart-position-as-home-figh-issue-676d43d88c5a.md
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
 M docs/specs/creator-tools/video-editor.md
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
?? docs/changelog/2026-12-08/20261208_080436-git-issue-tracking-comparison-and-focused-workflow-proposal.md
?? docs/changelog/2026-12-08/20261208_081112-live-rocket-league-journal-size-evidence-and-event-budget-cross-check.md
?? docs/changelog/2026-12-08/20261208_081432-intermittent-coordinator-board-lock-recurrence.md
?? docs/changelog/2026-12-08/20261208_081911-live-journal-growth-and-coordinator-lock-follow-up.md
?? docs/changelog/2026-12-08/20261208_082226-live-event-journal-growth-and-intermittent-board-locks.md
?? docs/changelog/2026-12-08/20261208_083117-vehicle-telemetry-rate-mismatch-trace-and-board-lock-recurrence.md
?? docs/changelog/2026-12-08/20261208_083352-live-journal-volume-continuation-and-coordinator-read-recovery.md
?? docs/changelog/2026-12-08/20261208_084028-repeat-signal-and-git-inspired-issue-pilot.md
?? docs/changelog/2026-12-08/20261208_084657-rl-free-play-journal-growth-sample.md
?? docs/changelog/2026-12-08/20261208_085319-capture-missing-07-26-build-resource-gap.md
?? docs/changelog/2026-12-08/20261208_085744-rl-free-play-journal-growth-follow-up.md
?? docs/changelog/2026-12-08/20261208_090019-rl-active-journal-size-continuation.md
?? docs/changelog/2026-12-08/20261208_090935-terminal-build-blocker-and-stale-activity-audit.md
?? docs/changelog/2026-12-08/20261208_091432-09-13-live-journal-growth-sample.md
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
 docs/issues/README.md                              |  33 ++-
 ...asses-through-and-is-not--issue-04079f42c6f9.md |  48 +++
 ...d-queue-dispatches-not-be-issue-f8446e81cf00.md |  14 +
 ...art-position-as-home-figh-issue-676d43d88c5a.md |  96 ++++++
 ...e-dll-build-at-game-build-issue-c845e5ba04db.md |   6 +
 ...talls-isolated-test-runs--issue-13e207f5b05a.md |  12 +
 ...onsters-worlds-economy-ch-issue-f671d8d149fd.md |  52 ++++
 ...nd-implementation-backlog-issue-76c1a6c2ff82.md | 324 +++++++++++++++++++++
 ...end-to-end-implementation-issue-565902eed8a7.md |   6 +
 ...d-continuous-issue-progre-issue-91e3384b219b.md | 118 ++++++++
 ...nd-keep-log-retention-bou-issue-3f776ce60511.md |   6 +
 ...ping-section-leases-in-sh-issue-c55b45bd457f.md |  22 ++
 ...rk-time-and-phase-latency-issue-89c11130189a.md |   6 +
 ...uild-stage-and-investigat-issue-136d4553ff92.md | 118 ++++++++
 ...dates-for-findings-and-cr-issue-70cbf4d13c02.md |  18 ++
 ...oval-and-forum-style-issu-issue-a07a25102c92.md |  79 +++++
 ...-telemetry-event-size-bud-issue-879697346dab.md | 214 ++++++++++++++
 docs/specs/README.md                               |  17 ++
 docs/specs/animations/animation-editor.md          |  27 +-
 docs/specs/creator-tools/video-editor.md           | 227 +++++++++++----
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
 63 files changed, 3203 insertions(+), 358 deletions(-)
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
M	docs/issues/bug/20261204-host-owned-agent-command-queue-dispatches-not-be-issue-f8446e81cf00.md
M	docs/issues/bug/20261206-payload-npcs-seek-the-cart-position-as-home-figh-issue-676d43d88c5a.md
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
M	docs/specs/creator-tools/video-editor.md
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
