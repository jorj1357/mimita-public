// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Propose two-gate Avalanche overlap proof

# Task

- Task ID: session-20261213-174904
- Session ID: session-20261213-174904
- Owner: avalanche-proof-workflow
- Focus: Two-gate proof proposal for stationary Avalanche overlap
- Summary: Appended a detailed objective Gate 1 and human Gate 2 evidence proposal to issue-460f1bdcbd1f, including live stationary/outside/entry/exit controls, causal diagnostics, independent health checks, mutation checks, regressions, and evidence limits. No implementation or runtime proof was performed.
- Status: PROPOSAL RECORDED; implementation and runtime proof pending
- Date, time, timezone: 2026-12-13T17:49:11+00:00
- Branch: codex/creative-studio
- Base commit: 93b972e721c248efcc3f9b45388acd380947eb82
- Final commit: 93b972e721c248efcc3f9b45388acd380947eb82

# Pre-existing changes

- Exact status output:
- Files not created or modified by this session:

# Requested behavior

# Decision record (required for every source or config change)

Repeat this block once per change. A source or config change with no rejected
alternative or no falsifiable check is incomplete.

## Change: Append a two-gate evidence proposal to the Avalanche overlap issue
- Problem and observed evidence (run/issue link): The user asked for a workflow to build high confidence that stationary Avalanche overlap damage works. Issue `issue-460f1bdcbd1f` records the reported failure; no reproduction or runtime proof exists yet.
- Options considered:
  1. Leave the issue with only broad acceptance criteria - rejected because acceptance would remain too vague to distinguish missing diagnostics from a behavior regression.
  2. Append a concrete two-gate proposal to the existing issue discussion - chosen.
