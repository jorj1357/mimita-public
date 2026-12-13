// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Inspect client leave damage queue runtime evidence

# Task

- Task ID: work-bd86208b5555
- Session ID: work-bd86208b5555
- Owner: damage-queue-runtime-proof
- Focus: Read-only runtime evidence; issue updated
- Summary: Inspected the just-ended client journal. It proves a leave cleanup event ran with zero queued entries, but does not prove the reported Juggernaut Horde stale-damage failure or same-run server recreation; the recorded run mode is Rocket League Free Play.
- Status: Partial direct evidence recorded; target reproduction remains unproven
- Date, time, timezone: 2026-12-13T17:27:49+00:00
- Branch: codex/creative-studio
- Base commit: 93b972e721c248efcc3f9b45388acd380947eb82
- Final commit: 93b972e721c248efcc3f9b45388acd380947eb82

# Pre-existing changes

- Exact status output:
- Files not created or modified by this session:

# Requested behavior

# Decision record

- Problem and observed evidence: run `20261213_171649` emitted `network.client.damage.queue.cleared` at leave with both counts zero, but manifest mode was Rocket League Free Play.
- Options considered:
  1. Claim the report is fixed from this event. This is rejected because claiming completion from an empty queue and no same-run server recreation is recorded.
  2. Record the event as partial evidence and keep the Juggernaut Horde reproduction open. This is chosen.
