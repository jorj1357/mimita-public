// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# RPG current capability audit

# Task

- Task ID: session-a284b5f61724
- Session ID: session-a284b5f61724
- Owner: Codex
- Focus: RPG mode, NPC reward ownership, shop/inventory and profile persistence
- Summary: Audited the registered RPG Goblin test mode and persistent profile systems against the requested grasslands kill-and-upgrade loop. Confirmed existing mode/NPC/combat/profile-save primitives and the missing grasslands, world-profile reward integration, RPG shop UI, and automatic rejoin loop. No source/config behavior change or live runtime was attempted because the shared loop is running unrelated vehicle work with a stale published artifact.
- Status: PASS_WITH_HUMAN_REVIEW
- Date, time, timezone: 2026-12-07T04:31:08+00:00
- Branch: codex/creative-studio
- Base commit: fa2a9e59cb0530a8bb799f1d900e81e32b531f3c
- Final commit: fa2a9e59cb0530a8bb799f1d900e81e32b531f3c

# Pre-existing changes

- The checkout already contained unrelated dirty vehicle, dev-loop, docs, and RPG-adjacent coordination files. Initial `git status --short` showed no changes to the inspected RPG source/config paths. The shared dev-loop status showed the unrelated Vehicle Free Play run `20261206_231347`; it was left running.
- This session changed only the existing RPG tracker discussion and this changelog. No source, config, or runtime process was changed.

# Requested behavior

Inspect whether a menu-selectable RPG already supports grasslands, NPC spawning,
shops, inventory, XP/gold rewards, and persistent rejoin; implement the smallest
working version if feasible. The requested loop is recorded in user context
`ctx-2f722d427875` and RPG tracker `issue-f671d8d149fd`.

# Decision record

## Change: Audit only; no gameplay implementation was feasible in this activation
- Problem and observed evidence: the existing `rpg_goblin` menu entry resolves to a team-roster test mode on competitive maps; no grasslands map or shop/catalog flow is present; authoritative NPC rewards currently update account-wide persistence, while `RpgProfileStore` is only manually edited and saved. The active shared run is unrelated and the latest EXE is marked stale. Details are appended to `issue-f671d8d149fd`.
- Options considered:
  1. Relabel or retarget the existing test mode - rejected because mislabeling would still lack the grasslands scene, RPG profile reward writes, shop purchase flow, and startup/rejoin loading.
  2. Preserve the existing test mode and record the exact missing owners and evidence - chosen because implementation crosses the map/content, authoritative reward, shop/inventory, profile, and runtime-proof owners and cannot be proven with the current unrelated shared run.
- Why this option: a small config-only change would not satisfy the user's requested end-to-end play loop; the repository already has staged RPG specs and tracker slices to continue from.
- Falsifiable check: the focused JSONC assertion confirms `rpg_goblin` resolves to `goblin_test`; source traces show `kill.reward` and account-stat persistence do not mutate `RpgProfileStore`. A future implementation passes only when a pinned visible run shows grasslands, NPC kill reward applied to the world profile, a purchase, and restored profile after rejoin.
- Rollback: revert the appended audit review in `issue-f671d8d149fd` and remove this audit changelog; no source/config rollback is needed.

# Specification alignment

- Current specification paths: `docs/specs/gamemodes/rpg.md`, `docs/specs/gamemodes/rpg-vertical-plan.md`, `docs/specs/data-saving/rpg-world-profile-sync.md`, `docs/specs/creators/npc-dialogue-and-shop.md`, `docs/specs/gui/inventory.md`.
- Exact requirements: a selectable grasslands starter loop with enemies, shop, world-scoped rewards, and saved progression; use current NPC/combat/profile owners.
- Why the change follows the specification: the audit preserves the staged owner boundaries and does not introduce a parallel economy or claim unproven behavior.
- Conflicts or decisions: no behavior decision changed. Current code is behind the desired RPG specification; this activation records that disagreement in the existing tracker.

# Exact implementation changes

