// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Refine Horde backlog reproduction controls

# Task

- Task ID: work-5fc0b25bbb5f
- Session ID: work-5fc0b25bbb5f
- Owner: horde-backlog-repro-detail
- Focus: Horde session damage reproduction
- Summary: Added the two-minute simulated-tick combat workload, agent command capabilities, and source-backed GUI server creation path to the existing damage issue.
- Status: reproduction plan refined; runtime execution pending existing build and no live run
- Date, time, timezone: 2026-12-13T18:26:02+00:00
- Branch: codex/creative-studio
- Base commit: 93b972e721c248efcc3f9b45388acd380947eb82
- Final commit: 93b972e721c248efcc3f9b45388acd380947eb82

# Pre-existing changes

- Exact status output:
- Files not created or modified by this session:

# Requested behavior

# Decision record

## Change: Add workload, timing, and GUI action details to the issue
- Problem and observed evidence: The user clarified that reproducing the stale queue requires sustained Horde combat on `juggernaut6`, roughly two minutes of simulated gameplay, many NPC kills, then Leave and a GUI-created replacement server. Source inspection found `healthme`, `equipweapon`, one-shot `agent.shoot`, process-local mouse commands, and the actual GUI Start Server path.
- Options considered:
  1. Use a wall-clock two-minute wait and a preset shortcut - rejected because substituting elapsed wall time for simulation ticks and bypassing the GUI path would not reproduce the reported sequence.
  2. Record a tick-based workload and drive the actual GUI path, marking unverified interactions as open checks - chosen.
