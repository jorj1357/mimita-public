// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# RPG launch to editor path

# Task

- Task ID: session-92c78bd88203
- Session ID: session-92c78bd88203
- Owner: Codex
- Focus: Dev-loop launch preset and Map Editor binding for RPG grasslands
- Summary: Traced dev-loop launch-mode selection, the existing RPG Goblin profile, and Map Editor project/save behavior. Identified the current two-step launch path and the missing isolated RPG grasslands map plus launch profile that opens mapeditor after gameplay. Appended the concrete workflow and acceptance to the existing RPG issue. No source/config behavior or runtime processes were changed.
- Status: PASS_WITH_HUMAN_REVIEW
- Date, time, timezone: 2026-12-07T08:51:19+00:00
- Branch: codex/creative-studio
- Base commit: fa2a9e59cb0530a8bb799f1d900e81e32b531f3c
- Final commit: fa2a9e59cb0530a8bb799f1d900e81e32b531f3c

# Pre-existing changes

- The checkout had unrelated dirty animation, vehicle, dev-loop, and issue files before this audit. No source/config file was changed by this session, and the shared dev-loop status reported no running process.
- This session appended a proposal and a plain-text correction to the existing RPG issue and created this changelog only.

# Requested behavior

Make the dev-loop launch directly into the RPG world and open Map Editor on that
same isolated world so edits cannot affect another mode's map. User context:
`ctx-e3b19a4afefc`; tracker: `issue-f671d8d149fd`.

# Decision record

## Change: Document the launch-to-editor path; no gameplay implementation in this response
- Problem and observed evidence: the dev-loop already has a launch-mode picker and Launch latest action; mode 77 starts the RPG Goblin test on shared map `atdm`. Map Editor already binds to the active server map. There is no dedicated RPG grasslands map or editor launch preset.
- Options considered:
  1. Point the RPG launch at `atdm` and auto-open Map Editor - rejected because editing would change a map shared by other modes.
  2. Create an isolated RPG grasslands map/project and add a launch profile that starts the mode and runs `mapeditor 1` after gameplay loads - chosen because it reuses the existing launch and editor owners while keeping authored RPG data separate.
- Why this option: `--startup-command` already runs a client command after gameplay loads, and Map Editor saves the active authored map. The remaining work is explicit map/project identity and one launch profile.
- Falsifiable check: one future dashboard launch must report `rpg_goblin` plus `rpg_grasslands`; Map Editor status and save/reopen must show that same map/project id, while `atdm` remains unchanged.
- Rollback: remove the new launch profile/map allowlist entry and RPG project files; no such code/config changes were made in this session.

# Specification alignment

- Current specification paths: `docs/specs/dev-loop/dashboard.md`, `docs/specs/dev-loop/launch-feedback.md`, `docs/specs/entity-editor/entity-editor.md`, `docs/specs/world-projects/world-projects.md`, and `docs/specs/gamemodes/rpg.md`.
- Exact requirements: launch the selected mode/map pair through the dev-loop; bind Map Editor to the active world; save the RPG-authored map without changing unrelated maps.
- Why the change follows the specification: this plan reuses the existing launch-mode contract, editor map registry, and world-project owner.
- Conflicts or decisions: no behavior decision changed. Current mode 77 targets `atdm`; a dedicated grasslands project and launch mapping remain unimplemented.

# Exact implementation changes

