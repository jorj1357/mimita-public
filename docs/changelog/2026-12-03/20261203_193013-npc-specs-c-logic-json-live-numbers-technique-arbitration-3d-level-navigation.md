// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# NPC specs: C++ logic, JSON live numbers, technique arbitration, 3D level navigation

# Task

- Task ID: session-91d71b40871f
- Session ID: session-91d71b40871f
- Owner: npc-spec-tuning
- Focus: docs/specs
- Summary: Updated NPC behavior, TDM, FCS, Payload, actor-preset, movement, duel, and NPC movement architecture specs so decision logic is C++, every tunable gameplay number is owned by JSON and hot-reloaded, technique arbitration belongs to the hot npc-behavior module, and navigation arrival is 3D level-aware.
- Status: docs updated; implementation and runtime proof pending
- Date, time, timezone: 2026-12-03T19:30:12+00:00
- Branch: checkpoint/one-checkout-condensation-20261111
- Base commit: 43226345c7bb161f4b474c23e4abc8acb2724460
- Final commit: 43226345c7bb161f4b474c23e4abc8acb2724460

# Pre-existing changes

- Exact status output:
- Files not created or modified by this session:

# Requested behavior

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
| `config/accounts/default.json` |  |  |  | git checkout -- config/accounts/default.json |
| `config/analytics.json` |  |  |  | git checkout -- config/analytics.json |
| `config/coverage/reference-domains.json` |  |  |  | git checkout -- config/coverage/reference-domains.json |
| `config/input/gamepad.json` |  |  |  | git checkout -- config/input/gamepad.json |
| `devscripts/blender-ai` |  |  |  | git checkout -- devscripts/blender-ai |
| `devscripts/dev-launch-modes.json` |  |  |  | git checkout -- devscripts/dev-launch-modes.json |
| `devscripts/dev-loop.py` |  |  |  | git checkout -- devscripts/dev-loop.py |
| `docs/ROUTER.md` |  |  |  | git checkout -- docs/ROUTER.md |
| `docs/architecture/player-npc-systems/npc-movement.md` |  |  |  | git checkout -- docs/architecture/player-npc-systems/npc-movement.md |
| `docs/changelog/2026-12-03/20261203_181700-survive-disasters-specs.md` |  |  |  | git checkout -- docs/changelog/2026-12-03/20261203_181700-survive-disasters-specs.md |
| `docs/changelog/2026-12-03/20261203_1835-animation-lead-foot-and-tick-rate.md` |  |  |  | git checkout -- docs/changelog/2026-12-03/20261203_1835-animation-lead-foot-and-tick-rate.md |
| `docs/issues/README.md` |  |  |  | git checkout -- docs/issues/README.md |
| `docs/issues/bug/20261120-juggernaut-67-npc-runtime-misses-60-hz-and-240-f-issue-8bfc1ca56222.md` |  |  |  | git checkout -- docs/issues/bug/20261120-juggernaut-67-npc-runtime-misses-60-hz-and-240-f-issue-8bfc1ca56222.md |
| `docs/issues/bug/20261121-rocket-launcher-explosion-marks-float-away-from--issue-8e48cd0bc786.md` |  |  |  | git checkout -- docs/issues/bug/20261121-rocket-launcher-explosion-marks-float-away-from--issue-8e48cd0bc786.md |
| `docs/issues/bug/20261124-gen576-fcs-client-never-observes-active-phase-wh-issue-d2a8614db704.md` |  |  |  | git checkout -- docs/issues/bug/20261124-gen576-fcs-client-never-observes-active-phase-wh-issue-d2a8614db704.md |
| `docs/issues/bug/20261125-dualshock-trigger-axes-at-rest-decode-to-0-5-thr-issue-4b39c4193cd7.md` |  |  |  | git checkout -- docs/issues/bug/20261125-dualshock-trigger-axes-at-rest-decode-to-0-5-thr-issue-4b39c4193cd7.md |
| `docs/issues/bug/20261201-late-legal-attack-requests-can-be-rejected-by-se-issue-058f36d86d25.md` |  |  |  | git checkout -- docs/issues/bug/20261201-late-legal-attack-requests-can-be-rejected-by-se-issue-058f36d86d25.md |
| `docs/issues/bug/20261203-keep-one-planted-foot-ahead-of-the-hips-for-idle-issue-c752fd0da291.md` |  |  |  | git checkout -- docs/issues/bug/20261203-keep-one-planted-foot-ahead-of-the-hips-for-idle-issue-c752fd0da291.md |
| `docs/issues/build-friction/20261120-measure-every-dev-loop-wait-stage-and-reduce-avo-issue-7d3dcfd7433b.md` |  |  |  | git checkout -- docs/issues/build-friction/20261120-measure-every-dev-loop-wait-stage-and-reduce-avo-issue-7d3dcfd7433b.md |
| `docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md` |  |  |  | git checkout -- docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md |
| `docs/issues/build-friction/20261203-wait-over-budget-game-dll-build-at-game-build-issue-fb98607e1910.md` |  |  |  | git checkout -- docs/issues/build-friction/20261203-wait-over-budget-game-dll-build-at-game-build-issue-fb98607e1910.md |
| `docs/issues/capability/20261120-rocket-league-mode-car-physics-and-car-based-mod-issue-e5a086b0a441.md` |  |  |  | git checkout -- docs/issues/capability/20261120-rocket-league-mode-car-physics-and-car-based-mod-issue-e5a086b0a441.md |
| `docs/issues/capability/20261120-rpg-economy-trading-secure-persistent-inventory--issue-29115dfd03db.md` |  |  |  | git checkout -- docs/issues/capability/20261120-rpg-economy-trading-secure-persistent-inventory--issue-29115dfd03db.md |
| `docs/issues/capability/20261203-npc-behavior-numbers-are-live-editable-and-npcs--issue-efeaa9effcc3.md` |  |  |  | git checkout -- docs/issues/capability/20261203-npc-behavior-numbers-are-live-editable-and-npcs--issue-efeaa9effcc3.md |
| `docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md` |  |  |  | git checkout -- docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md |
| `docs/issues/improvement/20261120-automatic-over-budget-wait-issues-and-proof-firs-issue-9a4503f6ed68.md` |  |  |  | git checkout -- docs/issues/improvement/20261120-automatic-over-budget-wait-issues-and-proof-firs-issue-9a4503f6ed68.md |
| `docs/regressions/vehicles/README.md` |  |  |  | git checkout -- docs/regressions/vehicles/README.md |
| `docs/regressions/vehicles/vehicle-trigger-calibration-REG-2026-12-03.md` |  |  |  | git checkout -- docs/regressions/vehicles/vehicle-trigger-calibration-REG-2026-12-03.md |
| `docs/specs/actor-presets/actor-presets.md` |  |  |  | git checkout -- docs/specs/actor-presets/actor-presets.md |
| `docs/specs/destructible-world/destructible-world.md` |  |  |  | git checkout -- docs/specs/destructible-world/destructible-world.md |
| `docs/specs/effects/effects.md` |  |  |  | git checkout -- docs/specs/effects/effects.md |
| `docs/specs/entity-editor/entity-editor.md` |  |  |  | git checkout -- docs/specs/entity-editor/entity-editor.md |
| `docs/specs/gamemodes/duel.md` |  |  |  | git checkout -- docs/specs/gamemodes/duel.md |
| `docs/specs/gamemodes/funcounterstrike.md` |  |  |  | git checkout -- docs/specs/gamemodes/funcounterstrike.md |
| `docs/specs/gamemodes/mode-packs.md` |  |  |  | git checkout -- docs/specs/gamemodes/mode-packs.md |
| `docs/specs/gamemodes/payload.md` |  |  |  | git checkout -- docs/specs/gamemodes/payload.md |
| `docs/specs/gamemodes/survive-arena.md` |  |  |  | git checkout -- docs/specs/gamemodes/survive-arena.md |
| `docs/specs/gamemodes/survive-the-disasters.md` |  |  |  | git checkout -- docs/specs/gamemodes/survive-the-disasters.md |
| `docs/specs/gamemodes/teamdeathmatch.md` |  |  |  | git checkout -- docs/specs/gamemodes/teamdeathmatch.md |
| `docs/specs/gamemodes/vehicle-arena.md` |  |  |  | git checkout -- docs/specs/gamemodes/vehicle-arena.md |
| `docs/specs/gui/inventory.md` |  |  |  | git checkout -- docs/specs/gui/inventory.md |
| `docs/specs/movement/movement.md` |  |  |  | git checkout -- docs/specs/movement/movement.md |
| `docs/specs/npc-behavior/npc-behavior.md` |  |  |  | git checkout -- docs/specs/npc-behavior/npc-behavior.md |
| `docs/specs/tools/tools.md` |  |  |  | git checkout -- docs/specs/tools/tools.md |
| `docs/specs/vehicles/rocketsim-parity.md` |  |  |  | git checkout -- docs/specs/vehicles/rocketsim-parity.md |
| `docs/specs/vehicles/vehicles-bmx.md` |  |  |  | git checkout -- docs/specs/vehicles/vehicles-bmx.md |
| `docs/specs/vehicles/vehicles-skateboard.md` |  |  |  | git checkout -- docs/specs/vehicles/vehicles-skateboard.md |
| `src/engine/engine-tick-ui-game-hud.cpp` |  |  |  | git checkout -- src/engine/engine-tick-ui-game-hud.cpp |
| `src/entities/animation-gait.cpp` |  |  |  | git checkout -- src/entities/animation-gait.cpp |
| `src/entities/player-animation.cpp` |  |  |  | git checkout -- src/entities/player-animation.cpp |
| `src/gamemode/arena-ball.cpp` |  |  |  | git checkout -- src/gamemode/arena-ball.cpp |
| `src/input/gamepad-input.cpp` |  |  |  | git checkout -- src/input/gamepad-input.cpp |
| `src/input/gamepad-input.h` |  |  |  | git checkout -- src/input/gamepad-input.h |
| `src/network/server-attack.cpp` |  |  |  | git checkout -- src/network/server-attack.cpp |
| `src/physics/movement/actor-triangle-solver.cpp` |  |  |  | git checkout -- src/physics/movement/actor-triangle-solver.cpp |
| `src/vehicles/vehicle-commands.cpp` |  |  |  | git checkout -- src/vehicles/vehicle-commands.cpp |
| `src/vehicles/vehicle-hud.cpp` |  |  |  | git checkout -- src/vehicles/vehicle-hud.cpp |
| `src/vehicles/vehicle-system.cpp` |  |  |  | git checkout -- src/vehicles/vehicle-system.cpp |
| `src/vehicles/vehicle-system.h` |  |  |  | git checkout -- src/vehicles/vehicle-system.h |
| `devscripts/dev-profiles/combat-funnel.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/dev-profiles/combat-funnel.json' |
| `docs/changelog/2026-12-03/20261203_1920-shot-funnel-queued-fire-gen987.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-03/20261203_1920-shot-funnel-queued-fire-gen987.md' |
| `docs/changelog/2026-12-03/20261203_1928-rl-controls-trigger-and-pad.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-03/20261203_1928-rl-controls-trigger-and-pad.md' |
| `docs/handoffs/2026-12-03-animation-lead-foot-handoff.md` |  |  |  | Remove-Item -LiteralPath 'docs/handoffs/2026-12-03-animation-lead-foot-handoff.md' |
| `docs/issues/bug/20261203-exe-build-fails-in-src-network-server-cpp-at-oth-issue-50d5dadc38a1.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/bug/20261203-exe-build-fails-in-src-network-server-cpp-at-oth-issue-50d5dadc38a1.md' |
| `docs/issues/build-friction/20261203-wait-over-budget-exe-build-at-compiling-issue-f02c0257780f.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261203-wait-over-budget-exe-build-at-compiling-issue-f02c0257780f.md' |
| `docs/issues/build-friction/20261203-wait-over-budget-game-dll-build-at-game-build-issue-0acae181fa06.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261203-wait-over-budget-game-dll-build-at-game-build-issue-0acae181fa06.md' |
| `docs/issues/build-friction/20261203-wait-over-budget-game-dll-build-at-game-build-issue-906fe6728b77.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261203-wait-over-budget-game-dll-build-at-game-build-issue-906fe6728b77.md' |
| `docs/issues/build-friction/20261203-wait-over-budget-game-dll-build-at-game-build-issue-a984d6d1d15d.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261203-wait-over-budget-game-dll-build-at-game-build-issue-a984d6d1d15d.md' |
| `docs/specs/destructible-world/weldable-block-structures.md` |  |  |  | Remove-Item -LiteralPath 'docs/specs/destructible-world/weldable-block-structures.md' |
| `docs/specs/effects/decals-and-beams.md` |  |  |  | Remove-Item -LiteralPath 'docs/specs/effects/decals-and-beams.md' |
| `docs/specs/gamemodes/disaster-packages.md` |  |  |  | Remove-Item -LiteralPath 'docs/specs/gamemodes/disaster-packages.md' |
| `docs/specs/gamemodes/disaster-primitives.md` |  |  |  | Remove-Item -LiteralPath 'docs/specs/gamemodes/disaster-primitives.md' |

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