- Why this option: It matches the reported mechanism and keeps the experiment useful to an implementation agent without claiming runtime evidence.
- Falsifiable check: A future scenario must establish exact Horde/map identity, reach at least 7,200 authoritative server ticks, record the workload and queue evidence, emit GUI launch/readiness for the replacement server, and show whether stale damage or the start failure recurs.
- Rollback: Revert only this session's appended issue discussion; no source/config behavior was changed.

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
| `config/animations/settings.json` |  |  |  | git checkout -- config/animations/settings.json |
| `config/audio/music-settings.json` |  |  |  | git checkout -- config/audio/music-settings.json |
| `config/gamemodes/tdm.json` |  |  |  | git checkout -- config/gamemodes/tdm.json |
| `config/gui/create-menu.json` |  |  |  | git checkout -- config/gui/create-menu.json |
| `config/gui/my-creations-menu.json` |  |  |  | git checkout -- config/gui/my-creations-menu.json |
| `config/hot-reload/packet-ledger.json` |  |  |  | git checkout -- config/hot-reload/packet-ledger.json |
| `config/luau/capabilities.json` |  |  |  | git checkout -- config/luau/capabilities.json |
| `config/luau/mimita-api.luau` |  |  |  | git checkout -- config/luau/mimita-api.luau |
| `devscripts/blender-ai` |  |  |  | git checkout -- devscripts/blender-ai |
| `devscripts/dev-loop.py` |  |  |  | git checkout -- devscripts/dev-loop.py |
| `devscripts/dev-profiles/survive-core.json` |  |  |  | git checkout -- devscripts/dev-profiles/survive-core.json |
| `devscripts/dev_loop/parallel_test_runs.py` |  |  |  | git checkout -- devscripts/dev_loop/parallel_test_runs.py |
| `devscripts/game_build_worker.py` |  |  |  | git checkout -- devscripts/game_build_worker.py |
| `devscripts/quality/test_dev_loop_watch.py` |  |  |  | git checkout -- devscripts/quality/test_dev_loop_watch.py |
| `devscripts/quality/test_rl_regression_suite.py` |  |  |  | git checkout -- devscripts/quality/test_rl_regression_suite.py |
| `docs/architecture/naming/canonical-names.md` |  |  |  | git checkout -- docs/architecture/naming/canonical-names.md |
| `docs/handoffs/cpp-static-gate-20261112.md` |  |  |  | git checkout -- docs/handoffs/cpp-static-gate-20261112.md |
| `docs/issues/README.md` |  |  |  | git checkout -- docs/issues/README.md |
| `docs/issues/bug/20261121-dev-loop-daemon-is-alive-but-its-control-endpoin-issue-80dfb9ab9c5c.md` |  |  |  | git checkout -- docs/issues/bug/20261121-dev-loop-daemon-is-alive-but-its-control-endpoin-issue-80dfb9ab9c5c.md |
| `docs/issues/bug/20261205-walking-pose-stability-planted-idle-legs-and-phy-issue-7c963343e9bf.md` |  |  |  | git checkout -- docs/issues/bug/20261205-walking-pose-stability-planted-idle-legs-and-phy-issue-7c963343e9bf.md |
| `docs/issues/bug/20261208-existing-server-join-stalls-waiting-for-server-a-issue-91d829eed477.md` |  |  |  | git checkout -- docs/issues/bug/20261208-existing-server-join-stalls-waiting-for-server-a-issue-91d829eed477.md |
| `docs/issues/bug/20261213-make-hitfx-json-fields-documented-and-verifiably-issue-73e423aeeda7.md` |  |  |  | git checkout -- docs/issues/bug/20261213-make-hitfx-json-fields-documented-and-verifiably-issue-73e423aeeda7.md |
| `docs/issues/build-friction/20261120-measure-every-dev-loop-wait-stage-and-reduce-avo-issue-7d3dcfd7433b.md` |  |  |  | git checkout -- docs/issues/build-friction/20261120-measure-every-dev-loop-wait-stage-and-reduce-avo-issue-7d3dcfd7433b.md |
| `docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md` |  |  |  | git checkout -- docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md |
| `docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-b24f9f79794d.md` |  |  |  | git checkout -- docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-b24f9f79794d.md |
| `docs/issues/capability/20261120-rocket-league-mode-car-physics-and-car-based-mod-issue-e5a086b0a441.md` |  |  |  | git checkout -- docs/issues/capability/20261120-rocket-league-mode-car-physics-and-car-based-mod-issue-e5a086b0a441.md |
| `docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md` |  |  |  | git checkout -- docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md |
| `docs/issues/capability/20261204-rocket-league-mode-freeze-current-good-behavior--issue-52c98d955e08.md` |  |  |  | git checkout -- docs/issues/capability/20261204-rocket-league-mode-freeze-current-good-behavior--issue-52c98d955e08.md |
| `docs/issues/capability/20261210-lua-first-game-architecture-rocket-league-creato-issue-495b31431059.md` |  |  |  | git checkout -- docs/issues/capability/20261210-lua-first-game-architecture-rocket-league-creato-issue-495b31431059.md |
| `docs/issues/capability/20261213-wasp-swarm-lua-disaster-project-browser-actions--issue-72fedaa9334b.md` |  |  |  | git checkout -- docs/issues/capability/20261213-wasp-swarm-lua-disaster-project-browser-actions--issue-72fedaa9334b.md |
| `docs/issues/improvement/20261120-issue-context-completeness-and-readiness-issue-3100aa7b5807.md` |  |  |  | git checkout -- docs/issues/improvement/20261120-issue-context-completeness-and-readiness-issue-3100aa7b5807.md |
| `docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md` |  |  |  | git checkout -- docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md |
| `docs/issues/improvement/20261213-adopt-a-two-gate-issue-workflow-and-make-tdm-rev-issue-0eb35083fb73.md` |  |  |  | git checkout -- docs/issues/improvement/20261213-adopt-a-two-gate-issue-workflow-and-make-tdm-rev-issue-0eb35083fb73.md |
| `docs/specs/animations/animation-editor.md` |  |  |  | git checkout -- docs/specs/animations/animation-editor.md |
| `docs/specs/animations/animations.md` |  |  |  | git checkout -- docs/specs/animations/animations.md |
| `docs/specs/animations/blender-animation-authoring.md` |  |  |  | git checkout -- docs/specs/animations/blender-animation-authoring.md |
| `docs/specs/dev-loop/dev-loop.md` |  |  |  | git checkout -- docs/specs/dev-loop/dev-loop.md |
| `docs/specs/gamemodes/gamemodes.md` |  |  |  | git checkout -- docs/specs/gamemodes/gamemodes.md |
| `docs/specs/gamemodes/supersmashbrosmelee.md` |  |  |  | git checkout -- docs/specs/gamemodes/supersmashbrosmelee.md |
| `docs/specs/hotreload/live-editing-and-hot-reload-architecture.md` |  |  |  | git checkout -- docs/specs/hotreload/live-editing-and-hot-reload-architecture.md |
| `docs/specs/input/host-window-capability.md` |  |  |  | git checkout -- docs/specs/input/host-window-capability.md |
| `docs/specs/mods/luau-api-reference.md` |  |  |  | git checkout -- docs/specs/mods/luau-api-reference.md |
| `docs/specs/mods/luau-scripting.md` |  |  |  | git checkout -- docs/specs/mods/luau-scripting.md |
| `docs/specs/movement/movement.md` |  |  |  | git checkout -- docs/specs/movement/movement.md |
| `docs/specs/networking/networking.md` |  |  |  | git checkout -- docs/specs/networking/networking.md |
| `docs/specs/networking/visible-hit-volumes.md` |  |  |  | git checkout -- docs/specs/networking/visible-hit-volumes.md |
| `docs/specs/npc-behavior/npc-behavior.md` |  |  |  | git checkout -- docs/specs/npc-behavior/npc-behavior.md |
| `docs/specs/vehicles/rocketsim-parity.md` |  |  |  | git checkout -- docs/specs/vehicles/rocketsim-parity.md |
| `docs/specs/weapons/melee/melee-weapons.md` |  |  |  | git checkout -- docs/specs/weapons/melee/melee-weapons.md |
| `docs/specs/weapons/melee/swordsword.md` |  |  |  | git checkout -- docs/specs/weapons/melee/swordsword.md |
| `docs/specs/weapons/weapons.md` |  |  |  | git checkout -- docs/specs/weapons/weapons.md |
| `src/debug/debug-visuals-scene.cpp` |  |  |  | git checkout -- src/debug/debug-visuals-scene.cpp |
| `src/effects/effect-part.cpp` |  |  |  | git checkout -- src/effects/effect-part.cpp |
| `src/engine/engine-tick-camera.cpp` |  |  |  | git checkout -- src/engine/engine-tick-camera.cpp |
| `src/entities/player-avatar-animations.cpp` |  |  |  | git checkout -- src/entities/player-avatar-animations.cpp |
| `src/entities/player-avatar-animations.h` |  |  |  | git checkout -- src/entities/player-avatar-animations.h |
| `src/entities/player.cpp` |  |  |  | git checkout -- src/entities/player.cpp |
| `src/gamemode/arena-ball.cpp` |  |  |  | git checkout -- src/gamemode/arena-ball.cpp |
| `src/gamemode/disaster-package.cpp` |  |  |  | git checkout -- src/gamemode/disaster-package.cpp |
| `src/gamemode/disaster-primitives.cpp` |  |  |  | git checkout -- src/gamemode/disaster-primitives.cpp |
| `src/gui/gui-layout.cpp` |  |  |  | git checkout -- src/gui/gui-layout.cpp |
| `src/gui/gui-main.cpp` |  |  |  | git checkout -- src/gui/gui-main.cpp |
| `src/gui/gui-main.h` |  |  |  | git checkout -- src/gui/gui-main.h |
| `src/host/host-runtime.cpp` |  |  |  | git checkout -- src/host/host-runtime.cpp |
| `src/host/host-runtime.h` |  |  |  | git checkout -- src/host/host-runtime.h |
| `src/luau/luau-script-host.cpp` |  |  |  | git checkout -- src/luau/luau-script-host.cpp |
| `src/main.cpp` |  |  |  | git checkout -- src/main.cpp |
| `src/network/multiplayer-tick.cpp` |  |  |  | git checkout -- src/network/multiplayer-tick.cpp |
| `src/network/server-npcs.cpp` |  |  |  | git checkout -- src/network/server-npcs.cpp |
| `src/network/server-projectiles.cpp` |  |  |  | git checkout -- src/network/server-projectiles.cpp |
| `src/physics/movement/actor-pair-collision.cpp` |  |  |  | git checkout -- src/physics/movement/actor-pair-collision.cpp |
| `src/physics/movement/actor-pair-collision.h` |  |  |  | git checkout -- src/physics/movement/actor-pair-collision.h |
| `src/physics/physical-entity.cpp` |  |  |  | git checkout -- src/physics/physical-entity.cpp |
| `src/physics/physical-entity.h` |  |  |  | git checkout -- src/physics/physical-entity.h |
| `src/physics/physics-mini.cpp` |  |  |  | git checkout -- src/physics/physics-mini.cpp |
| `src/renderer/renderer.cpp` |  |  |  | git checkout -- src/renderer/renderer.cpp |
| `src/sim/simulate-tick.cpp` |  |  |  | git checkout -- src/sim/simulate-tick.cpp |
| `src/vehicles/vehicle-system.cpp` |  |  |  | git checkout -- src/vehicles/vehicle-system.cpp |
| `config/disasters/survive/wasp_swarm/` |  |  |  | Remove-Item -LiteralPath 'config/disasters/survive/wasp_swarm/' |
| `config/gui/create-3d-menu.json` |  |  |  | Remove-Item -LiteralPath 'config/gui/create-3d-menu.json' |
| `config/gui/create-flow-menu.json` |  |  |  | Remove-Item -LiteralPath 'config/gui/create-flow-menu.json' |
| `datetime` |  |  |  | Remove-Item -LiteralPath 'datetime' |
| `devscripts/quality/probe-titlebar-close.ps1` |  |  |  | Remove-Item -LiteralPath 'devscripts/quality/probe-titlebar-close.ps1' |
| `devscripts/quality/test_dev_loop_request_delivery.py` |  |  |  | Remove-Item -LiteralPath 'devscripts/quality/test_dev_loop_request_delivery.py' |
| `devscripts/rocketsim_dependency.py` |  |  |  | Remove-Item -LiteralPath 'devscripts/rocketsim_dependency.py' |
| `docs/changelog/2026-12-13-build-wait-review-issue-63de849ce95f.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-13-build-wait-review-issue-63de849ce95f.md' |
| `docs/changelog/2026-12-13-crouch-hitbox-anchor-modes.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-13-crouch-hitbox-anchor-modes.md' |
| `docs/changelog/2026-12-13-crouch-hitbox-implementation.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-13-crouch-hitbox-implementation.md' |
| `docs/changelog/2026-12-13-melee-npc-lua-planning.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-13-melee-npc-lua-planning.md' |
| `docs/changelog/2026-12-13-melee-npc-spec-update.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-13-melee-npc-spec-update.md' |
| `docs/changelog/2026-12-13-titlebar-x-close.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-13-titlebar-x-close.md' |
| `docs/changelog/2026-12-13/20261213-rocketsim-backend-integration-attempt.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-13/20261213-rocketsim-backend-integration-attempt.md' |
| `docs/changelog/2026-12-13/20261213-rocketsim-freeplay-handoff.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-13/20261213-rocketsim-freeplay-handoff.md' |
| `docs/changelog/2026-12-13/20261213_1632-rocket-league-diagnostic-evidence-report.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-13/20261213_1632-rocket-league-diagnostic-evidence-report.md' |
| `docs/changelog/2026-12-13/20261213_171128-npc-random-weapon-tdm-spec.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-13/20261213_171128-npc-random-weapon-tdm-spec.md' |
| `docs/changelog/2026-12-13/20261213_171631-juggernaut-horde-stale-damage-after-leave-issue-intake.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-13/20261213_171631-juggernaut-horde-stale-damage-after-leave-issue-intake.md' |
| `docs/changelog/2026-12-13/20261213_172200-wasp-swarm-project-gui-sound.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-13/20261213_172200-wasp-swarm-project-gui-sound.md' |
| `docs/changelog/2026-12-13/20261213_172645-juggernaut-arm-pose-trace.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-13/20261213_172645-juggernaut-arm-pose-trace.md' |
| `docs/changelog/2026-12-13/20261213_172751-inspect-client-leave-damage-queue-runtime-evidence.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-13/20261213_172751-inspect-client-leave-damage-queue-runtime-evidence.md' |
| `docs/changelog/2026-12-13/20261213_173500-juggernaut-arm-proof-contract.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-13/20261213_173500-juggernaut-arm-proof-contract.md' |
| `docs/changelog/2026-12-13/20261213_174147-define-gold-issue-proof-matrix-for-stale-damage-report.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-13/20261213_174147-define-gold-issue-proof-matrix-for-stale-damage-report.md' |
| `docs/changelog/2026-12-13/20261213_174424-track-stationary-avalanche-overlap-damage.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-13/20261213_174424-track-stationary-avalanche-overlap-damage.md' |
| `docs/changelog/2026-12-13/20261213_174500-live-luau-mode-catalog.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-13/20261213_174500-live-luau-mode-catalog.md' |
| `docs/changelog/2026-12-13/20261213_174914-propose-two-gate-avalanche-overlap-proof.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-13/20261213_174914-propose-two-gate-avalanche-overlap-proof.md' |
| `docs/changelog/2026-12-13/20261213_175200-universal-proof-issues-animation-matrix.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-13/20261213_175200-universal-proof-issues-animation-matrix.md' |
| `docs/changelog/2026-12-13/20261213_175943-damage-queue-two-gate-proof-plan.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-13/20261213_175943-damage-queue-two-gate-proof-plan.md' |
| `docs/changelog/2026-12-13/20261213_180500-lua-proof-gates-review.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-13/20261213_180500-lua-proof-gates-review.md' |
| `docs/changelog/2026-12-13/20261213_181000-ai-authored-live-lua-disaster-issue-tree.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-13/20261213_181000-ai-authored-live-lua-disaster-issue-tree.md' |
| `docs/changelog/2026-12-13/20261213_181200-animation-cold-agent-handoff-plan.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-13/20261213_181200-animation-cold-agent-handoff-plan.md' |
| `docs/changelog/2026-12-13/20261213_181223-record-durable-attempt-by-attempt-issue-learning.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-13/20261213_181223-record-durable-attempt-by-attempt-issue-learning.md' |
| `docs/changelog/2026-12-13/20261213_181414-add-user-reproduction-and-issue-intake-repro-rule.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-13/20261213_181414-add-user-reproduction-and-issue-intake-repro-rule.md' |
| `docs/changelog/2026-12-13/20261213_182200-tiered-cold-start-readiness.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-13/20261213_182200-tiered-cold-start-readiness.md' |
| `docs/evidence/20261213-wasp-swarm.md` |  |  |  | Remove-Item -LiteralPath 'docs/evidence/20261213-wasp-swarm.md' |
| `docs/handoffs/2026-12-13-ai-authored-live-lua-disaster-plan.md` |  |  |  | Remove-Item -LiteralPath 'docs/handoffs/2026-12-13-ai-authored-live-lua-disaster-plan.md' |
| `docs/handoffs/2026-12-13-melee-npc-luau-plan.md` |  |  |  | Remove-Item -LiteralPath 'docs/handoffs/2026-12-13-melee-npc-luau-plan.md' |
| `docs/handoffs/2026-12-13-npc-random-weapon-tdm-handoff.md` |  |  |  | Remove-Item -LiteralPath 'docs/handoffs/2026-12-13-npc-random-weapon-tdm-handoff.md' |
| `docs/handoffs/2026-12-13-rocketsim-freeplay-integration-handoff.md` |  |  |  | Remove-Item -LiteralPath 'docs/handoffs/2026-12-13-rocketsim-freeplay-integration-handoff.md' |
| `docs/issues/bug/20261213-avalanche-damage-must-detect-stationary-per-tick-issue-460f1bdcbd1f.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/bug/20261213-avalanche-damage-must-detect-stationary-per-tick-issue-460f1bdcbd1f.md' |
| `docs/issues/bug/20261213-avalanche-damage-must-detect-stationary-per-tick-issue-7cafde3c8d60.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/bug/20261213-avalanche-damage-must-detect-stationary-per-tick-issue-7cafde3c8d60.md' |
| `docs/issues/bug/20261213-mimita-titlebar-x-leaves-the-client-unresponsive-issue-3032d4b8fd2b.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/bug/20261213-mimita-titlebar-x-leaves-the-client-unresponsive-issue-3032d4b8fd2b.md' |
| `docs/issues/bug/20261213-mimita-titlebar-x-leaves-the-client-unresponsive-issue-c260b5d28396.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/bug/20261213-mimita-titlebar-x-leaves-the-client-unresponsive-issue-c260b5d28396.md' |
| `docs/issues/build-friction/20261213-wait-over-budget-exe-build-queue-at-build-pendin-issue-9ea889607a8b.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261213-wait-over-budget-exe-build-queue-at-build-pendin-issue-9ea889607a8b.md' |
| `docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-17965b2d87bb.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-17965b2d87bb.md' |
| `docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-1dae27e819ec.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-1dae27e819ec.md' |
| `docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-42bebac010a8.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-42bebac010a8.md' |
| `docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-63de849ce95f.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-63de849ce95f.md' |
| `docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-95541466378b.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-95541466378b.md' |
| `docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-c72b508fc0b7.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-c72b508fc0b7.md' |
| `docs/issues/capability/20261213-ai-authored-live-lua-disaster-from-in-game-reque-issue-fc2dadbf5bd3.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/capability/20261213-ai-authored-live-lua-disaster-from-in-game-reque-issue-fc2dadbf5bd3.md' |
| `docs/issues/capability/20261213-lua-authored-tdm-mode-with-per-npc-random-weapon-issue-2b0780a4d20c.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/capability/20261213-lua-authored-tdm-mode-with-per-npc-random-weapon-issue-2b0780a4d20c.md' |
| `docs/issues/capability/20261213-redesign-melee-and-lua-authored-npc-combat-behav-issue-b3d7a9a0efb8.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/capability/20261213-redesign-melee-and-lua-authored-npc-combat-behav-issue-b3d7a9a0efb8.md' |
| `docs/issues/improvement/20261213-add-three-crouch-hitbox-anchor-modes-and-jump-cr-issue-ca8250fd4846.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/improvement/20261213-add-three-crouch-hitbox-anchor-modes-and-jump-cr-issue-ca8250fd4846.md' |
| `docs/issues/improvement/20261213-create-menu-visible-project-name-input-and-categ-issue-277b35aae756.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/improvement/20261213-create-menu-visible-project-name-input-and-categ-issue-277b35aae756.md' |
| `docs/specs/gamemodes/npc-random-weapon-tdm.md` |  |  |  | Remove-Item -LiteralPath 'docs/specs/gamemodes/npc-random-weapon-tdm.md' |
| `docs/specs/vehicles/rocketsim-backend-integration.md` |  |  |  | Remove-Item -LiteralPath 'docs/specs/vehicles/rocketsim-backend-integration.md' |
| `rl-diagnostics.json` |  |  |  | Remove-Item -LiteralPath 'rl-diagnostics.json' |
| `rl-reference-comparison.json` |  |  |  | Remove-Item -LiteralPath 'rl-reference-comparison.json' |
| `rl-tests.json` |  |  |  | Remove-Item -LiteralPath 'rl-tests.json' |
| `src/network/script-sound-codes.h` |  |  |  | Remove-Item -LiteralPath 'src/network/script-sound-codes.h' |
| `src/physics/movement/crouch-capsule.h` |  |  |  | Remove-Item -LiteralPath 'src/physics/movement/crouch-capsule.h' |
| `src/vehicles/rocketsim-backend.cpp` |  |  |  | Remove-Item -LiteralPath 'src/vehicles/rocketsim-backend.cpp' |
| `src/vehicles/rocketsim-backend.h` |  |  |  | Remove-Item -LiteralPath 'src/vehicles/rocketsim-backend.h' |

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

- Owner: horde-backlog-repro-detail
- Focus: Horde session damage reproduction
- Files to check:
- What another agent should not redo:
- Next exact step:

# Automatic evidence

- Branch/base/final: codex/creative-studio / 93b972e721c248efcc3f9b45388acd380947eb82 / 93b972e721c248efcc3f9b45388acd380947eb82
- Git status: captured below
- Diff stat: captured below
- Build identity: {"dev_loop": {"build_authority": "dev-loop", "build_status": "pending", "latest_build_stale": true, "latest_successful_build": "2026-12-10T19:09:50.806543Z", "latest_successful_build_id": "2026-12-10T19:09:50.806543Z:7117261c493b95b5d3255eee43dee4138b86eacf104ef533b1a78e4899b05d8f", "latest_successful_source_generation": 20}, "game_current": {"build_mode": "debug", "code_hash": "c57eba2752885ce3529e48f408ac00d660413dd55e54d1b0fab738c54e672c6c", "dll": "build\\game\\generation-1206\\game-g1206.dll", "generation": 1206, "revision": "61915d3a2a70d7f61570540a01bdacde223ab65dc1ca9ac197d05322448d603a", "status": "ok"}, "game_ready": {"dll": "build\\game\\generation-1206\\game-g1206.dll", "generation": 1206, "published_utc": "2026-12-13T16:45:35.852Z", "revision": "61915d3a2a70d7f61570540a01bdacde223ab65dc1ca9ac197d05322448d603a", "status": "ready"}, "progress": {"elapsed_s": 265.015, "phase": "failed", "result": "failed", "updated_utc": "2026-12-11T01:22:39.881Z"}}
- Generation: 1206
- Artifact: build\game\generation-1206\game-g1206.dll
- Journal path: C:\mimita-v9\logs\2026-12-13\20261213_171855\server-01\events.jsonl
- Session ID: work-5fc0b25bbb5f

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
 M config/animations/settings.json
 M config/audio/music-settings.json
 M config/gamemodes/tdm.json
 M config/gui/create-menu.json
 M config/gui/my-creations-menu.json
 M config/hot-reload/packet-ledger.json
 M config/luau/capabilities.json
 M config/luau/mimita-api.luau
 m devscripts/blender-ai
 M devscripts/dev-loop.py
 M devscripts/dev-profiles/survive-core.json
 M devscripts/dev_loop/parallel_test_runs.py
 M devscripts/game_build_worker.py
 M devscripts/quality/test_dev_loop_watch.py
 M devscripts/quality/test_rl_regression_suite.py
 M docs/architecture/naming/canonical-names.md
 M docs/handoffs/cpp-static-gate-20261112.md
 M docs/issues/README.md
 M docs/issues/bug/20261121-dev-loop-daemon-is-alive-but-its-control-endpoin-issue-80dfb9ab9c5c.md
 M docs/issues/bug/20261205-walking-pose-stability-planted-idle-legs-and-phy-issue-7c963343e9bf.md
 M docs/issues/bug/20261208-existing-server-join-stalls-waiting-for-server-a-issue-91d829eed477.md
 M docs/issues/bug/20261213-make-hitfx-json-fields-documented-and-verifiably-issue-73e423aeeda7.md
 M docs/issues/build-friction/20261120-measure-every-dev-loop-wait-stage-and-reduce-avo-issue-7d3dcfd7433b.md
 M docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md
 M docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-b24f9f79794d.md
 M docs/issues/capability/20261120-rocket-league-mode-car-physics-and-car-based-mod-issue-e5a086b0a441.md
 M docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md
 M docs/issues/capability/20261204-rocket-league-mode-freeze-current-good-behavior--issue-52c98d955e08.md
 M docs/issues/capability/20261210-lua-first-game-architecture-rocket-league-creato-issue-495b31431059.md
 M docs/issues/capability/20261213-wasp-swarm-lua-disaster-project-browser-actions--issue-72fedaa9334b.md
 M docs/issues/improvement/20261120-issue-context-completeness-and-readiness-issue-3100aa7b5807.md
 M docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md
 M docs/issues/improvement/20261213-adopt-a-two-gate-issue-workflow-and-make-tdm-rev-issue-0eb35083fb73.md
 M docs/specs/animations/animation-editor.md
 M docs/specs/animations/animations.md
 M docs/specs/animations/blender-animation-authoring.md
 M docs/specs/dev-loop/dev-loop.md
 M docs/specs/gamemodes/gamemodes.md
 M docs/specs/gamemodes/supersmashbrosmelee.md
 M docs/specs/hotreload/live-editing-and-hot-reload-architecture.md
 M docs/specs/input/host-window-capability.md
 M docs/specs/mods/luau-api-reference.md
 M docs/specs/mods/luau-scripting.md
 M docs/specs/movement/movement.md
 M docs/specs/networking/networking.md
 M docs/specs/networking/visible-hit-volumes.md
 M docs/specs/npc-behavior/npc-behavior.md
 M docs/specs/vehicles/rocketsim-parity.md
 M docs/specs/weapons/melee/melee-weapons.md
 M docs/specs/weapons/melee/swordsword.md
 M docs/specs/weapons/weapons.md
 M src/debug/debug-visuals-scene.cpp
 M src/effects/effect-part.cpp
 M src/engine/engine-tick-camera.cpp
 M src/entities/player-avatar-animations.cpp
 M src/entities/player-avatar-animations.h
 M src/entities/player.cpp
 M src/gamemode/arena-ball.cpp
 M src/gamemode/disaster-package.cpp
 M src/gamemode/disaster-primitives.cpp
 M src/gui/gui-layout.cpp
 M src/gui/gui-main.cpp
 M src/gui/gui-main.h
 M src/host/host-runtime.cpp
 M src/host/host-runtime.h
 M src/luau/luau-script-host.cpp
 M src/main.cpp
 M src/network/multiplayer-tick.cpp
 M src/network/server-npcs.cpp
 M src/network/server-projectiles.cpp
 M src/physics/movement/actor-pair-collision.cpp
 M src/physics/movement/actor-pair-collision.h
 M src/physics/physical-entity.cpp
 M src/physics/physical-entity.h
 M src/physics/physics-mini.cpp
 M src/renderer/renderer.cpp
 M src/sim/simulate-tick.cpp
 M src/vehicles/vehicle-system.cpp
?? config/disasters/survive/wasp_swarm/
?? config/gui/create-3d-menu.json
?? config/gui/create-flow-menu.json
?? datetime
?? devscripts/quality/probe-titlebar-close.ps1
?? devscripts/quality/test_dev_loop_request_delivery.py
?? devscripts/rocketsim_dependency.py
?? docs/changelog/2026-12-13-build-wait-review-issue-63de849ce95f.md
?? docs/changelog/2026-12-13-crouch-hitbox-anchor-modes.md
?? docs/changelog/2026-12-13-crouch-hitbox-implementation.md
?? docs/changelog/2026-12-13-melee-npc-lua-planning.md
?? docs/changelog/2026-12-13-melee-npc-spec-update.md
?? docs/changelog/2026-12-13-titlebar-x-close.md
?? docs/changelog/2026-12-13/20261213-rocketsim-backend-integration-attempt.md
?? docs/changelog/2026-12-13/20261213-rocketsim-freeplay-handoff.md
?? docs/changelog/2026-12-13/20261213_1632-rocket-league-diagnostic-evidence-report.md
?? docs/changelog/2026-12-13/20261213_171128-npc-random-weapon-tdm-spec.md
?? docs/changelog/2026-12-13/20261213_171631-juggernaut-horde-stale-damage-after-leave-issue-intake.md
?? docs/changelog/2026-12-13/20261213_172200-wasp-swarm-project-gui-sound.md
?? docs/changelog/2026-12-13/20261213_172645-juggernaut-arm-pose-trace.md
?? docs/changelog/2026-12-13/20261213_172751-inspect-client-leave-damage-queue-runtime-evidence.md
?? docs/changelog/2026-12-13/20261213_173500-juggernaut-arm-proof-contract.md
?? docs/changelog/2026-12-13/20261213_174147-define-gold-issue-proof-matrix-for-stale-damage-report.md
?? docs/changelog/2026-12-13/20261213_174424-track-stationary-avalanche-overlap-damage.md
?? docs/changelog/2026-12-13/20261213_174500-live-luau-mode-catalog.md
?? docs/changelog/2026-12-13/20261213_174914-propose-two-gate-avalanche-overlap-proof.md
?? docs/changelog/2026-12-13/20261213_175200-universal-proof-issues-animation-matrix.md
?? docs/changelog/2026-12-13/20261213_175943-damage-queue-two-gate-proof-plan.md
?? docs/changelog/2026-12-13/20261213_180500-lua-proof-gates-review.md
?? docs/changelog/2026-12-13/20261213_181000-ai-authored-live-lua-disaster-issue-tree.md
?? docs/changelog/2026-12-13/20261213_181200-animation-cold-agent-handoff-plan.md
?? docs/changelog/2026-12-13/20261213_181223-record-durable-attempt-by-attempt-issue-learning.md
?? docs/changelog/2026-12-13/20261213_181414-add-user-reproduction-and-issue-intake-repro-rule.md
?? docs/changelog/2026-12-13/20261213_182200-tiered-cold-start-readiness.md
?? docs/evidence/20261213-wasp-swarm.md
?? docs/handoffs/2026-12-13-ai-authored-live-lua-disaster-plan.md
?? docs/handoffs/2026-12-13-melee-npc-luau-plan.md
?? docs/handoffs/2026-12-13-npc-random-weapon-tdm-handoff.md
?? docs/handoffs/2026-12-13-rocketsim-freeplay-integration-handoff.md
?? docs/issues/bug/20261213-avalanche-damage-must-detect-stationary-per-tick-issue-460f1bdcbd1f.md
?? docs/issues/bug/20261213-avalanche-damage-must-detect-stationary-per-tick-issue-7cafde3c8d60.md
?? docs/issues/bug/20261213-mimita-titlebar-x-leaves-the-client-unresponsive-issue-3032d4b8fd2b.md
?? docs/issues/bug/20261213-mimita-titlebar-x-leaves-the-client-unresponsive-issue-c260b5d28396.md
?? docs/issues/build-friction/20261213-wait-over-budget-exe-build-queue-at-build-pendin-issue-9ea889607a8b.md
?? docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-17965b2d87bb.md
?? docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-1dae27e819ec.md
?? docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-42bebac010a8.md
?? docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-63de849ce95f.md
?? docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-95541466378b.md
?? docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-c72b508fc0b7.md
?? docs/issues/capability/20261213-ai-authored-live-lua-disaster-from-in-game-reque-issue-fc2dadbf5bd3.md
?? docs/issues/capability/20261213-lua-authored-tdm-mode-with-per-npc-random-weapon-issue-2b0780a4d20c.md
?? docs/issues/capability/20261213-redesign-melee-and-lua-authored-npc-combat-behav-issue-b3d7a9a0efb8.md
?? docs/issues/improvement/20261213-add-three-crouch-hitbox-anchor-modes-and-jump-cr-issue-ca8250fd4846.md
?? docs/issues/improvement/20261213-create-menu-visible-project-name-input-and-categ-issue-277b35aae756.md
?? docs/specs/gamemodes/npc-random-weapon-tdm.md
?? docs/specs/vehicles/rocketsim-backend-integration.md
?? rl-diagnostics.json
?? rl-reference-comparison.json
?? rl-tests.json
?? src/network/script-sound-codes.h
?? src/physics/movement/crouch-capsule.h
?? src/vehicles/rocketsim-backend.cpp
?? src/vehicles/rocketsim-backend.h
```