No source/config behavior change. One dated suggestion and its canonical-id
correction were appended to the existing RPG tracker with the current launch
profile, editor commands, and acceptance path. The dev-loop runtime was not
started or changed.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `config/analytics.json` |  |  |  | git checkout -- config/analytics.json |
| `config/audio/music-settings.json` |  |  |  | git checkout -- config/audio/music-settings.json |
| `config/player-procedural.json` |  |  |  | git checkout -- config/player-procedural.json |
| `config/video-settings.json` |  |  |  | git checkout -- config/video-settings.json |
| `devscripts/blender-ai` |  |  |  | git checkout -- devscripts/blender-ai |
| `devscripts/dev-loop.py` |  |  |  | git checkout -- devscripts/dev-loop.py |
| `devscripts/scenarios/rocket_settle_fuzz_v1.json` |  |  |  | git checkout -- devscripts/scenarios/rocket_settle_fuzz_v1.json |
| `docs/changelog/2026-12-06/20261206_2155-runtime-verification-seeded-settling.md` |  |  |  | git checkout -- docs/changelog/2026-12-06/20261206_2155-runtime-verification-seeded-settling.md |
| `docs/issues/README.md` |  |  |  | git checkout -- docs/issues/README.md |
| `docs/issues/bug/20261120-fun-counter-strike-npc-objective-behavior-regres-issue-be1adb51b6ac.md` |  |  |  | git checkout -- docs/issues/bug/20261120-fun-counter-strike-npc-objective-behavior-regres-issue-be1adb51b6ac.md |
| `docs/issues/bug/20261120-melee-damage-arcade-collision-and-mace-active-po-issue-503f3e410c01.md` |  |  |  | git checkout -- docs/issues/bug/20261120-melee-damage-arcade-collision-and-mace-active-po-issue-503f3e410c01.md |
| `docs/issues/bug/20261121-dev-loop-daemon-is-alive-but-its-control-endpoin-issue-80dfb9ab9c5c.md` |  |  |  | git checkout -- docs/issues/bug/20261121-dev-loop-daemon-is-alive-but-its-control-endpoin-issue-80dfb9ab9c5c.md |
| `docs/issues/bug/20261121-fun-counter-strike-npc-aim-and-time-to-kill-shou-issue-0a2a3fc00768.md` |  |  |  | git checkout -- docs/issues/bug/20261121-fun-counter-strike-npc-aim-and-time-to-kill-shou-issue-0a2a3fc00768.md |
| `docs/issues/bug/20261121-payload-cart-is-not-collidable-in-arcade-mode-issue-87d8c9c7ffb1.md` |  |  |  | git checkout -- docs/issues/bug/20261121-payload-cart-is-not-collidable-in-arcade-mode-issue-87d8c9c7ffb1.md |
| `docs/issues/bug/20261121-rocket-launcher-explosion-marks-float-away-from--issue-8e48cd0bc786.md` |  |  |  | git checkout -- docs/issues/bug/20261121-rocket-launcher-explosion-marks-float-away-from--issue-8e48cd0bc786.md |
| `docs/issues/bug/20261130-animation-pose-jitters-between-client-and-server-issue-1510df0047db.md` |  |  |  | git checkout -- docs/issues/bug/20261130-animation-pose-jitters-between-client-and-server-issue-1510df0047db.md |
| `docs/issues/bug/20261205-walking-pose-stability-planted-idle-legs-and-phy-issue-7c963343e9bf.md` |  |  |  | git checkout -- docs/issues/bug/20261205-walking-pose-stability-planted-idle-legs-and-phy-issue-7c963343e9bf.md |
| `docs/issues/bug/20261206-payload-npcs-seek-the-cart-position-as-home-figh-issue-676d43d88c5a.md` |  |  |  | git checkout -- docs/issues/bug/20261206-payload-npcs-seek-the-cart-position-as-home-figh-issue-676d43d88c5a.md |
| `docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-9c77739954f9.md` |  |  |  | git checkout -- docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-9c77739954f9.md |
| `docs/issues/capability/20261124-automatically-show-host-resource-use-and-reasons-issue-b9edd402e658.md` |  |  |  | git checkout -- docs/issues/capability/20261124-automatically-show-host-resource-use-and-reasons-issue-b9edd402e658.md |
| `docs/issues/capability/20261127-monster-and-big-avatar-limb-collision-capsules-a-issue-8d6db25817ec.md` |  |  |  | git checkout -- docs/issues/capability/20261127-monster-and-big-avatar-limb-collision-capsules-a-issue-8d6db25817ec.md |
| `docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md` |  |  |  | git checkout -- docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md |
| `docs/issues/capability/20261204-monster-animation-export-and-practical-triangle--issue-080f9d15a74f.md` |  |  |  | git checkout -- docs/issues/capability/20261204-monster-animation-export-and-practical-triangle--issue-080f9d15a74f.md |
| `docs/issues/capability/20261204-rl-freeplay-car-ball-1-1-physics-contract-rocket-issue-9a83c12db29a.md` |  |  |  | git checkout -- docs/issues/capability/20261204-rl-freeplay-car-ball-1-1-physics-contract-rocket-issue-9a83c12db29a.md |
| `docs/issues/capability/20261204-rocket-league-mode-freeze-current-good-behavior--issue-52c98d955e08.md` |  |  |  | git checkout -- docs/issues/capability/20261204-rocket-league-mode-freeze-current-good-behavior--issue-52c98d955e08.md |
| `docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md` |  |  |  | git checkout -- docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md |
| `docs/issues/improvement/20261120-measure-storage-usage-and-keep-log-retention-bou-issue-3f776ce60511.md` |  |  |  | git checkout -- docs/issues/improvement/20261120-measure-storage-usage-and-keep-log-retention-bou-issue-3f776ce60511.md |
| `docs/issues/improvement/20261120-runtime-registry-and-build-to-proof-links-issue-b396205aaecf.md` |  |  |  | git checkout -- docs/issues/improvement/20261120-runtime-registry-and-build-to-proof-links-issue-b396205aaecf.md |
| `docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md` |  |  |  | git checkout -- docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md |
| `docs/issues/improvement/20261121-track-proven-behavior-with-version-specific-regr-issue-37a27bfdc575.md` |  |  |  | git checkout -- docs/issues/improvement/20261121-track-proven-behavior-with-version-specific-regr-issue-37a27bfdc575.md |
| `docs/issues/improvement/20261124-dev-loop-launch-reliability-needs-loud-diagnosab-issue-a5ca672b6628.md` |  |  |  | git checkout -- docs/issues/improvement/20261124-dev-loop-launch-reliability-needs-loud-diagnosab-issue-a5ca672b6628.md |
| `docs/issues/improvement/20261124-require-runtime-event-proof-for-every-gameplay-c-issue-dad84e4e7c50.md` |  |  |  | git checkout -- docs/issues/improvement/20261124-require-runtime-event-proof-for-every-gameplay-c-issue-dad84e4e7c50.md |
| `docs/issues/improvement/20261206-compact-npc-observation-telemetry-event-size-bud-issue-879697346dab.md` |  |  |  | git checkout -- docs/issues/improvement/20261206-compact-npc-observation-telemetry-event-size-bud-issue-879697346dab.md |
| `docs/issues/improvement/20261206-user-configurable-dev-loop-dashboard-and-issue-f-issue-f34aecfb16ba.md` |  |  |  | git checkout -- docs/issues/improvement/20261206-user-configurable-dev-loop-dashboard-and-issue-f-issue-f34aecfb16ba.md |
| `docs/specs/animations/blender-animation-authoring.md` |  |  |  | git checkout -- docs/specs/animations/blender-animation-authoring.md |
| `docs/specs/dev-loop/dev-loop.md` |  |  |  | git checkout -- docs/specs/dev-loop/dev-loop.md |
| `docs/specs/input/input-router.md` |  |  |  | git checkout -- docs/specs/input/input-router.md |
| `docs/specs/vehicles/rl-freeplay-1to1.md` |  |  |  | git checkout -- docs/specs/vehicles/rl-freeplay-1to1.md |
| `src/game/game-input-module.cpp` |  |  |  | git checkout -- src/game/game-input-module.cpp |
| `src/network/vehicle-networking.cpp` |  |  |  | git checkout -- src/network/vehicle-networking.cpp |
| `src/vehicles/vehicle-system.cpp` |  |  |  | git checkout -- src/vehicles/vehicle-system.cpp |
| `src/vehicles/vehicle-test-driver.cpp` |  |  |  | git checkout -- src/vehicles/vehicle-test-driver.cpp |
| `tools/mimita_animation_batch.py` |  |  |  | git checkout -- tools/mimita_animation_batch.py |
| `config/animations/imports/mimita_sizing_9.json` |  |  |  | Remove-Item -LiteralPath 'config/animations/imports/mimita_sizing_9.json' |
| `config/animations/library/imported/mimita_sizing_9/` |  |  |  | Remove-Item -LiteralPath 'config/animations/library/imported/mimita_sizing_9/' |
| `devscripts/quality/test_rl_regression_suite.py` |  |  |  | Remove-Item -LiteralPath 'devscripts/quality/test_rl_regression_suite.py' |
| `devscripts/rl-regression.py` |  |  |  | Remove-Item -LiteralPath 'devscripts/rl-regression.py' |
| `devscripts/scenarios/baselines/` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/baselines/' |
| `devscripts/scenarios/suites/` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/suites/' |
| `docs/changelog/2026-12-06/20261206_232833-overseer-context-intake-and-rocket-league-baseline-review.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-06/20261206_232833-overseer-context-intake-and-rocket-league-baseline-review.md' |
| `docs/changelog/2026-12-06/20261206_2342-overseer-explainer-rl-regression-suite-review.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-06/20261206_2342-overseer-explainer-rl-regression-suite-review.md' |
| `docs/changelog/2026-12-06/20261206_234219-overseer-coordination-and-runtime-watch.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-06/20261206_234219-overseer-coordination-and-runtime-watch.md' |
| `docs/changelog/2026-12-06/20261206_2343-plan-infra-evidence-rl-today-review-and-regression-plan.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-06/20261206_2343-plan-infra-evidence-rl-today-review-and-regression-plan.md' |
| `docs/changelog/2026-12-06/20261206_2352-rl-regression-suite-and-gold-baseline.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-06/20261206_2352-rl-regression-suite-and-gold-baseline.md' |
| `docs/changelog/2026-12-06/20261206_235336-overseer-journal-and-coordination-evidence-update.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-06/20261206_235336-overseer-journal-and-coordination-evidence-update.md' |
| `docs/changelog/2026-12-06/20261206_235850-overseer-journal-growth-and-board-reliability-watch.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-06/20261206_235850-overseer-journal-growth-and-board-reliability-watch.md' |
| `docs/changelog/2026-12-07/` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-07/' |
| `docs/issues/bug/20261206-npc-look-target-changes-must-produce-smooth-expl-issue-5c727cbc8fda.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/bug/20261206-npc-look-target-changes-must-produce-smooth-expl-issue-5c727cbc8fda.md' |
| `docs/issues/bug/20261207-four-version-2-animation-clips-declare-durations-issue-9b114b7f26b4.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/bug/20261207-four-version-2-animation-clips-declare-durations-issue-9b114b7f26b4.md' |
| `docs/issues/bug/20261207-open-the-in-game-console-from-every-window-state-issue-433863e8495b.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/bug/20261207-open-the-in-game-console-from-every-window-state-issue-433863e8495b.md' |
| `docs/issues/improvement/20261206-curated-quick-play-mode-presets-with-clear-one-b-issue-c226a8a88ddd.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/improvement/20261206-curated-quick-play-mode-presets-with-clear-one-b-issue-c226a8a88ddd.md' |
| `docs/issues/improvement/20261206-in-game-searchable-command-guide-that-explains-a-issue-f5915f0672a7.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/improvement/20261206-in-game-searchable-command-guide-that-explains-a-issue-f5915f0672a7.md' |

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