- Owner: npc-spec-tuning
- Focus: docs/specs
- Files to check:
- What another agent should not redo:
- Next exact step:

# Automatic evidence

- Branch/base/final: checkpoint/one-checkout-condensation-20261111 / 43226345c7bb161f4b474c23e4abc8acb2724460 / 43226345c7bb161f4b474c23e4abc8acb2724460
- Git status: captured below
- Diff stat: captured below
- Build identity: {"dev_loop": {"build_authority": "dev-loop", "build_status": "published_stale", "latest_build_stale": true, "latest_successful_build": "2026-12-02T11:50:21.385428Z", "latest_successful_build_id": "2026-12-02T11:50:21.385428Z:2ebde52820fbe42c290db210dc9033ba0d8bea6b4865ac92ca22940ba8cb37c5", "latest_successful_source_generation": 19}, "game_current": {"build_mode": "debug", "code_hash": "b47302ad2b1c15dcfb222c63630604450cc03f264212a7b4c52d617d17340da5", "dll": "build\\game\\generation-987\\game-g987.dll", "generation": 987, "revision": "39065465384b7f88f31bb5ec11b1f9249a65d5014cc12b9afcdc69cc6183d4d3", "status": "ok"}, "game_ready": {"dll": "build\\game\\generation-987\\game-g987.dll", "generation": 987, "published_utc": "2026-12-03T18:57:01.554Z", "revision": "39065465384b7f88f31bb5ec11b1f9249a65d5014cc12b9afcdc69cc6183d4d3", "status": "ready"}, "progress": {"elapsed_s": 104.614, "phase": "compiling", "updated_utc": "2026-12-03T19:03:14.937Z"}}
- Generation: 987
- Artifact: build\game\generation-987\game-g987.dll
- Journal path: C:\mimita-v9\logs\2026-12-03\20261203_190401\client-01\events.jsonl
- Session ID: session-91d71b40871f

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
 M config/coverage/reference-domains.json
 M config/input/gamepad.json
 m devscripts/blender-ai
 M devscripts/dev-launch-modes.json
 M devscripts/dev-loop.py
 M docs/ROUTER.md
 M docs/architecture/player-npc-systems/npc-movement.md
 M docs/changelog/2026-12-03/20261203_181700-survive-disasters-specs.md
 M docs/changelog/2026-12-03/20261203_1835-animation-lead-foot-and-tick-rate.md
 M docs/issues/README.md
 M docs/issues/bug/20261120-juggernaut-67-npc-runtime-misses-60-hz-and-240-f-issue-8bfc1ca56222.md
 M docs/issues/bug/20261121-rocket-launcher-explosion-marks-float-away-from--issue-8e48cd0bc786.md
 M docs/issues/bug/20261124-gen576-fcs-client-never-observes-active-phase-wh-issue-d2a8614db704.md
 M docs/issues/bug/20261125-dualshock-trigger-axes-at-rest-decode-to-0-5-thr-issue-4b39c4193cd7.md
 M docs/issues/bug/20261201-late-legal-attack-requests-can-be-rejected-by-se-issue-058f36d86d25.md
 M docs/issues/bug/20261203-keep-one-planted-foot-ahead-of-the-hips-for-idle-issue-c752fd0da291.md
 M docs/issues/build-friction/20261120-measure-every-dev-loop-wait-stage-and-reduce-avo-issue-7d3dcfd7433b.md
 M docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md
 M docs/issues/build-friction/20261203-wait-over-budget-game-dll-build-at-game-build-issue-fb98607e1910.md
 M docs/issues/capability/20261120-rocket-league-mode-car-physics-and-car-based-mod-issue-e5a086b0a441.md
 M docs/issues/capability/20261120-rpg-economy-trading-secure-persistent-inventory--issue-29115dfd03db.md
 M docs/issues/capability/20261203-npc-behavior-numbers-are-live-editable-and-npcs--issue-efeaa9effcc3.md
 M docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md
 M docs/issues/improvement/20261120-automatic-over-budget-wait-issues-and-proof-firs-issue-9a4503f6ed68.md
 M docs/regressions/vehicles/README.md
 M docs/regressions/vehicles/vehicle-trigger-calibration-REG-2026-12-03.md
 M docs/specs/actor-presets/actor-presets.md
 M docs/specs/destructible-world/destructible-world.md
 M docs/specs/effects/effects.md
 M docs/specs/entity-editor/entity-editor.md
 M docs/specs/gamemodes/duel.md
 M docs/specs/gamemodes/funcounterstrike.md
 M docs/specs/gamemodes/mode-packs.md
 M docs/specs/gamemodes/payload.md
 M docs/specs/gamemodes/survive-arena.md
 M docs/specs/gamemodes/survive-the-disasters.md
 M docs/specs/gamemodes/teamdeathmatch.md
 M docs/specs/gamemodes/vehicle-arena.md
 M docs/specs/gui/inventory.md
 M docs/specs/movement/movement.md
 M docs/specs/npc-behavior/npc-behavior.md
 M docs/specs/tools/tools.md
 M docs/specs/vehicles/rocketsim-parity.md
 M docs/specs/vehicles/vehicles-bmx.md
 M docs/specs/vehicles/vehicles-skateboard.md
 M src/engine/engine-tick-ui-game-hud.cpp
 M src/entities/animation-gait.cpp
 M src/entities/player-animation.cpp
 M src/gamemode/arena-ball.cpp
 M src/input/gamepad-input.cpp
 M src/input/gamepad-input.h
 M src/network/server-attack.cpp
 M src/physics/movement/actor-triangle-solver.cpp
 M src/vehicles/vehicle-commands.cpp
 M src/vehicles/vehicle-hud.cpp
 M src/vehicles/vehicle-system.cpp
 M src/vehicles/vehicle-system.h
