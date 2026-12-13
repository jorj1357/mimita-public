// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Track stationary Avalanche overlap damage

# Task

- Task ID: session-20261213-174419
- Session ID: session-20261213-174419
- Owner: avalanche-intersection-issue
- Focus: Avalanche overlap contact and damage issue intake
- Summary: Created canonical bug issue issue-460f1bdcbd1f from the user's report, with stationary per-tick overlap, boundary, damage cadence, instrumentation, and live-run proof acceptance. An accidental duplicate intake issue-7cafde3c8d60 was closed and linked to the canonical record.
- Status: ISSUE RECORDED; runtime behavior not independently reproduced
- Date, time, timezone: 2026-12-13T17:44:23+00:00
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

## Change: Record the stationary Avalanche overlap report as a focused bug
- Problem and observed evidence (run/issue link): User directly reported standing inside an Avalanche sphere without taking damage until moving. No run ID or journal accompanied the report, so runtime reproduction remains pending. Canonical issue: `issue-460f1bdcbd1f`.
- Options considered:
  1. Append the observation to the broad disaster-primitives implementation issue - rejected because overlap-specific reproduction and proof criteria would be hard to track independently.
  2. Create a focused bug issue with explicit overlap, boundary, damage-cadence, and runtime-evidence acceptance - chosen.
- Why this option: It preserves the exact report while making the failure independently reproducible and verifiable against the existing authoritative damage/contact owners.
- Falsifiable check (event or metric that proves it worked): A future live Avalanche run must show overlap=true for a stationary actor on consecutive authoritative ticks, with configured damage evidence and no damage when the volumes do not overlap. This session records the acceptance contract only; it does not claim the runtime check passed.
- Rollback: Close `issue-460f1bdcbd1f` with a reason if the report is withdrawn; the accidental duplicate `issue-7cafde3c8d60` is already closed as a duplicate with an explicit proof exemption.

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
| `src/effects/effect-part.cpp` |  |  |  | git checkout -- src/effects/effect-part.cpp |
| `src/engine/engine-tick-camera.cpp` |  |  |  | git checkout -- src/engine/engine-tick-camera.cpp |
| `src/gamemode/arena-ball.cpp` |  |  |  | git checkout -- src/gamemode/arena-ball.cpp |
| `src/gamemode/disaster-package.cpp` |  |  |  | git checkout -- src/gamemode/disaster-package.cpp |
| `src/gamemode/disaster-primitives.cpp` |  |  |  | git checkout -- src/gamemode/disaster-primitives.cpp |
| `src/gui/gui-layout.cpp` |  |  |  | git checkout -- src/gui/gui-layout.cpp |
| `src/gui/gui-main.cpp` |  |  |  | git checkout -- src/gui/gui-main.cpp |
| `src/gui/gui-main.h` |  |  |  | git checkout -- src/gui/gui-main.h |
| `src/luau/luau-script-host.cpp` |  |  |  | git checkout -- src/luau/luau-script-host.cpp |
| `src/network/multiplayer-tick.cpp` |  |  |  | git checkout -- src/network/multiplayer-tick.cpp |
| `src/physics/physical-entity.cpp` |  |  |  | git checkout -- src/physics/physical-entity.cpp |
| `src/physics/physical-entity.h` |  |  |  | git checkout -- src/physics/physical-entity.h |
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
| `docs/changelog/2026-12-13/20261213_174500-live-luau-mode-catalog.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-13/20261213_174500-live-luau-mode-catalog.md' |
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

- Owner: avalanche-intersection-issue
- Focus: Avalanche overlap contact and damage issue intake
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
- Session ID: session-20261213-174419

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
 M src/effects/effect-part.cpp
 M src/engine/engine-tick-camera.cpp
 M src/gamemode/arena-ball.cpp
 M src/gamemode/disaster-package.cpp
 M src/gamemode/disaster-primitives.cpp
 M src/gui/gui-layout.cpp
 M src/gui/gui-main.cpp
 M src/gui/gui-main.h
 M src/luau/luau-script-host.cpp
 M src/network/multiplayer-tick.cpp
 M src/physics/physical-entity.cpp
 M src/physics/physical-entity.h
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
?? docs/changelog/2026-12-13/20261213_174500-live-luau-mode-catalog.md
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
?? src/vehicles/rocketsim-backend.cpp
?? src/vehicles/rocketsim-backend.h
```

## Captured diff stat

```text
config/accounts/default.json                       |   8 +-
 config/analytics.json                              |   2 +-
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
 ...planted-idle-legs-and-phy-issue-7c963343e9bf.md |  41 +++
 ...alls-waiting-for-server-a-issue-91d829eed477.md |  27 ++
 ...documented-and-verifiably-issue-73e423aeeda7.md |  11 +
 ...kes-dispatch-late-codex-p-issue-84c584957e65.md |  17 ++
 ...e-dll-build-at-game-build-issue-b24f9f79794d.md |   6 +
 ...physics-and-car-based-mod-issue-e5a086b0a441.md | 178 ++++++++++++
 ...onsters-worlds-economy-ch-issue-f671d8d149fd.md |  24 ++
 ...ture-rocket-league-creato-issue-495b31431059.md |  12 +
 ...-project-browser-actions--issue-72fedaa9334b.md | 188 ++++++++++++
 ...ompleteness-and-readiness-issue-3100aa7b5807.md |  14 +
 ...workflow-and-make-tdm-rev-issue-0eb35083fb73.md |   6 +
 docs/specs/animations/animation-editor.md          |  43 ++-
 docs/specs/animations/animations.md                |   4 +
 .../animations/blender-animation-authoring.md      |  15 +-
 docs/specs/dev-loop/dev-loop.md                    |  22 ++
 docs/specs/gamemodes/gamemodes.md                  |   1 +
 docs/specs/gamemodes/supersmashbrosmelee.md        |  34 ++-
 .../live-editing-and-hot-reload-architecture.md    |  26 ++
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
 src/effects/effect-part.cpp                        |   4 +-
 src/engine/engine-tick-camera.cpp                  |   4 +-
 src/gamemode/arena-ball.cpp                        |   3 +
 src/gamemode/disaster-package.cpp                  |   2 +-
 src/gamemode/disaster-primitives.cpp               |   3 +-
 src/gui/gui-layout.cpp                             |  24 ++
 src/gui/gui-main.cpp                               | 253 ++++++++++++++++-
 src/gui/gui-main.h                                 |   2 +
 src/luau/luau-script-host.cpp                      | 178 ++++++++++++
 src/network/multiplayer-tick.cpp                   |  19 +-
 src/physics/physical-entity.cpp                    |  10 +-
 src/physics/physical-entity.h                      |   3 +
 src/vehicles/vehicle-system.cpp                    | 316 +++++++++++++++++++++
 58 files changed, 2258 insertions(+), 283 deletions(-)
```

## Captured changed paths

```text
M	config/accounts/default.json
M	config/analytics.json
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
M	src/effects/effect-part.cpp
M	src/engine/engine-tick-camera.cpp
M	src/gamemode/arena-ball.cpp
M	src/gamemode/disaster-package.cpp
M	src/gamemode/disaster-primitives.cpp
M	src/gui/gui-layout.cpp
M	src/gui/gui-main.cpp
M	src/gui/gui-main.h
M	src/luau/luau-script-host.cpp
M	src/network/multiplayer-tick.cpp
M	src/physics/physical-entity.cpp
M	src/physics/physical-entity.h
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