- Why this option: it records what the journal directly proves while avoiding a false claim about the reported mode or behavior.
- Falsifiable check: pinned Juggernaut Horde runtime leaves with queued damage, creates and joins a new server without a game restart, emits the expected queue-clear event, shows no cross-session damage, and applies fresh-session damage.
- Rollback: no source/config changes; amend this evidence if a better-matched run is identified.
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
| `docs/issues/bug/20261205-walking-pose-stability-planted-idle-legs-and-phy-issue-7c963343e9bf.md` |  |  |  | git checkout -- docs/issues/bug/20261205-walking-pose-stability-planted-idle-legs-and-phy-issue-7c963343e9bf.md |
| `docs/issues/bug/20261208-existing-server-join-stalls-waiting-for-server-a-issue-91d829eed477.md` |  |  |  | git checkout -- docs/issues/bug/20261208-existing-server-join-stalls-waiting-for-server-a-issue-91d829eed477.md |
| `docs/issues/bug/20261213-make-hitfx-json-fields-documented-and-verifiably-issue-73e423aeeda7.md` |  |  |  | git checkout -- docs/issues/bug/20261213-make-hitfx-json-fields-documented-and-verifiably-issue-73e423aeeda7.md |
| `docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md` |  |  |  | git checkout -- docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md |
| `docs/issues/capability/20261120-rocket-league-mode-car-physics-and-car-based-mod-issue-e5a086b0a441.md` |  |  |  | git checkout -- docs/issues/capability/20261120-rocket-league-mode-car-physics-and-car-based-mod-issue-e5a086b0a441.md |
| `docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md` |  |  |  | git checkout -- docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md |
| `docs/issues/capability/20261213-wasp-swarm-lua-disaster-project-browser-actions--issue-72fedaa9334b.md` |  |  |  | git checkout -- docs/issues/capability/20261213-wasp-swarm-lua-disaster-project-browser-actions--issue-72fedaa9334b.md |
| `docs/specs/animations/animation-editor.md` |  |  |  | git checkout -- docs/specs/animations/animation-editor.md |
| `docs/specs/animations/animations.md` |  |  |  | git checkout -- docs/specs/animations/animations.md |
| `docs/specs/animations/blender-animation-authoring.md` |  |  |  | git checkout -- docs/specs/animations/blender-animation-authoring.md |
| `docs/specs/gamemodes/gamemodes.md` |  |  |  | git checkout -- docs/specs/gamemodes/gamemodes.md |
| `docs/specs/gamemodes/supersmashbrosmelee.md` |  |  |  | git checkout -- docs/specs/gamemodes/supersmashbrosmelee.md |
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
| `src/gui/gui-main.cpp` |  |  |  | git checkout -- src/gui/gui-main.cpp |
| `src/luau/luau-script-host.cpp` |  |  |  | git checkout -- src/luau/luau-script-host.cpp |
| `src/network/multiplayer-tick.cpp` |  |  |  | git checkout -- src/network/multiplayer-tick.cpp |
| `src/physics/physical-entity.cpp` |  |  |  | git checkout -- src/physics/physical-entity.cpp |
| `src/physics/physical-entity.h` |  |  |  | git checkout -- src/physics/physical-entity.h |
| `src/vehicles/vehicle-system.cpp` |  |  |  | git checkout -- src/vehicles/vehicle-system.cpp |
| `config/disasters/survive/wasp_swarm/` |  |  |  | Remove-Item -LiteralPath 'config/disasters/survive/wasp_swarm/' |
| `datetime` |  |  |  | Remove-Item -LiteralPath 'datetime' |
| `devscripts/rocketsim_dependency.py` |  |  |  | Remove-Item -LiteralPath 'devscripts/rocketsim_dependency.py' |
| `docs/changelog/2026-12-13-build-wait-review-issue-63de849ce95f.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-13-build-wait-review-issue-63de849ce95f.md' |
| `docs/changelog/2026-12-13-melee-npc-lua-planning.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-13-melee-npc-lua-planning.md' |
| `docs/changelog/2026-12-13/20261213_1632-rocket-league-diagnostic-evidence-report.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-13/20261213_1632-rocket-league-diagnostic-evidence-report.md' |
| `docs/changelog/2026-12-13/20261213_171128-npc-random-weapon-tdm-spec.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-13/20261213_171128-npc-random-weapon-tdm-spec.md' |
| `docs/changelog/2026-12-13/20261213_171631-juggernaut-horde-stale-damage-after-leave-issue-intake.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-13/20261213_171631-juggernaut-horde-stale-damage-after-leave-issue-intake.md' |
| `docs/changelog/2026-12-13/20261213_172200-wasp-swarm-project-gui-sound.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-13/20261213_172200-wasp-swarm-project-gui-sound.md' |
| `docs/changelog/2026-12-13/20261213_172645-juggernaut-arm-pose-trace.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-13/20261213_172645-juggernaut-arm-pose-trace.md' |
| `docs/evidence/20261213-wasp-swarm.md` |  |  |  | Remove-Item -LiteralPath 'docs/evidence/20261213-wasp-swarm.md' |
| `docs/handoffs/2026-12-13-melee-npc-luau-plan.md` |  |  |  | Remove-Item -LiteralPath 'docs/handoffs/2026-12-13-melee-npc-luau-plan.md' |
| `docs/handoffs/2026-12-13-npc-random-weapon-tdm-handoff.md` |  |  |  | Remove-Item -LiteralPath 'docs/handoffs/2026-12-13-npc-random-weapon-tdm-handoff.md' |
| `docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-1dae27e819ec.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-1dae27e819ec.md' |
| `docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-42bebac010a8.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-42bebac010a8.md' |
| `docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-63de849ce95f.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-63de849ce95f.md' |
| `docs/issues/capability/20261213-lua-authored-tdm-mode-with-per-npc-random-weapon-issue-2b0780a4d20c.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/capability/20261213-lua-authored-tdm-mode-with-per-npc-random-weapon-issue-2b0780a4d20c.md' |
| `docs/issues/capability/20261213-redesign-melee-and-lua-authored-npc-combat-behav-issue-b3d7a9a0efb8.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/capability/20261213-redesign-melee-and-lua-authored-npc-combat-behav-issue-b3d7a9a0efb8.md' |
| `docs/issues/improvement/20261213-add-three-crouch-hitbox-anchor-modes-and-jump-cr-issue-ca8250fd4846.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/improvement/20261213-add-three-crouch-hitbox-anchor-modes-and-jump-cr-issue-ca8250fd4846.md' |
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

- Owner: damage-queue-runtime-proof
- Focus: Read-only runtime evidence; issue updated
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
- Journal path: C:\mimita-v9\logs\2026-12-13\20261213_171855\client-01\events.jsonl
- Session ID: work-bd86208b5555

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
 M docs/issues/bug/20261205-walking-pose-stability-planted-idle-legs-and-phy-issue-7c963343e9bf.md
 M docs/issues/bug/20261208-existing-server-join-stalls-waiting-for-server-a-issue-91d829eed477.md
 M docs/issues/bug/20261213-make-hitfx-json-fields-documented-and-verifiably-issue-73e423aeeda7.md
 M docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md
 M docs/issues/capability/20261120-rocket-league-mode-car-physics-and-car-based-mod-issue-e5a086b0a441.md
 M docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md
 M docs/issues/capability/20261213-wasp-swarm-lua-disaster-project-browser-actions--issue-72fedaa9334b.md
 M docs/specs/animations/animation-editor.md
 M docs/specs/animations/animations.md
 M docs/specs/animations/blender-animation-authoring.md
 M docs/specs/gamemodes/gamemodes.md
 M docs/specs/gamemodes/supersmashbrosmelee.md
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
 M src/gui/gui-main.cpp
 M src/luau/luau-script-host.cpp
 M src/network/multiplayer-tick.cpp
 M src/physics/physical-entity.cpp
 M src/physics/physical-entity.h
 M src/vehicles/vehicle-system.cpp
?? config/disasters/survive/wasp_swarm/
?? datetime
?? devscripts/rocketsim_dependency.py
?? docs/changelog/2026-12-13-build-wait-review-issue-63de849ce95f.md
?? docs/changelog/2026-12-13-melee-npc-lua-planning.md
?? docs/changelog/2026-12-13/20261213_1632-rocket-league-diagnostic-evidence-report.md
?? docs/changelog/2026-12-13/20261213_171128-npc-random-weapon-tdm-spec.md
?? docs/changelog/2026-12-13/20261213_171631-juggernaut-horde-stale-damage-after-leave-issue-intake.md
?? docs/changelog/2026-12-13/20261213_172200-wasp-swarm-project-gui-sound.md
?? docs/changelog/2026-12-13/20261213_172645-juggernaut-arm-pose-trace.md
?? docs/evidence/20261213-wasp-swarm.md
?? docs/handoffs/2026-12-13-melee-npc-luau-plan.md
?? docs/handoffs/2026-12-13-npc-random-weapon-tdm-handoff.md
?? docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-1dae27e819ec.md
?? docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-42bebac010a8.md
?? docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-63de849ce95f.md
?? docs/issues/capability/20261213-lua-authored-tdm-mode-with-per-npc-random-weapon-issue-2b0780a4d20c.md
?? docs/issues/capability/20261213-redesign-melee-and-lua-authored-npc-combat-behav-issue-b3d7a9a0efb8.md
?? docs/issues/improvement/20261213-add-three-crouch-hitbox-anchor-modes-and-jump-cr-issue-ca8250fd4846.md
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
config/accounts/default.json                       |  10 +-
 config/analytics.json                              |   2 +-
 config/audio/music-settings.json                   |   2 +-
 config/gamemodes/tdm.json                          |   1 +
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
 docs/issues/README.md                              |  18 +-
 ...planted-idle-legs-and-phy-issue-7c963343e9bf.md |  12 +
 ...alls-waiting-for-server-a-issue-91d829eed477.md |  21 ++
 ...documented-and-verifiably-issue-73e423aeeda7.md |  11 +
 ...kes-dispatch-late-codex-p-issue-84c584957e65.md |  17 ++
 ...physics-and-car-based-mod-issue-e5a086b0a441.md | 172 +++++++++++
 ...onsters-worlds-economy-ch-issue-f671d8d149fd.md |  18 ++
 ...-project-browser-actions--issue-72fedaa9334b.md | 188 ++++++++++++
 docs/specs/animations/animation-editor.md          |  43 ++-
 docs/specs/animations/animations.md                |   4 +
 .../animations/blender-animation-authoring.md      |  15 +-
 docs/specs/gamemodes/gamemodes.md                  |   1 +
 docs/specs/gamemodes/supersmashbrosmelee.md        |  32 +++
 docs/specs/mods/luau-api-reference.md              |  32 +++
 docs/specs/mods/luau-scripting.md                  |  38 +++
 docs/specs/movement/movement.md                    |  77 +++++
 docs/specs/networking/networking.md                |  19 ++
 docs/specs/networking/visible-hit-volumes.md       |   5 +-
 docs/specs/npc-behavior/npc-behavior.md            | 142 +++++----
 docs/specs/vehicles/rocketsim-parity.md            |   1 +
 docs/specs/weapons/melee/melee-weapons.md          |  39 +++
 docs/specs/weapons/melee/swordsword.md             | 159 ++++++++---
 docs/specs/weapons/weapons.md                      |  13 +
 src/effects/effect-part.cpp                        |   4 +-
 src/engine/engine-tick-camera.cpp                  |   4 +-
 src/gamemode/arena-ball.cpp                        |   3 +
 src/gamemode/disaster-package.cpp                  |   2 +-
 src/gamemode/disaster-primitives.cpp               |   3 +-
 src/gui/gui-main.cpp                               |  70 +++++
 src/luau/luau-script-host.cpp                      | 178 ++++++++++++
 src/network/multiplayer-tick.cpp                   |  19 +-
 src/physics/physical-entity.cpp                    |  10 +-
 src/physics/physical-entity.h                      |   3 +
 src/vehicles/vehicle-system.cpp                    | 316 +++++++++++++++++++++
 48 files changed, 1866 insertions(+), 234 deletions(-)
```