?? devscripts/dev-profiles/combat-funnel.json
?? docs/changelog/2026-12-03/20261203_1920-shot-funnel-queued-fire-gen987.md
?? docs/changelog/2026-12-03/20261203_1928-rl-controls-trigger-and-pad.md
?? docs/handoffs/2026-12-03-animation-lead-foot-handoff.md
?? docs/issues/bug/20261203-exe-build-fails-in-src-network-server-cpp-at-oth-issue-50d5dadc38a1.md
?? docs/issues/build-friction/20261203-wait-over-budget-exe-build-at-compiling-issue-f02c0257780f.md
?? docs/issues/build-friction/20261203-wait-over-budget-game-dll-build-at-game-build-issue-0acae181fa06.md
?? docs/issues/build-friction/20261203-wait-over-budget-game-dll-build-at-game-build-issue-906fe6728b77.md
?? docs/issues/build-friction/20261203-wait-over-budget-game-dll-build-at-game-build-issue-a984d6d1d15d.md
?? docs/specs/destructible-world/weldable-block-structures.md
?? docs/specs/effects/decals-and-beams.md
?? docs/specs/gamemodes/disaster-packages.md
?? docs/specs/gamemodes/disaster-primitives.md
```

## Captured diff stat

```text
config/accounts/default.json                       |   4 +-
 config/analytics.json                              |   2 +-
 config/coverage/reference-domains.json             |   4 +-
 config/input/gamepad.json                          |   7 +
 devscripts/blender-ai                              |   0
 devscripts/dev-launch-modes.json                   |   1 +
 devscripts/dev-loop.py                             |   4 +
 docs/ROUTER.md                                     |  10 +-
 .../player-npc-systems/npc-movement.md             |  57 +++
 .../20261203_181700-survive-disasters-specs.md     |  48 ++-
 ...61203_1835-animation-lead-foot-and-tick-rate.md |  41 +-
 docs/issues/README.md                              |  29 +-
 ...me-misses-60-hz-and-240-f-issue-8bfc1ca56222.md | 138 +++++++
 ...on-marks-float-away-from--issue-8e48cd0bc786.md |  50 +++
 ...-observes-active-phase-wh-issue-d2a8614db704.md |   6 +
 ...at-rest-decode-to-0-5-thr-issue-4b39c4193cd7.md |  16 +
 ...sts-can-be-rejected-by-se-issue-058f36d86d25.md |  70 ++++
 ...head-of-the-hips-for-idle-issue-c752fd0da291.md |   6 +
 ...wait-stage-and-reduce-avo-issue-7d3dcfd7433b.md |   8 +
 ...kes-dispatch-late-codex-p-issue-84c584957e65.md |   8 +
 ...e-dll-build-at-game-build-issue-fb98607e1910.md |  20 +
 ...physics-and-car-based-mod-issue-e5a086b0a441.md |  80 ++++
 ...ure-persistent-inventory--issue-29115dfd03db.md |   6 +
 ...e-live-editable-and-npcs--issue-efeaa9effcc3.md |  30 ++
 ...d-continuous-issue-progre-issue-91e3384b219b.md |  12 +
 ...ait-issues-and-proof-firs-issue-9a4503f6ed68.md |   6 +
 docs/regressions/vehicles/README.md                |   6 +-
 .../vehicle-trigger-calibration-REG-2026-12-03.md  |  24 +-
 docs/specs/actor-presets/actor-presets.md          |  17 +
 .../specs/destructible-world/destructible-world.md |  40 ++
 docs/specs/effects/effects.md                      |   7 +
 docs/specs/entity-editor/entity-editor.md          |  29 ++
 docs/specs/gamemodes/duel.md                       |   7 +-
 docs/specs/gamemodes/funcounterstrike.md           |  27 +-
 docs/specs/gamemodes/mode-packs.md                 | 128 ++++--
 docs/specs/gamemodes/payload.md                    |  31 +-
 docs/specs/gamemodes/survive-arena.md              |  26 ++
 docs/specs/gamemodes/survive-the-disasters.md      | 265 +++++++++++--
 docs/specs/gamemodes/teamdeathmatch.md             |  24 +-
 docs/specs/gamemodes/vehicle-arena.md              |  39 +-
 docs/specs/gui/inventory.md                        | 193 +++++++++
 docs/specs/movement/movement.md                    |  14 +
 docs/specs/npc-behavior/npc-behavior.md            | 430 ++++++++++++++++++---
 docs/specs/tools/tools.md                          | 207 +++++++++-
 docs/specs/vehicles/rocketsim-parity.md            |  22 ++
 docs/specs/vehicles/vehicles-bmx.md                |  55 ++-
 docs/specs/vehicles/vehicles-skateboard.md         |  81 +++-
 src/engine/engine-tick-ui-game-hud.cpp             |   4 +-
 src/entities/animation-gait.cpp                    |  19 +
 src/entities/player-animation.cpp                  |   6 +-
 src/gamemode/arena-ball.cpp                        |  72 +++-
 src/input/gamepad-input.cpp                        | 176 +++++++--
 src/input/gamepad-input.h                          |  14 +
 src/network/server-attack.cpp                      |  12 +
 src/physics/movement/actor-triangle-solver.cpp     |   6 +-
 src/vehicles/vehicle-commands.cpp                  |  31 +-
 src/vehicles/vehicle-hud.cpp                       |  15 +
 src/vehicles/vehicle-system.cpp                    | 110 +++++-
 src/vehicles/vehicle-system.h                      |   7 +
 59 files changed, 2507 insertions(+), 300 deletions(-)