- Owner: Codex
- Focus: Dev-loop launch preset and Map Editor binding for RPG grasslands
- Files to check:
- What another agent should not redo:
- Next exact step:

# Automatic evidence

- Branch/base/final: codex/creative-studio / fa2a9e59cb0530a8bb799f1d900e81e32b531f3c / fa2a9e59cb0530a8bb799f1d900e81e32b531f3c
- Git status: captured below
- Diff stat: captured below
- Build identity: {"dev_loop": {"build_authority": "dev-loop", "build_status": "published_stale", "latest_build_stale": true, "latest_successful_build": "2026-12-06T19:03:00.569282Z", "latest_successful_build_id": "2026-12-06T19:03:00.569282Z:932e6f5d13b5e7eb074e3fa18d83c02a8a72de1b80bf014ce6ef738165faed2f", "latest_successful_source_generation": 5}, "game_current": {"build_mode": "debug", "code_hash": "91e441a40e180d394fecedae16d37a24ccc5aaa4d1596b007795221709046ea8", "dll": "build\\game\\generation-1092\\game-g1092.dll", "generation": 1092, "revision": "6963dee4d827d72d72740440d9825a67018bb98477b4b253af7a5735d9a58cc0", "status": "ok"}, "game_ready": {"dll": "build\\game\\generation-1092\\game-g1092.dll", "generation": 1092, "published_utc": "2026-12-06T23:20:42.429Z", "revision": "6963dee4d827d72d72740440d9825a67018bb98477b4b253af7a5735d9a58cc0", "status": "ready"}, "progress": {"compiled": 20, "elapsed_s": 262.01, "phase": "build_complete", "result": "success", "skipped": 67, "updated_utc": "2026-12-06T19:02:57.551Z"}}
- Generation: 1092
- Artifact: build\game\generation-1092\game-g1092.dll
- Journal path: C:\mimita-v9\logs\2026-12-07\20261207_044002_01\client-02\events.jsonl
- Session ID: session-92c78bd88203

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
 M config/audio/music-settings.json
 M config/player-procedural.json
 M config/video-settings.json
 m devscripts/blender-ai
 M devscripts/dev-loop.py
 M devscripts/scenarios/rocket_settle_fuzz_v1.json
 M docs/changelog/2026-12-06/20261206_2155-runtime-verification-seeded-settling.md
 M docs/issues/README.md
 M docs/issues/bug/20261120-fun-counter-strike-npc-objective-behavior-regres-issue-be1adb51b6ac.md
 M docs/issues/bug/20261120-melee-damage-arcade-collision-and-mace-active-po-issue-503f3e410c01.md
 M docs/issues/bug/20261121-dev-loop-daemon-is-alive-but-its-control-endpoin-issue-80dfb9ab9c5c.md
 M docs/issues/bug/20261121-fun-counter-strike-npc-aim-and-time-to-kill-shou-issue-0a2a3fc00768.md
 M docs/issues/bug/20261121-payload-cart-is-not-collidable-in-arcade-mode-issue-87d8c9c7ffb1.md
 M docs/issues/bug/20261121-rocket-launcher-explosion-marks-float-away-from--issue-8e48cd0bc786.md
 M docs/issues/bug/20261130-animation-pose-jitters-between-client-and-server-issue-1510df0047db.md
 M docs/issues/bug/20261205-walking-pose-stability-planted-idle-legs-and-phy-issue-7c963343e9bf.md
 M docs/issues/bug/20261206-payload-npcs-seek-the-cart-position-as-home-figh-issue-676d43d88c5a.md
 M docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-9c77739954f9.md
 M docs/issues/capability/20261124-automatically-show-host-resource-use-and-reasons-issue-b9edd402e658.md
 M docs/issues/capability/20261127-monster-and-big-avatar-limb-collision-capsules-a-issue-8d6db25817ec.md
 M docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md
 M docs/issues/capability/20261204-monster-animation-export-and-practical-triangle--issue-080f9d15a74f.md
 M docs/issues/capability/20261204-rl-freeplay-car-ball-1-1-physics-contract-rocket-issue-9a83c12db29a.md
 M docs/issues/capability/20261204-rocket-league-mode-freeze-current-good-behavior--issue-52c98d955e08.md
 M docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md
 M docs/issues/improvement/20261120-measure-storage-usage-and-keep-log-retention-bou-issue-3f776ce60511.md
 M docs/issues/improvement/20261120-runtime-registry-and-build-to-proof-links-issue-b396205aaecf.md
 M docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md
 M docs/issues/improvement/20261121-track-proven-behavior-with-version-specific-regr-issue-37a27bfdc575.md
 M docs/issues/improvement/20261124-dev-loop-launch-reliability-needs-loud-diagnosab-issue-a5ca672b6628.md
 M docs/issues/improvement/20261124-require-runtime-event-proof-for-every-gameplay-c-issue-dad84e4e7c50.md
 M docs/issues/improvement/20261206-compact-npc-observation-telemetry-event-size-bud-issue-879697346dab.md
 M docs/issues/improvement/20261206-user-configurable-dev-loop-dashboard-and-issue-f-issue-f34aecfb16ba.md
 M docs/specs/animations/blender-animation-authoring.md
 M docs/specs/dev-loop/dev-loop.md
 M docs/specs/input/input-router.md
 M docs/specs/vehicles/rl-freeplay-1to1.md
 M src/game/game-input-module.cpp
 M src/network/vehicle-networking.cpp
 M src/vehicles/vehicle-system.cpp
 M src/vehicles/vehicle-test-driver.cpp
 M tools/mimita_animation_batch.py