## Captured diff stat

```text
config/accounts/default.json                       |   8 +-
 config/analytics.json                              |   2 +-
 config/animations/settings.json                    |   2 +
 config/audio/music-settings.json                   |   2 +-
 config/gamemodes/tdm.json                          |   1 +
 config/gui/create-menu.json                        |  57 ++--
 config/gui/my-creations-menu.json                  |  41 +++
 config/hot-reload/packet-ledger.json               | 200 ++++++-------
 config/luau/capabilities.json                      |  61 ++++
 config/luau/mimita-api.luau                        |   8 +
 devscripts/blender-ai                              |   0
 devscripts/dev-loop.py                             |   7 +
 devscripts/dev-profiles/survive-core.json          |   1 +
 devscripts/dev_loop/parallel_test_runs.py          |   9 +
 devscripts/game_build_worker.py                    |  65 ++++-
 devscripts/quality/test_dev_loop_watch.py          |  23 ++
 devscripts/quality/test_rl_regression_suite.py     |   4 +-
 docs/architecture/naming/canonical-names.md        |   4 +
 docs/handoffs/cpp-static-gate-20261112.md          |  32 +-
 docs/issues/README.md                              |  40 ++-
 ...e-but-its-control-endpoin-issue-80dfb9ab9c5c.md |  12 +
 ...planted-idle-legs-and-phy-issue-7c963343e9bf.md | 111 +++++++
 ...alls-waiting-for-server-a-issue-91d829eed477.md | 116 ++++++++
 ...documented-and-verifiably-issue-73e423aeeda7.md |  11 +
 ...wait-stage-and-reduce-avo-issue-7d3dcfd7433b.md |   6 +
 ...kes-dispatch-late-codex-p-issue-84c584957e65.md |  17 ++
 ...e-dll-build-at-game-build-issue-b24f9f79794d.md |  12 +
 ...physics-and-car-based-mod-issue-e5a086b0a441.md | 323 +++++++++++++++++++++
 ...onsters-worlds-economy-ch-issue-f671d8d149fd.md |  30 ++
 ...ze-current-good-behavior--issue-52c98d955e08.md |   6 +
 ...ture-rocket-league-creato-issue-495b31431059.md |  34 +++
 ...-project-browser-actions--issue-72fedaa9334b.md | 188 ++++++++++++
 ...ompleteness-and-readiness-issue-3100aa7b5807.md |  14 +
 ...uild-stage-and-investigat-issue-136d4553ff92.md |   6 +
 ...workflow-and-make-tdm-rev-issue-0eb35083fb73.md | 117 ++++++++
 docs/specs/animations/animation-editor.md          |  43 ++-
 docs/specs/animations/animations.md                |   4 +
 .../animations/blender-animation-authoring.md      |  15 +-
 docs/specs/dev-loop/dev-loop.md                    |  25 ++
 docs/specs/gamemodes/gamemodes.md                  |   1 +
 docs/specs/gamemodes/supersmashbrosmelee.md        |  34 ++-
 .../live-editing-and-hot-reload-architecture.md    |  26 ++
 docs/specs/input/host-window-capability.md         |  89 ++++++
 docs/specs/mods/luau-api-reference.md              |  32 ++
 docs/specs/mods/luau-scripting.md                  |  38 +++
 docs/specs/movement/movement.md                    | 111 +++++++
 docs/specs/networking/networking.md                |  19 ++
 docs/specs/networking/visible-hit-volumes.md       |   5 +-
 docs/specs/npc-behavior/npc-behavior.md            | 155 ++++++----
 docs/specs/vehicles/rocketsim-parity.md            |   1 +
 docs/specs/weapons/melee/melee-weapons.md          |  39 +++
 docs/specs/weapons/melee/swordsword.md             | 171 ++++++++---
 docs/specs/weapons/weapons.md                      |  13 +
 src/debug/debug-visuals-scene.cpp                  |   8 +-
 src/effects/effect-part.cpp                        |   4 +-
 src/engine/engine-tick-camera.cpp                  |   4 +-
 src/entities/player-avatar-animations.cpp          |   6 +
 src/entities/player-avatar-animations.h            |   2 +
 src/entities/player.cpp                            |  25 +-
 src/gamemode/arena-ball.cpp                        |   3 +
 src/gamemode/disaster-package.cpp                  |   2 +-
 src/gamemode/disaster-primitives.cpp               |   3 +-
 src/gui/gui-layout.cpp                             |  24 ++
 src/gui/gui-main.cpp                               | 253 +++++++++++++++-
 src/gui/gui-main.h                                 |   2 +
 src/host/host-runtime.cpp                          |  56 ++++
 src/host/host-runtime.h                            |   6 +
 src/luau/luau-script-host.cpp                      | 178 ++++++++++++
 src/main.cpp                                       |  51 ++++
 src/network/multiplayer-tick.cpp                   |  19 +-
 src/network/server-npcs.cpp                        |  12 +
 src/network/server-projectiles.cpp                 |  94 ++++--
 src/physics/movement/actor-pair-collision.cpp      |  18 +-
 src/physics/movement/actor-pair-collision.h        |   9 +-
 src/physics/physical-entity.cpp                    |  10 +-
 src/physics/physical-entity.h                      |   3 +
 src/physics/physics-mini.cpp                       |  31 ++
 src/renderer/renderer.cpp                          |  10 +
 src/sim/simulate-tick.cpp                          |  50 +++-
 src/vehicles/vehicle-system.cpp                    | 316 ++++++++++++++++++++
 80 files changed, 3248 insertions(+), 342 deletions(-)
```