No source or config implementation changes. The existing issue gained one dated
review note containing current source/config evidence and the shared-loop
identity. The tracked `vehicle_freeplay` run was left untouched.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `config/accounts/default.json` |  |  |  | git checkout -- config/accounts/default.json |
| `config/analytics.json` |  |  |  | git checkout -- config/analytics.json |
| `devscripts/blender-ai` |  |  |  | git checkout -- devscripts/blender-ai |
| `devscripts/dev-loop.py` |  |  |  | git checkout -- devscripts/dev-loop.py |
| `devscripts/scenarios/rocket_settle_fuzz_v1.json` |  |  |  | git checkout -- devscripts/scenarios/rocket_settle_fuzz_v1.json |
| `docs/changelog/2026-12-06/20261206_2155-runtime-verification-seeded-settling.md` |  |  |  | git checkout -- docs/changelog/2026-12-06/20261206_2155-runtime-verification-seeded-settling.md |
| `docs/issues/README.md` |  |  |  | git checkout -- docs/issues/README.md |
| `docs/issues/bug/20261120-melee-damage-arcade-collision-and-mace-active-po-issue-503f3e410c01.md` |  |  |  | git checkout -- docs/issues/bug/20261120-melee-damage-arcade-collision-and-mace-active-po-issue-503f3e410c01.md |
| `docs/issues/bug/20261121-fun-counter-strike-npc-aim-and-time-to-kill-shou-issue-0a2a3fc00768.md` |  |  |  | git checkout -- docs/issues/bug/20261121-fun-counter-strike-npc-aim-and-time-to-kill-shou-issue-0a2a3fc00768.md |
| `docs/issues/bug/20261121-payload-cart-is-not-collidable-in-arcade-mode-issue-87d8c9c7ffb1.md` |  |  |  | git checkout -- docs/issues/bug/20261121-payload-cart-is-not-collidable-in-arcade-mode-issue-87d8c9c7ffb1.md |
| `docs/issues/bug/20261121-rocket-launcher-explosion-marks-float-away-from--issue-8e48cd0bc786.md` |  |  |  | git checkout -- docs/issues/bug/20261121-rocket-launcher-explosion-marks-float-away-from--issue-8e48cd0bc786.md |
| `docs/issues/bug/20261130-animation-pose-jitters-between-client-and-server-issue-1510df0047db.md` |  |  |  | git checkout -- docs/issues/bug/20261130-animation-pose-jitters-between-client-and-server-issue-1510df0047db.md |
| `docs/issues/bug/20261205-walking-pose-stability-planted-idle-legs-and-phy-issue-7c963343e9bf.md` |  |  |  | git checkout -- docs/issues/bug/20261205-walking-pose-stability-planted-idle-legs-and-phy-issue-7c963343e9bf.md |
| `docs/issues/bug/20261206-payload-npcs-seek-the-cart-position-as-home-figh-issue-676d43d88c5a.md` |  |  |  | git checkout -- docs/issues/bug/20261206-payload-npcs-seek-the-cart-position-as-home-figh-issue-676d43d88c5a.md |
| `docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-9c77739954f9.md` |  |  |  | git checkout -- docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-9c77739954f9.md |
| `docs/issues/capability/20261124-automatically-show-host-resource-use-and-reasons-issue-b9edd402e658.md` |  |  |  | git checkout -- docs/issues/capability/20261124-automatically-show-host-resource-use-and-reasons-issue-b9edd402e658.md |
| `docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md` |  |  |  | git checkout -- docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md |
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
| `docs/specs/dev-loop/dev-loop.md` |  |  |  | git checkout -- docs/specs/dev-loop/dev-loop.md |
| `docs/specs/vehicles/rl-freeplay-1to1.md` |  |  |  | git checkout -- docs/specs/vehicles/rl-freeplay-1to1.md |
| `src/network/vehicle-networking.cpp` |  |  |  | git checkout -- src/network/vehicle-networking.cpp |
| `src/vehicles/vehicle-system.cpp` |  |  |  | git checkout -- src/vehicles/vehicle-system.cpp |
| `src/vehicles/vehicle-test-driver.cpp` |  |  |  | git checkout -- src/vehicles/vehicle-test-driver.cpp |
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
- Focus: RPG mode, NPC reward ownership, shop/inventory and profile persistence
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
- Journal path: C:\mimita-v9\logs\2026-12-06\20261206_231347\server-01\events.jsonl
- Session ID: session-a284b5f61724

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
M config/accounts/default.json
 M config/analytics.json
 m devscripts/blender-ai
 M devscripts/dev-loop.py
 M devscripts/scenarios/rocket_settle_fuzz_v1.json
 M docs/changelog/2026-12-06/20261206_2155-runtime-verification-seeded-settling.md
 M docs/issues/README.md
 M docs/issues/bug/20261120-melee-damage-arcade-collision-and-mace-active-po-issue-503f3e410c01.md
 M docs/issues/bug/20261121-fun-counter-strike-npc-aim-and-time-to-kill-shou-issue-0a2a3fc00768.md
 M docs/issues/bug/20261121-payload-cart-is-not-collidable-in-arcade-mode-issue-87d8c9c7ffb1.md
 M docs/issues/bug/20261121-rocket-launcher-explosion-marks-float-away-from--issue-8e48cd0bc786.md
 M docs/issues/bug/20261130-animation-pose-jitters-between-client-and-server-issue-1510df0047db.md
 M docs/issues/bug/20261205-walking-pose-stability-planted-idle-legs-and-phy-issue-7c963343e9bf.md
 M docs/issues/bug/20261206-payload-npcs-seek-the-cart-position-as-home-figh-issue-676d43d88c5a.md
 M docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-9c77739954f9.md
 M docs/issues/capability/20261124-automatically-show-host-resource-use-and-reasons-issue-b9edd402e658.md
 M docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md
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
 M docs/specs/dev-loop/dev-loop.md
 M docs/specs/vehicles/rl-freeplay-1to1.md
 M src/network/vehicle-networking.cpp
 M src/vehicles/vehicle-system.cpp
 M src/vehicles/vehicle-test-driver.cpp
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
?? docs/issues/improvement/20261206-curated-quick-play-mode-presets-with-clear-one-b-issue-c226a8a88ddd.md
?? docs/issues/improvement/20261206-in-game-searchable-command-guide-that-explains-a-issue-f5915f0672a7.md
```

## Captured diff stat

```text
config/accounts/default.json                       |   2 +-
 config/analytics.json                              |   2 +-
 devscripts/blender-ai                              |   0
 devscripts/dev-loop.py                             |  44 ++--
 devscripts/scenarios/rocket_settle_fuzz_v1.json    | 100 ++++-----
 ...06_2155-runtime-verification-seeded-settling.md |  18 ++
 docs/issues/README.md                              |  39 ++--
 ...lision-and-mace-active-po-issue-503f3e410c01.md |  65 ++++++
 ...aim-and-time-to-kill-shou-issue-0a2a3fc00768.md |  10 +
 ...collidable-in-arcade-mode-issue-87d8c9c7ffb1.md |   6 +
 ...on-marks-float-away-from--issue-8e48cd0bc786.md |  52 +++++
 ...between-client-and-server-issue-1510df0047db.md |  39 ++++
 ...planted-idle-legs-and-phy-issue-7c963343e9bf.md |  26 +++
 ...art-position-as-home-figh-issue-676d43d88c5a.md |  60 ++++++
 ...e-dll-build-at-game-build-issue-9c77739954f9.md |  38 ++++
 ...-resource-use-and-reasons-issue-b9edd402e658.md |  16 ++
 ...onsters-worlds-economy-ch-issue-f671d8d149fd.md |  21 ++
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
 docs/specs/dev-loop/dev-loop.md                    |   7 +
 docs/specs/vehicles/rl-freeplay-1to1.md            |  18 ++
 src/network/vehicle-networking.cpp                 |   7 +-
 src/vehicles/vehicle-system.cpp                    |  98 ++++++---
 src/vehicles/vehicle-test-driver.cpp               |   6 +
 33 files changed, 1014 insertions(+), 119 deletions(-)
