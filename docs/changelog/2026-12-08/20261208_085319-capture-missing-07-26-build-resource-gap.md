// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Capture missing 07:26 build resource gap

# Task

- Task ID: session-521039408dc1
- Session ID: session-521039408dc1
- Owner: agent-mimita-overseer
- Focus: issue-136d4553ff92; issue-879697346dab
- Summary: Appended the unique 07:26 build-resource gap to the DLL lifecycle issue, sent it to the issue owner, and recorded another same-run journal-size sample; 07:08 and 07:29 build gaps were already recorded, avoiding duplicate entries.
- Status: evidence recorded; owner follow-up unowned
- Date, time, timezone: 2026-12-08T08:53:18+00:00
- Branch: codex/creative-studio
- Base commit: b10ab757e193525c8c6cd9db005939e8d58847dc
- Final commit: b10ab757e193525c8c6cd9db005939e8d58847dc

# Pre-existing changes

- The checkout already contained unrelated dirty source/config and documentation paths, as reported by the validator's pre-existing-path scan. This session did not edit those paths. The issue discussion and this changelog are the only repository files changed in this session.
- No source/config changes were made in this session.

# Requested behavior

# Decision record (required for every source or config change)

Repeat this block once per change. A source or config change with no rejected
alternative or no falsifiable check is incomplete.

## Change: Append one missing build-resource gap and a fresh journal-volume sample to their existing issues
- Problem and observed evidence (run/issue link): Brain check exposed three completed attempts with incomplete resource sampling. Search confirmed 07:08 and 07:29 gaps were already recorded in `issue-136d4553ff92`; the unique 07:26 key was absent. The active run `20261208_075749` grew to 1,221,860,058 bytes across client/server journals around 08:48:46Z.
- Options considered:
  1. Re-append all three gaps - rejected because two are already recorded and duplicate evidence would clutter the issue.
  2. Append only the missing 07:26 gap and current journal sample to their existing issues - chosen to preserve gap-key uniqueness and route the evidence.
- Why this option: It records missing context without making a resource-causality claim or duplicating other agents' work; the journal sample explicitly remains NPC-disabled and is not the 24-NPC proof.
- Falsifiable check (event or metric that proves it worked): The exact gap key appears once; a future attempt includes the missing resource fields or explains why unavailable; any journal reduction is measured against retained proof coverage on a pinned run.
- Rollback: No runtime behavior changed; append a correction if any measured field was transcribed incorrectly and retain this entry.

# Specification alignment

- Current specification paths:
- Exact requirements:
- Why the change follows the specification:
- Conflicts or decisions:

# Exact implementation changes

## File: `docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md`

- Lines/functions/headings: appended under `RESOURCE GAP FOLLOW-UP` near line 9132.
- Old content or behavior: no entry for gap key `build-resource-sampling:game-dll-20261208T072607421735Z-096954`.
- New content or behavior: records request/build ID, generation, success status, timing, resource sample and missing fields, postmortem artifact path, lack of runtime proof, and the next measurement check.
- Reason: satisfy the coordinator's once-per-gap evidence handoff and route sampler follow-up.
- Why unrelated behavior is preserved: only the existing issue discussion and owner notification were changed; source, config, build, and runtime were untouched.

## File: `docs/issues/improvement/20261206-compact-npc-observation-telemetry-event-size-bud-issue-879697346dab.md`

- Lines/functions/headings: `LIVE RUN SIZE UPDATE` at line 906.
- Old content or behavior: no entry for the 08:48:46Z size sample.
- New content or behavior: records exact client/server byte counts, same-run identity, approximate growth compared with the 08:45 journal-status sample, and the NPC-disabled limitation.
- Reason: capture continued live journal growth without implying that this run proves the NPC acceptance scenario.
- Why unrelated behavior is preserved: the entry is observational only; no process was controlled and no source/config/build/runtime change was made.

# Changed files and reverse steps

The pre-existing dirty paths summarized later in this generated record were not touched by this session.

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md` | No entry for gap key 072607421735Z-096954 | One evidence entry and owner message | Record the only unrecorded gap without duplicating 07:08/07:29 | Append a correction if needed; retain history |
| `docs/issues/improvement/20261206-compact-npc-observation-telemetry-event-size-bud-issue-879697346dab.md` | No entry for 08:48:46Z sample | One append-only volume update | Record continued active journal growth | Append a correction if needed; retain history |
| `docs/changelog/2026-12-08/20261208_085319-capture-missing-07-26-build-resource-gap.md` | Did not exist | This session's changelog | Record scope and evidence | Remove only this changelog if the session record is intentionally withdrawn |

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
- Focus: issue-136d4553ff92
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
- Session ID: session-521039408dc1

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
?? docs/changelog/2026-12-08/20261208_080436-git-issue-tracking-comparison-and-focused-workflow-proposal.md
?? docs/changelog/2026-12-08/20261208_081112-live-rocket-league-journal-size-evidence-and-event-budget-cross-check.md
?? docs/changelog/2026-12-08/20261208_081432-intermittent-coordinator-board-lock-recurrence.md
?? docs/changelog/2026-12-08/20261208_081911-live-journal-growth-and-coordinator-lock-follow-up.md
?? docs/changelog/2026-12-08/20261208_082226-live-event-journal-growth-and-intermittent-board-locks.md
?? docs/changelog/2026-12-08/20261208_083117-vehicle-telemetry-rate-mismatch-trace-and-board-lock-recurrence.md
?? docs/changelog/2026-12-08/20261208_083352-live-journal-volume-continuation-and-coordinator-read-recovery.md
?? docs/changelog/2026-12-08/20261208_084028-repeat-signal-and-git-inspired-issue-pilot.md
?? docs/changelog/2026-12-08/20261208_084657-rl-free-play-journal-growth-sample.md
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
 docs/issues/README.md                              |  29 +-
 ...asses-through-and-is-not--issue-04079f42c6f9.md |  42 +++
 ...e-dll-build-at-game-build-issue-c845e5ba04db.md |   6 +
 ...talls-isolated-test-runs--issue-13e207f5b05a.md |  12 +
 ...onsters-worlds-economy-ch-issue-f671d8d149fd.md |  42 +++
 ...nd-implementation-backlog-issue-76c1a6c2ff82.md | 324 +++++++++++++++++++++
 ...end-to-end-implementation-issue-565902eed8a7.md |   6 +
 ...d-continuous-issue-progre-issue-91e3384b219b.md | 102 +++++++
 ...nd-keep-log-retention-bou-issue-3f776ce60511.md |   6 +
 ...ping-section-leases-in-sh-issue-c55b45bd457f.md |  22 ++
 ...rk-time-and-phase-latency-issue-89c11130189a.md |   6 +
 ...uild-stage-and-investigat-issue-136d4553ff92.md | 118 ++++++++
 ...dates-for-findings-and-cr-issue-70cbf4d13c02.md |  18 ++
 ...oval-and-forum-style-issu-issue-a07a25102c92.md |  79 +++++
 ...-telemetry-event-size-bud-issue-879697346dab.md | 158 ++++++++++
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
 60 files changed, 2826 insertions(+), 306 deletions(-)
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