## Captured changed paths

```text
M	config/accounts/default.json
M	config/analytics.json
M	config/animations/settings.json
M	config/audio/music-settings.json
M	config/gamemodes/tdm.json
M	config/gui/create-menu.json
M	config/gui/my-creations-menu.json
M	config/hot-reload/packet-ledger.json
M	config/luau/capabilities.json
M	config/luau/mimita-api.luau
M	devscripts/blender-ai
M	devscripts/dev-loop.py
M	devscripts/dev-profiles/survive-core.json
M	devscripts/dev_loop/parallel_test_runs.py
M	devscripts/game_build_worker.py
M	devscripts/quality/test_dev_loop_watch.py
M	devscripts/quality/test_rl_regression_suite.py
M	docs/architecture/naming/canonical-names.md
M	docs/handoffs/cpp-static-gate-20261112.md
M	docs/issues/README.md
M	docs/issues/bug/20261121-dev-loop-daemon-is-alive-but-its-control-endpoin-issue-80dfb9ab9c5c.md
M	docs/issues/bug/20261205-walking-pose-stability-planted-idle-legs-and-phy-issue-7c963343e9bf.md
M	docs/issues/bug/20261208-existing-server-join-stalls-waiting-for-server-a-issue-91d829eed477.md
M	docs/issues/bug/20261213-make-hitfx-json-fields-documented-and-verifiably-issue-73e423aeeda7.md
M	docs/issues/build-friction/20261120-measure-every-dev-loop-wait-stage-and-reduce-avo-issue-7d3dcfd7433b.md
M	docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md
M	docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-b24f9f79794d.md
M	docs/issues/capability/20261120-rocket-league-mode-car-physics-and-car-based-mod-issue-e5a086b0a441.md
M	docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md
M	docs/issues/capability/20261204-rocket-league-mode-freeze-current-good-behavior--issue-52c98d955e08.md
M	docs/issues/capability/20261210-lua-first-game-architecture-rocket-league-creato-issue-495b31431059.md
M	docs/issues/capability/20261213-wasp-swarm-lua-disaster-project-browser-actions--issue-72fedaa9334b.md
M	docs/issues/improvement/20261120-issue-context-completeness-and-readiness-issue-3100aa7b5807.md
M	docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md
M	docs/issues/improvement/20261213-adopt-a-two-gate-issue-workflow-and-make-tdm-rev-issue-0eb35083fb73.md
M	docs/specs/animations/animation-editor.md
M	docs/specs/animations/animations.md
M	docs/specs/animations/blender-animation-authoring.md
M	docs/specs/dev-loop/dev-loop.md
M	docs/specs/gamemodes/gamemodes.md
M	docs/specs/gamemodes/supersmashbrosmelee.md
M	docs/specs/hotreload/live-editing-and-hot-reload-architecture.md
M	docs/specs/input/host-window-capability.md
M	docs/specs/mods/luau-api-reference.md
M	docs/specs/mods/luau-scripting.md
M	docs/specs/movement/movement.md
M	docs/specs/networking/networking.md
M	docs/specs/networking/visible-hit-volumes.md
M	docs/specs/npc-behavior/npc-behavior.md
M	docs/specs/vehicles/rocketsim-parity.md
M	docs/specs/weapons/melee/melee-weapons.md
M	docs/specs/weapons/melee/swordsword.md
M	docs/specs/weapons/weapons.md
M	src/debug/debug-visuals-scene.cpp
M	src/effects/effect-part.cpp
M	src/engine/engine-tick-camera.cpp
M	src/entities/player-avatar-animations.cpp
M	src/entities/player-avatar-animations.h
M	src/entities/player.cpp
M	src/gamemode/arena-ball.cpp
M	src/gamemode/disaster-package.cpp
M	src/gamemode/disaster-primitives.cpp
M	src/gui/gui-layout.cpp
M	src/gui/gui-main.cpp
M	src/gui/gui-main.h
M	src/host/host-runtime.cpp
M	src/host/host-runtime.h
M	src/luau/luau-script-host.cpp
M	src/main.cpp
M	src/network/multiplayer-tick.cpp
M	src/network/server-npcs.cpp
M	src/network/server-projectiles.cpp
M	src/physics/movement/actor-pair-collision.cpp
M	src/physics/movement/actor-pair-collision.h
M	src/physics/physical-entity.cpp
M	src/physics/physical-entity.h
M	src/physics/physics-mini.cpp
M	src/renderer/renderer.cpp
M	src/sim/simulate-tick.cpp
M	src/vehicles/vehicle-system.cpp
```