- Why this option: It makes the proof expectation reviewable while preserving the issue's exact user report and leaving implementation decisions until the real owners and event call sites are traced.
- Falsifiable check (event or metric that proves it worked): The issue discussion contains Gate 1 live scenarios/assertions/mutations/regressions and Gate 2 human gameplay review; no implementation or runtime result is claimed by this proposal.
- Rollback: Append a superseding correction to the same issue discussion if the proposed criteria are rejected; do not erase the original report or proposal.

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
| `docs/architecture/naming/canonical-names.md` |  |  |  | git checkout -- docs/architecture/naming/canonical-names.md |
| `docs/issues/README.md` |  |  |  | git checkout -- docs/issues/README.md |
| `docs/issues/bug/20261121-dev-loop-daemon-is-alive-but-its-control-endpoin-issue-80dfb9ab9c5c.md` |  |  |  | git checkout -- docs/issues/bug/20261121-dev-loop-daemon-is-alive-but-its-control-endpoin-issue-80dfb9ab9c5c.md |
| `docs/issues/bug/20261205-walking-pose-stability-planted-idle-legs-and-phy-issue-7c963343e9bf.md` |  |  |  | git checkout -- docs/issues/bug/20261205-walking-pose-stability-planted-idle-legs-and-phy-issue-7c963343e9bf.md |
| `docs/issues/bug/20261208-existing-server-join-stalls-waiting-for-server-a-issue-91d829eed477.md` |  |  |  | git checkout -- docs/issues/bug/20261208-existing-server-join-stalls-waiting-for-server-a-issue-91d829eed477.md |
| `docs/issues/bug/20261213-make-hitfx-json-fields-documented-and-verifiably-issue-73e423aeeda7.md` |  |  |  | git checkout -- docs/issues/bug/20261213-make-hitfx-json-fields-documented-and-verifiably-issue-73e423aeeda7.md |
| `docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md` |  |  |  | git checkout -- docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md |
| `docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-b24f9f79794d.md` |  |  |  | git checkout -- docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-b24f9f79794d.md |
| `docs/issues/capability/20261120-rocket-league-mode-car-physics-and-car-based-mod-issue-e5a086b0a441.md` |  |  |  | git checkout -- docs/issues/capability/20261120-rocket-league-mode-car-physics-and-car-based-mod-issue-e5a086b0a441.md |
| `docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md` |  |  |  | git checkout -- docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md |
| `docs/issues/capability/20261210-lua-first-game-architecture-rocket-league-creato-issue-495b31431059.md` |  |  |  | git checkout -- docs/issues/capability/20261210-lua-first-game-architecture-rocket-league-creato-issue-495b31431059.md |
| `docs/issues/capability/20261213-wasp-swarm-lua-disaster-project-browser-actions--issue-72fedaa9334b.md` |  |  |  | git checkout -- docs/issues/capability/20261213-wasp-swarm-lua-disaster-project-browser-actions--issue-72fedaa9334b.md |
| `docs/issues/improvement/20261120-issue-context-completeness-and-readiness-issue-3100aa7b5807.md` |  |  |  | git checkout -- docs/issues/improvement/20261120-issue-context-completeness-and-readiness-issue-3100aa7b5807.md |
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
| `src/luau/luau-script-host.cpp` |  |  |  | git checkout -- src/luau/luau-script-host.cpp |
| `src/main.cpp` |  |  |  | git checkout -- src/main.cpp |
| `src/network/multiplayer-tick.cpp` |  |  |  | git checkout -- src/network/multiplayer-tick.cpp |
| `src/network/server-npcs.cpp` |  |  |  | git checkout -- src/network/server-npcs.cpp |
| `src/network/server-projectiles.cpp` |  |  |  | git checkout -- src/network/server-projectiles.cpp |
| `src/physics/movement/actor-pair-collision.cpp` |  |  |  | git checkout -- src/physics/movement/actor-pair-collision.cpp |
| `src/physics/movement/actor-pair-collision.h` |  |  |  | git checkout -- src/physics/movement/actor-pair-collision.h |
| `src/physics/physical-entity.cpp` |  |  |  | git checkout -- src/physics/physical-entity.cpp |
| `src/physics/physical-entity.h` |  |  |  | git checkout -- src/physics/physical-entity.h |
| `src/renderer/renderer.cpp` |  |  |  | git checkout -- src/renderer/renderer.cpp |
| `src/sim/simulate-tick.cpp` |  |  |  | git checkout -- src/sim/simulate-tick.cpp |
| `src/vehicles/vehicle-system.cpp` |  |  |  | git checkout -- src/vehicles/vehicle-system.cpp |
| `config/disasters/survive/wasp_swarm/` |  |  |  | Remove-Item -LiteralPath 'config/disasters/survive/wasp_swarm/' |
| `config/gui/create-3d-menu.json` |  |  |  | Remove-Item -LiteralPath 'config/gui/create-3d-menu.json' |
| `config/gui/create-flow-menu.json` |  |  |  | Remove-Item -LiteralPath 'config/gui/create-flow-menu.json' |
| `datetime` |  |  |  | Remove-Item -LiteralPath 'datetime' |
| `devscripts/quality/test_dev_loop_request_delivery.py` |  |  |  | Remove-Item -LiteralPath 'devscripts/quality/test_dev_loop_request_delivery.py' |
| `devscripts/rocketsim_dependency.py` |  |  |  | Remove-Item -LiteralPath 'devscripts/rocketsim_dependency.py' |
| `docs/changelog/2026-12-13-build-wait-review-issue-63de849ce95f.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-13-build-wait-review-issue-63de849ce95f.md' |
| `docs/changelog/2026-12-13-crouch-hitbox-anchor-modes.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-13-crouch-hitbox-anchor-modes.md' |
| `docs/changelog/2026-12-13-melee-npc-lua-planning.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-13-melee-npc-lua-planning.md' |
| `docs/changelog/2026-12-13-melee-npc-spec-update.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-13-melee-npc-spec-update.md' |
| `docs/changelog/2026-12-13/20261213-rocketsim-backend-integration-attempt.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-13/20261213-rocketsim-backend-integration-attempt.md' |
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
| `docs/changelog/2026-12-13/20261213_180500-lua-proof-gates-review.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-13/20261213_180500-lua-proof-gates-review.md' |
| `docs/evidence/20261213-wasp-swarm.md` |  |  |  | Remove-Item -LiteralPath 'docs/evidence/20261213-wasp-swarm.md' |
| `docs/handoffs/2026-12-13-melee-npc-luau-plan.md` |  |  |  | Remove-Item -LiteralPath 'docs/handoffs/2026-12-13-melee-npc-luau-plan.md' |
| `docs/handoffs/2026-12-13-npc-random-weapon-tdm-handoff.md` |  |  |  | Remove-Item -LiteralPath 'docs/handoffs/2026-12-13-npc-random-weapon-tdm-handoff.md' |
| `docs/issues/bug/20261213-avalanche-damage-must-detect-stationary-per-tick-issue-460f1bdcbd1f.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/bug/20261213-avalanche-damage-must-detect-stationary-per-tick-issue-460f1bdcbd1f.md' |
| `docs/issues/bug/20261213-avalanche-damage-must-detect-stationary-per-tick-issue-7cafde3c8d60.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/bug/20261213-avalanche-damage-must-detect-stationary-per-tick-issue-7cafde3c8d60.md' |
| `docs/issues/bug/20261213-mimita-titlebar-x-leaves-the-client-unresponsive-issue-3032d4b8fd2b.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/bug/20261213-mimita-titlebar-x-leaves-the-client-unresponsive-issue-3032d4b8fd2b.md' |
| `docs/issues/bug/20261213-mimita-titlebar-x-leaves-the-client-unresponsive-issue-c260b5d28396.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/bug/20261213-mimita-titlebar-x-leaves-the-client-unresponsive-issue-c260b5d28396.md' |
| `docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-17965b2d87bb.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-17965b2d87bb.md' |
| `docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-1dae27e819ec.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-1dae27e819ec.md' |
| `docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-42bebac010a8.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-42bebac010a8.md' |
| `docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-63de849ce95f.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-63de849ce95f.md' |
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