```

## Captured changed paths

```text
M	config/accounts/default.json
M	config/analytics.json
M	config/coverage/reference-domains.json
M	config/input/gamepad.json
M	devscripts/blender-ai
M	devscripts/dev-launch-modes.json
M	devscripts/dev-loop.py
M	docs/ROUTER.md
M	docs/architecture/player-npc-systems/npc-movement.md
M	docs/changelog/2026-12-03/20261203_181700-survive-disasters-specs.md
M	docs/changelog/2026-12-03/20261203_1835-animation-lead-foot-and-tick-rate.md
M	docs/issues/README.md
M	docs/issues/bug/20261120-juggernaut-67-npc-runtime-misses-60-hz-and-240-f-issue-8bfc1ca56222.md
M	docs/issues/bug/20261121-rocket-launcher-explosion-marks-float-away-from--issue-8e48cd0bc786.md
M	docs/issues/bug/20261124-gen576-fcs-client-never-observes-active-phase-wh-issue-d2a8614db704.md
M	docs/issues/bug/20261125-dualshock-trigger-axes-at-rest-decode-to-0-5-thr-issue-4b39c4193cd7.md
M	docs/issues/bug/20261201-late-legal-attack-requests-can-be-rejected-by-se-issue-058f36d86d25.md
M	docs/issues/bug/20261203-keep-one-planted-foot-ahead-of-the-hips-for-idle-issue-c752fd0da291.md
M	docs/issues/build-friction/20261120-measure-every-dev-loop-wait-stage-and-reduce-avo-issue-7d3dcfd7433b.md
M	docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md
M	docs/issues/build-friction/20261203-wait-over-budget-game-dll-build-at-game-build-issue-fb98607e1910.md
M	docs/issues/capability/20261120-rocket-league-mode-car-physics-and-car-based-mod-issue-e5a086b0a441.md
M	docs/issues/capability/20261120-rpg-economy-trading-secure-persistent-inventory--issue-29115dfd03db.md
M	docs/issues/capability/20261203-npc-behavior-numbers-are-live-editable-and-npcs--issue-efeaa9effcc3.md
M	docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md
M	docs/issues/improvement/20261120-automatic-over-budget-wait-issues-and-proof-firs-issue-9a4503f6ed68.md
M	docs/regressions/vehicles/README.md
M	docs/regressions/vehicles/vehicle-trigger-calibration-REG-2026-12-03.md
M	docs/specs/actor-presets/actor-presets.md
M	docs/specs/destructible-world/destructible-world.md
M	docs/specs/effects/effects.md
M	docs/specs/entity-editor/entity-editor.md
M	docs/specs/gamemodes/duel.md
M	docs/specs/gamemodes/funcounterstrike.md
M	docs/specs/gamemodes/mode-packs.md
M	docs/specs/gamemodes/payload.md
M	docs/specs/gamemodes/survive-arena.md
M	docs/specs/gamemodes/survive-the-disasters.md
M	docs/specs/gamemodes/teamdeathmatch.md
M	docs/specs/gamemodes/vehicle-arena.md
M	docs/specs/gui/inventory.md
M	docs/specs/movement/movement.md
M	docs/specs/npc-behavior/npc-behavior.md
M	docs/specs/tools/tools.md
M	docs/specs/vehicles/rocketsim-parity.md
M	docs/specs/vehicles/vehicles-bmx.md
M	docs/specs/vehicles/vehicles-skateboard.md
M	src/engine/engine-tick-ui-game-hud.cpp
M	src/entities/animation-gait.cpp
M	src/entities/player-animation.cpp
M	src/gamemode/arena-ball.cpp
M	src/input/gamepad-input.cpp
M	src/input/gamepad-input.h
M	src/network/server-attack.cpp
M	src/physics/movement/actor-triangle-solver.cpp
M	src/vehicles/vehicle-commands.cpp
M	src/vehicles/vehicle-hud.cpp
M	src/vehicles/vehicle-system.cpp
M	src/vehicles/vehicle-system.h
```

## Captured build identity

```json
{
  "dev_loop": {
    "build_authority": "dev-loop",
    "build_status": "published_stale",
    "latest_build_stale": true,
    "latest_successful_build": "2026-12-02T11:50:21.385428Z",
    "latest_successful_build_id": "2026-12-02T11:50:21.385428Z:2ebde52820fbe42c290db210dc9033ba0d8bea6b4865ac92ca22940ba8cb37c5",
    "latest_successful_source_generation": 19
  },
  "game_current": {
    "build_mode": "debug",
    "code_hash": "b47302ad2b1c15dcfb222c63630604450cc03f264212a7b4c52d617d17340da5",
    "dll": "build\\game\\generation-987\\game-g987.dll",
    "generation": 987,
    "revision": "39065465384b7f88f31bb5ec11b1f9249a65d5014cc12b9afcdc69cc6183d4d3",
    "status": "ok"
  },
  "game_ready": {
    "dll": "build\\game\\generation-987\\game-g987.dll",
    "generation": 987,
    "published_utc": "2026-12-03T18:57:01.554Z",
    "revision": "39065465384b7f88f31bb5ec11b1f9249a65d5014cc12b9afcdc69cc6183d4d3",
    "status": "ready"
  },
  "progress": {
    "elapsed_s": 104.614,
    "phase": "compiling",
    "updated_utc": "2026-12-03T19:03:14.937Z"
  }
}
```