## Captured build identity

```json
{
  "dev_loop": {
    "build_authority": "dev-loop",
    "build_status": "pending",
    "latest_build_stale": true,
    "latest_successful_build": "2026-12-10T19:09:50.806543Z",
    "latest_successful_build_id": "2026-12-10T19:09:50.806543Z:7117261c493b95b5d3255eee43dee4138b86eacf104ef533b1a78e4899b05d8f",
    "latest_successful_source_generation": 20
  },
  "game_current": {
    "build_mode": "debug",
    "code_hash": "c57eba2752885ce3529e48f408ac00d660413dd55e54d1b0fab738c54e672c6c",
    "dll": "build\\game\\generation-1206\\game-g1206.dll",
    "generation": 1206,
    "revision": "61915d3a2a70d7f61570540a01bdacde223ab65dc1ca9ac197d05322448d603a",
    "status": "ok"
  },
  "game_ready": {
    "dll": "build\\game\\generation-1206\\game-g1206.dll",
    "generation": 1206,
    "published_utc": "2026-12-13T16:45:35.852Z",
    "revision": "61915d3a2a70d7f61570540a01bdacde223ab65dc1ca9ac197d05322448d603a",
    "status": "ready"
  },
  "progress": {
    "elapsed_s": 265.015,
    "phase": "failed",
    "result": "failed",
    "updated_utc": "2026-12-11T01:22:39.881Z"
  }
}
```