## Captured changed paths

```text
M	config/accounts/default.json
M	config/analytics.json
M	config/audio/music-settings.json
M	config/gamemodes/tdm.json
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
M	docs/issues/bug/20261205-walking-pose-stability-planted-idle-legs-and-phy-issue-7c963343e9bf.md
M	docs/issues/bug/20261208-existing-server-join-stalls-waiting-for-server-a-issue-91d829eed477.md
M	docs/issues/bug/20261213-make-hitfx-json-fields-documented-and-verifiably-issue-73e423aeeda7.md
M	docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md
M	docs/issues/capability/20261120-rocket-league-mode-car-physics-and-car-based-mod-issue-e5a086b0a441.md
M	docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md
M	docs/issues/capability/20261213-wasp-swarm-lua-disaster-project-browser-actions--issue-72fedaa9334b.md
M	docs/specs/animations/animation-editor.md
M	docs/specs/animations/animations.md
M	docs/specs/animations/blender-animation-authoring.md
M	docs/specs/gamemodes/gamemodes.md
M	docs/specs/gamemodes/supersmashbrosmelee.md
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
M	src/gui/gui-main.cpp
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

# Decision record

- Problem and observed evidence: run `20261213_171649` client journal showed a leave cleanup event but run.json labels the mode Vehicle Arena - Rocket League Free Play, so the evidence is useful but not a match for the Juggernaut Horde report.
- Options considered:
  1. Claim the report is fixed from the queue-cleared event. This is rejected because both discarded-entry counts were zero and no new server create/join follows in this run.
  2. Record the exact event as partial evidence and leave the target reproduction open. This is chosen.
- Why this option: it preserves the direct proof that the leave path emits queue cleanup without conflating an unrelated mode or empty queue with the reported failure.
- Falsifiable check: a pinned Juggernaut Horde runtime with queued damage leaves and creates/joins a new server in the same game process; journals show queue clearing, no cross-session damage, and new-session damage still applies.
- Rollback: no source/config changes; correct or supersede the issue evidence if a run identity mismatch is later established.

# Runtime evidence

- Run: `20261213_171649`; build `2026-12-10T19:09:50.806543Z:7117261c493b95b5d3255eee43dee4138b86eacf104ef533b1a78e4899b05d8f`; client PID 4132; executable `C:\mimita-v9\.dev\builds\2026-12-10T19-09-50.806543Z\mimita.exe`.
- Run manifest mode: Vehicle Arena - Rocket League Free Play. This does not match the reported Juggernaut Horde mode.
- Client journal: `logs/2026-12-13/20261213_171649/client-01/events.jsonl`.
- At `2026-12-13T17:21:43.075Z`, `network.client.damage.queue.cleared` fired with `reason_code=leave`, `local_entries_discarded=0`, and `remote_entries_discarded=0`. It was ordered after `network.client.disconnect.sent` and before `network.server.disconnect.received`, `network.server.player.removed`, and `network.client.transport.closed`.
- The logger stopped at `2026-12-13T17:24:03.693Z`, and the run manifest records the client offline. The exact X-button close action is not identified by the journal; the observed shutdown was labeled `local_shutdown`.
- No subsequent connect request, new server create/join, nonzero damage queue, or cross-session damage proof appears in this run. This is partial runtime evidence, not acceptance of the bug fix.