- Owner: avalanche-proof-workflow
- Focus: Two-gate proof proposal for stationary Avalanche overlap
- Files to check:
- What another agent should not redo:
- Next exact step:

# Automatic evidence

- Branch/base/final: codex/creative-studio / 93b972e721c248efcc3f9b45388acd380947eb82 / 93b972e721c248efcc3f9b45388acd380947eb82
- Git status: captured below
- Diff stat: captured below
- Build identity: {"dev_loop": {"build_authority": "dev-loop", "build_status": "published_stale", "latest_build_stale": true, "latest_successful_build": "2026-12-10T19:09:50.806543Z", "latest_successful_build_id": "2026-12-10T19:09:50.806543Z:7117261c493b95b5d3255eee43dee4138b86eacf104ef533b1a78e4899b05d8f", "latest_successful_source_generation": 20}, "game_current": {"build_mode": "debug", "code_hash": "c57eba2752885ce3529e48f408ac00d660413dd55e54d1b0fab738c54e672c6c", "dll": "build\\game\\generation-1206\\game-g1206.dll", "generation": 1206, "revision": "61915d3a2a70d7f61570540a01bdacde223ab65dc1ca9ac197d05322448d603a", "status": "ok"}, "game_ready": {"dll": "build\\game\\generation-1206\\game-g1206.dll", "generation": 1206, "published_utc": "2026-12-13T16:45:35.852Z", "revision": "61915d3a2a70d7f61570540a01bdacde223ab65dc1ca9ac197d05322448d603a", "status": "ready"}, "progress": {"elapsed_s": 265.015, "phase": "failed", "result": "failed", "updated_utc": "2026-12-11T01:22:39.881Z"}}
- Generation: 1206
- Artifact: build\game\generation-1206\game-g1206.dll
- Journal path: C:\mimita-v9\logs\2026-12-13\20261213_174159\server-01\events.jsonl
- Session ID: session-20261213-174904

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
 M docs/architecture/naming/canonical-names.md
 M docs/issues/README.md
 M docs/issues/bug/20261121-dev-loop-daemon-is-alive-but-its-control-endpoin-issue-80dfb9ab9c5c.md
 M docs/issues/bug/20261205-walking-pose-stability-planted-idle-legs-and-phy-issue-7c963343e9bf.md
 M docs/issues/bug/20261208-existing-server-join-stalls-waiting-for-server-a-issue-91d829eed477.md
 M docs/issues/bug/20261213-make-hitfx-json-fields-documented-and-verifiably-issue-73e423aeeda7.md
 M docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md
 M docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-b24f9f79794d.md
 M docs/issues/capability/20261120-rocket-league-mode-car-physics-and-car-based-mod-issue-e5a086b0a441.md
 M docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md
 M docs/issues/capability/20261210-lua-first-game-architecture-rocket-league-creato-issue-495b31431059.md
 M docs/issues/capability/20261213-wasp-swarm-lua-disaster-project-browser-actions--issue-72fedaa9334b.md
 M docs/issues/improvement/20261120-issue-context-completeness-and-readiness-issue-3100aa7b5807.md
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
 M src/engine/whole-game-entry.cpp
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
 M src/luau/luau-script-host.cpp
 M src/main.cpp
 M src/network/multiplayer-tick.cpp
 M src/network/server-npcs.cpp
 M src/network/server-projectiles.cpp
 M src/physics/movement/actor-pair-collision.cpp
 M src/physics/movement/actor-pair-collision.h
 M src/physics/physical-entity.cpp
 M src/physics/physical-entity.h
 M src/renderer/renderer.cpp
 M src/sim/simulate-tick.cpp
 M src/vehicles/vehicle-system.cpp