```

## Captured changed paths

```text
M	config/accounts/default.json
M	config/analytics.json
M	devscripts/blender-ai
M	devscripts/dev-loop.py
M	devscripts/scenarios/rocket_settle_fuzz_v1.json
M	docs/changelog/2026-12-06/20261206_2155-runtime-verification-seeded-settling.md
M	docs/issues/README.md
M	docs/issues/bug/20261120-melee-damage-arcade-collision-and-mace-active-po-issue-503f3e410c01.md
M	docs/issues/bug/20261121-fun-counter-strike-npc-aim-and-time-to-kill-shou-issue-0a2a3fc00768.md
M	docs/issues/bug/20261121-payload-cart-is-not-collidable-in-arcade-mode-issue-87d8c9c7ffb1.md
M	docs/issues/bug/20261121-rocket-launcher-explosion-marks-float-away-from--issue-8e48cd0bc786.md
M	docs/issues/bug/20261130-animation-pose-jitters-between-client-and-server-issue-1510df0047db.md
M	docs/issues/bug/20261205-walking-pose-stability-planted-idle-legs-and-phy-issue-7c963343e9bf.md
M	docs/issues/bug/20261206-payload-npcs-seek-the-cart-position-as-home-figh-issue-676d43d88c5a.md
M	docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-9c77739954f9.md
M	docs/issues/capability/20261124-automatically-show-host-resource-use-and-reasons-issue-b9edd402e658.md
M	docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md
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
M	docs/specs/dev-loop/dev-loop.md
M	docs/specs/vehicles/rl-freeplay-1to1.md
M	src/network/vehicle-networking.cpp
M	src/vehicles/vehicle-system.cpp
M	src/vehicles/vehicle-test-driver.cpp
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