?? config/animations/imports/mimita_sizing_9.json
?? config/animations/library/imported/mimita_sizing_9/
?? devscripts/quality/test_rl_regression_suite.py
?? devscripts/rl-regression.py
?? devscripts/scenarios/baselines/
?? devscripts/scenarios/suites/
?? docs/changelog/2026-12-06/20261206_232833-overseer-context-intake-and-rocket-league-baseline-review.md
?? docs/changelog/2026-12-06/20261206_2342-overseer-explainer-rl-regression-suite-review.md
?? docs/changelog/2026-12-06/20261206_234219-overseer-coordination-and-runtime-watch.md
?? docs/changelog/2026-12-06/20261206_2343-plan-infra-evidence-rl-today-review-and-regression-plan.md
?? docs/changelog/2026-12-06/20261206_2352-rl-regression-suite-and-gold-baseline.md
?? docs/changelog/2026-12-06/20261206_235336-overseer-journal-and-coordination-evidence-update.md
?? docs/changelog/2026-12-06/20261206_235850-overseer-journal-growth-and-board-reliability-watch.md
?? docs/changelog/2026-12-07/
?? docs/issues/bug/20261206-npc-look-target-changes-must-produce-smooth-expl-issue-5c727cbc8fda.md
?? docs/issues/bug/20261207-four-version-2-animation-clips-declare-durations-issue-9b114b7f26b4.md
?? docs/issues/bug/20261207-open-the-in-game-console-from-every-window-state-issue-433863e8495b.md
?? docs/issues/improvement/20261206-curated-quick-play-mode-presets-with-clear-one-b-issue-c226a8a88ddd.md
?? docs/issues/improvement/20261206-in-game-searchable-command-guide-that-explains-a-issue-f5915f0672a7.md
```

## Captured diff stat

```text
config/analytics.json                              |   4 +-
 config/audio/music-settings.json                   |   2 +-
 config/player-procedural.json                      |   8 +-
 config/video-settings.json                         |   2 +-
 devscripts/blender-ai                              |   0
 devscripts/dev-loop.py                             |  44 ++--
 devscripts/scenarios/rocket_settle_fuzz_v1.json    | 100 ++++-----
 ...06_2155-runtime-verification-seeded-settling.md |  18 ++
 docs/issues/README.md                              |  49 +++--
 ...objective-behavior-regres-issue-be1adb51b6ac.md |  12 ++
 ...lision-and-mace-active-po-issue-503f3e410c01.md |  65 ++++++
 ...e-but-its-control-endpoin-issue-80dfb9ab9c5c.md |   6 +
 ...aim-and-time-to-kill-shou-issue-0a2a3fc00768.md |  10 +
 ...collidable-in-arcade-mode-issue-87d8c9c7ffb1.md |  45 ++++
 ...on-marks-float-away-from--issue-8e48cd0bc786.md |  52 +++++
 ...between-client-and-server-issue-1510df0047db.md |  39 ++++
 ...planted-idle-legs-and-phy-issue-7c963343e9bf.md |  26 +++
 ...art-position-as-home-figh-issue-676d43d88c5a.md |  60 ++++++
 ...e-dll-build-at-game-build-issue-9c77739954f9.md |  38 ++++
 ...-resource-use-and-reasons-issue-b9edd402e658.md |  16 ++
 ...limb-collision-capsules-a-issue-8d6db25817ec.md |  12 ++
 ...onsters-worlds-economy-ch-issue-f671d8d149fd.md |  40 ++++
 ...t-and-practical-triangle--issue-080f9d15a74f.md |  18 ++
 ...1-physics-contract-rocket-issue-9a83c12db29a.md |  38 ++++
 ...ze-current-good-behavior--issue-52c98d955e08.md | 227 +++++++++++++++++++++
 ...d-continuous-issue-progre-issue-91e3384b219b.md |  24 +++
 ...nd-keep-log-retention-bou-issue-3f776ce60511.md |  30 +++
 ...-and-build-to-proof-links-issue-b396205aaecf.md |  12 ++
 ...uild-stage-and-investigat-issue-136d4553ff92.md |  18 ++
 ...ith-version-specific-regr-issue-37a27bfdc575.md |   6 +
 ...lity-needs-loud-diagnosab-issue-a5ca672b6628.md |  20 ++
 ...roof-for-every-gameplay-c-issue-dad84e4e7c50.md |  60 +++++-
 ...-telemetry-event-size-bud-issue-879697346dab.md |  18 ++
 ...oop-dashboard-and-issue-f-issue-f34aecfb16ba.md |   6 +
 .../animations/blender-animation-authoring.md      |  56 ++++-
 docs/specs/dev-loop/dev-loop.md                    |   7 +
 docs/specs/input/input-router.md                   |  28 +++
 docs/specs/vehicles/rl-freeplay-1to1.md            |  18 ++
 src/game/game-input-module.cpp                     |  17 +-
 src/network/vehicle-networking.cpp                 |   7 +-
 src/vehicles/vehicle-system.cpp                    |  98 ++++++---
 src/vehicles/vehicle-test-driver.cpp               |   6 +
 tools/mimita_animation_batch.py                    |  32 ++-
 43 files changed, 1246 insertions(+), 148 deletions(-)