?? config/disasters/survive/wasp_swarm/
?? config/gui/create-3d-menu.json
?? config/gui/create-flow-menu.json
?? datetime
?? devscripts/quality/test_dev_loop_request_delivery.py
?? devscripts/rocketsim_dependency.py
?? docs/changelog/2026-12-13-build-wait-review-issue-63de849ce95f.md
?? docs/changelog/2026-12-13-crouch-hitbox-anchor-modes.md
?? docs/changelog/2026-12-13-melee-npc-lua-planning.md
?? docs/changelog/2026-12-13-melee-npc-spec-update.md
?? docs/changelog/2026-12-13/20261213-rocketsim-backend-integration-attempt.md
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
?? docs/changelog/2026-12-13/20261213_180500-lua-proof-gates-review.md
?? docs/evidence/20261213-wasp-swarm.md
?? docs/handoffs/2026-12-13-melee-npc-luau-plan.md
?? docs/handoffs/2026-12-13-npc-random-weapon-tdm-handoff.md
?? docs/issues/bug/20261213-avalanche-damage-must-detect-stationary-per-tick-issue-460f1bdcbd1f.md
?? docs/issues/bug/20261213-avalanche-damage-must-detect-stationary-per-tick-issue-7cafde3c8d60.md
?? docs/issues/bug/20261213-mimita-titlebar-x-leaves-the-client-unresponsive-issue-3032d4b8fd2b.md
?? docs/issues/bug/20261213-mimita-titlebar-x-leaves-the-client-unresponsive-issue-c260b5d28396.md
?? docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-17965b2d87bb.md
?? docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-1dae27e819ec.md
?? docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-42bebac010a8.md
?? docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-63de849ce95f.md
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
 docs/architecture/naming/canonical-names.md        |   4 +
 docs/issues/README.md                              |  30 +-
 ...e-but-its-control-endpoin-issue-80dfb9ab9c5c.md |   6 +
 ...planted-idle-legs-and-phy-issue-7c963343e9bf.md |  75 +++++
 ...alls-waiting-for-server-a-issue-91d829eed477.md |  27 ++
 ...documented-and-verifiably-issue-73e423aeeda7.md |  11 +
 ...kes-dispatch-late-codex-p-issue-84c584957e65.md |  17 ++
 ...e-dll-build-at-game-build-issue-b24f9f79794d.md |  12 +
 ...physics-and-car-based-mod-issue-e5a086b0a441.md | 254 +++++++++++++++++
 ...onsters-worlds-economy-ch-issue-f671d8d149fd.md |  24 ++
 ...ture-rocket-league-creato-issue-495b31431059.md |  34 +++
 ...-project-browser-actions--issue-72fedaa9334b.md | 188 ++++++++++++
 ...ompleteness-and-readiness-issue-3100aa7b5807.md |  14 +
 ...workflow-and-make-tdm-rev-issue-0eb35083fb73.md |  44 +++
 docs/specs/animations/animation-editor.md          |  43 ++-
 docs/specs/animations/animations.md                |   4 +
 .../animations/blender-animation-authoring.md      |  15 +-
 docs/specs/dev-loop/dev-loop.md                    |  22 ++
 docs/specs/gamemodes/gamemodes.md                  |   1 +
 docs/specs/gamemodes/supersmashbrosmelee.md        |  34 ++-
 .../live-editing-and-hot-reload-architecture.md    |  26 ++
 docs/specs/input/host-window-capability.md         |  45 +++
 docs/specs/mods/luau-api-reference.md              |  32 +++
 docs/specs/mods/luau-scripting.md                  |  38 +++
 docs/specs/movement/movement.md                    |  76 +++++
 docs/specs/networking/networking.md                |  19 ++
 docs/specs/networking/visible-hit-volumes.md       |   5 +-
 docs/specs/npc-behavior/npc-behavior.md            | 155 ++++++----
 docs/specs/vehicles/rocketsim-parity.md            |   1 +
 docs/specs/weapons/melee/melee-weapons.md          |  39 +++
 docs/specs/weapons/melee/swordsword.md             | 171 ++++++++---
 docs/specs/weapons/weapons.md                      |  13 +
 src/debug/debug-visuals-scene.cpp                  |   5 +-
 src/effects/effect-part.cpp                        |   4 +-
 src/engine/engine-tick-camera.cpp                  |   4 +-
 src/entities/player-avatar-animations.cpp          |   5 +
 src/entities/player-avatar-animations.h            |   2 +
 src/entities/player.cpp                            |  21 +-
 src/gamemode/arena-ball.cpp                        |   3 +
 src/gamemode/disaster-package.cpp                  |   2 +-
 src/gamemode/disaster-primitives.cpp               |   3 +-
 src/gui/gui-layout.cpp                             |  24 ++
 src/gui/gui-main.cpp                               | 253 ++++++++++++++++-
 src/gui/gui-main.h                                 |   2 +
 src/host/host-runtime.cpp                          |  53 ++++
 src/luau/luau-script-host.cpp                      | 178 ++++++++++++
 src/main.cpp                                       |  45 +++
 src/network/multiplayer-tick.cpp                   |  19 +-
 src/network/server-npcs.cpp                        |   7 +
 src/network/server-projectiles.cpp                 |  74 +++--
 src/physics/movement/actor-pair-collision.cpp      |  16 +-
 src/physics/movement/actor-pair-collision.h        |   8 +-
 src/physics/physical-entity.cpp                    |  10 +-
 src/physics/physical-entity.h                      |   3 +
 src/renderer/renderer.cpp                          |  14 +
 src/sim/simulate-tick.cpp                          |  35 ++-
 src/vehicles/vehicle-system.cpp                    | 316 +++++++++++++++++++++
 72 files changed, 2720 insertions(+), 329 deletions(-)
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
M	docs/architecture/naming/canonical-names.md
M	docs/issues/README.md
M	docs/issues/bug/20261121-dev-loop-daemon-is-alive-but-its-control-endpoin-issue-80dfb9ab9c5c.md
M	docs/issues/bug/20261205-walking-pose-stability-planted-idle-legs-and-phy-issue-7c963343e9bf.md
M	docs/issues/bug/20261208-existing-server-join-stalls-waiting-for-server-a-issue-91d829eed477.md
M	docs/issues/bug/20261213-make-hitfx-json-fields-documented-and-verifiably-issue-73e423aeeda7.md
M	docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md
M	docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-b24f9f79794d.md
M	docs/issues/capability/20261120-rocket-league-mode-car-physics-and-car-based-mod-issue-e5a086b0a441.md
M	docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md
M	docs/issues/capability/20261210-lua-first-game-architecture-rocket-league-creato-issue-495b31431059.md
M	docs/issues/capability/20261213-wasp-swarm-lua-disaster-project-browser-actions--issue-72fedaa9334b.md
M	docs/issues/improvement/20261120-issue-context-completeness-and-readiness-issue-3100aa7b5807.md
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
M	src/luau/luau-script-host.cpp
M	src/main.cpp
M	src/network/multiplayer-tick.cpp
M	src/network/server-npcs.cpp
M	src/network/server-projectiles.cpp
M	src/physics/movement/actor-pair-collision.cpp
M	src/physics/movement/actor-pair-collision.h
M	src/physics/physical-entity.cpp
M	src/physics/physical-entity.h
M	src/renderer/renderer.cpp
M	src/sim/simulate-tick.cpp
M	src/vehicles/vehicle-system.cpp
```

## Captured build identity

```json
{
  "dev_loop": {
    "build_authority": "dev-loop",
    "build_status": "published_stale",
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