```

## Captured changed paths

```text
M	config/analytics.json
M	config/audio/music-settings.json
M	config/player-procedural.json
M	config/video-settings.json
M	devscripts/blender-ai
M	devscripts/dev-loop.py
M	devscripts/scenarios/rocket_settle_fuzz_v1.json
M	docs/changelog/2026-12-06/20261206_2155-runtime-verification-seeded-settling.md
M	docs/issues/README.md
M	docs/issues/bug/20261120-fun-counter-strike-npc-objective-behavior-regres-issue-be1adb51b6ac.md
M	docs/issues/bug/20261120-melee-damage-arcade-collision-and-mace-active-po-issue-503f3e410c01.md
M	docs/issues/bug/20261121-dev-loop-daemon-is-alive-but-its-control-endpoin-issue-80dfb9ab9c5c.md
M	docs/issues/bug/20261121-fun-counter-strike-npc-aim-and-time-to-kill-shou-issue-0a2a3fc00768.md
M	docs/issues/bug/20261121-payload-cart-is-not-collidable-in-arcade-mode-issue-87d8c9c7ffb1.md
M	docs/issues/bug/20261121-rocket-launcher-explosion-marks-float-away-from--issue-8e48cd0bc786.md
M	docs/issues/bug/20261130-animation-pose-jitters-between-client-and-server-issue-1510df0047db.md
M	docs/issues/bug/20261205-walking-pose-stability-planted-idle-legs-and-phy-issue-7c963343e9bf.md
M	docs/issues/bug/20261206-payload-npcs-seek-the-cart-position-as-home-figh-issue-676d43d88c5a.md
M	docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-9c77739954f9.md
M	docs/issues/capability/20261124-automatically-show-host-resource-use-and-reasons-issue-b9edd402e658.md
M	docs/issues/capability/20261127-monster-and-big-avatar-limb-collision-capsules-a-issue-8d6db25817ec.md
M	docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md
M	docs/issues/capability/20261204-monster-animation-export-and-practical-triangle--issue-080f9d15a74f.md
M	docs/issues/capability/20261204-rl-freeplay-car-ball-1-1-physics-contract-rocket-issue-9a83c12db29a.md
M	docs/issues/capability/20261204-rocket-league-mode-freeze-current-good-behavior--issue-52c98d955e08.md
M	docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md
M	docs/issues/improvement/20261120-measure-storage-usage-and-keep-log-retention-bou-issue-3f776ce60511.md
M	docs/issues/improvement/20261120-runtime-registry-and-build-to-proof-links-issue-b396205aaecf.md
M	docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md
M	docs/issues/improvement/20261121-track-proven-behavior-with-version-specific-regr-issue-37a27bfdc575.md
M	docs/issues/improvement/20261124-dev-loop-launch-reliability-needs-loud-diagnosab-issue-a5ca672b6628.md
M	docs/issues/improvement/20261124-require-runtime-event-proof-for-every-gameplay-c-issue-dad84e4e7c50.md
M	docs/issues/improvement/20261206-compact-npc-observation-telemetry-event-size-bud-issue-879697346dab.md
M	docs/issues/improvement/20261206-user-configurable-dev-loop-dashboard-and-issue-f-issue-f34aecfb16ba.md
M	docs/specs/animations/blender-animation-authoring.md
M	docs/specs/dev-loop/dev-loop.md
M	docs/specs/input/input-router.md
M	docs/specs/vehicles/rl-freeplay-1to1.md
M	src/game/game-input-module.cpp
M	src/network/vehicle-networking.cpp
M	src/vehicles/vehicle-system.cpp
M	src/vehicles/vehicle-test-driver.cpp
M	tools/mimita_animation_batch.py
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
    "code_hash": "91e441a40e180d394fecedae16d37a24ccc5aaa4d1596b007795221709046ea8",
    "dll": "build\\game\\generation-1092\\game-g1092.dll",
    "generation": 1092,
    "revision": "6963dee4d827d72d72740440d9825a67018bb98477b4b253af7a5735d9a58cc0",
    "status": "ok"
  },
  "game_ready": {
    "dll": "build\\game\\generation-1092\\game-g1092.dll",
    "generation": 1092,
    "published_utc": "2026-12-06T23:20:42.429Z",
    "revision": "6963dee4d827d72d72740440d9825a67018bb98477b4b253af7a5735d9a58cc0",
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
