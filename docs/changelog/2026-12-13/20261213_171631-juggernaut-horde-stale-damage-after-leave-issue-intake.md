// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Juggernaut Horde stale damage after leave issue intake

# Task

- Task ID: work-90237bf1f284
- Session ID: work-90237bf1f284
- Owner: damage-queue-after-leave
- Focus: Issue intake; no code changes
- Summary: Appended the user's verbatim leave/recreate report and a reproduction/acceptance proposal to existing server join issue-91d829eed477. The existing networking damage batching specification already requires queued confirmed damage to be discarded on leave and teardown.
- Status: Issue updated; implementation and runtime proof remain open
- Date, time, timezone: 2026-12-13T17:16:30+00:00
- Branch: codex/creative-studio
- Base commit: 93b972e721c248efcc3f9b45388acd380947eb82
- Final commit: 93b972e721c248efcc3f9b45388acd380947eb82

# Pre-existing changes

- Exact status output:
- Files not created or modified by this session:

# Requested behavior

# Decision record

- Problem and observed evidence: issue-91d829eed477 already contains an unproven stale confirmed-damage teardown hypothesis; the networking spec already requires discard on leave and teardown.
- Options considered:
  1. Create another issue. This is rejected because duplicating the existing issue splits the same lifecycle behavior and has prior implementation context.
  2. Append the report and acceptance to issue-91d829eed477 - chosen.
- Why this option: preserves one issue discussion and keeps the user report tied to existing networking requirements and implementation history.
- Falsifiable check: pinned runtime leaves Juggernaut Horde, creates/joins a new server without restarting the game, shows queue-cleared evidence, applies no old-session damage, and accepts fresh-session damage.
- Rollback: no source/config changes; if issue deduplication is later disproven, create a separate linked issue and retain this quote.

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
| `docs/specs/gamemodes/gamemodes.md` |  |  |  | git checkout -- docs/specs/gamemodes/gamemodes.md |
| `docs/specs/mods/luau-api-reference.md` |  |  |  | git checkout -- docs/specs/mods/luau-api-reference.md |
| `docs/specs/npc-behavior/npc-behavior.md` |  |  |  | git checkout -- docs/specs/npc-behavior/npc-behavior.md |
| `docs/specs/vehicles/rocketsim-parity.md` |  |  |  | git checkout -- docs/specs/vehicles/rocketsim-parity.md |
| `src/effects/effect-part.cpp` |  |  |  | git checkout -- src/effects/effect-part.cpp |
| `src/engine/engine-tick-camera.cpp` |  |  |  | git checkout -- src/engine/engine-tick-camera.cpp |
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
| `docs/handoffs/2026-12-13-melee-npc-luau-plan.md` |  |  |  | Remove-Item -LiteralPath 'docs/handoffs/2026-12-13-melee-npc-luau-plan.md' |
| `docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-1dae27e819ec.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-1dae27e819ec.md' |
| `docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-42bebac010a8.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-42bebac010a8.md' |
| `docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-63de849ce95f.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-63de849ce95f.md' |
| `docs/issues/capability/20261213-lua-authored-tdm-mode-with-per-npc-random-weapon-issue-2b0780a4d20c.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/capability/20261213-lua-authored-tdm-mode-with-per-npc-random-weapon-issue-2b0780a4d20c.md' |
| `docs/issues/capability/20261213-redesign-melee-and-lua-authored-npc-combat-behav-issue-b3d7a9a0efb8.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/capability/20261213-redesign-melee-and-lua-authored-npc-combat-behav-issue-b3d7a9a0efb8.md' |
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

- Owner: damage-queue-after-leave
- Focus: Issue intake; no code changes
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
- Journal path: C:\mimita-v9\logs\2026-12-13\20261213_160221_01\dev-loop\events.jsonl
- Session ID: work-90237bf1f284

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
 M docs/specs/gamemodes/gamemodes.md
 M docs/specs/mods/luau-api-reference.md
 M docs/specs/npc-behavior/npc-behavior.md
 M docs/specs/vehicles/rocketsim-parity.md
 M src/effects/effect-part.cpp
 M src/engine/engine-tick-camera.cpp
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
?? docs/handoffs/2026-12-13-melee-npc-luau-plan.md
?? docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-1dae27e819ec.md
?? docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-42bebac010a8.md
?? docs/issues/build-friction/20261213-wait-over-budget-game-dll-build-at-game-build-issue-63de849ce95f.md
?? docs/issues/capability/20261213-lua-authored-tdm-mode-with-per-npc-random-weapon-issue-2b0780a4d20c.md
?? docs/issues/capability/20261213-redesign-melee-and-lua-authored-npc-combat-behav-issue-b3d7a9a0efb8.md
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
 config/gui/my-creations-menu.json                  |  41 ++++
 config/hot-reload/packet-ledger.json               | 200 ++++++++---------
 config/luau/capabilities.json                      |  61 +++++
 config/luau/mimita-api.luau                        |   8 +
 devscripts/blender-ai                              |   0
 devscripts/dev-loop.py                             |   7 +
 devscripts/dev-profiles/survive-core.json          |   1 +
 devscripts/dev_loop/parallel_test_runs.py          |   9 +
 devscripts/game_build_worker.py                    |  65 +++++-
 docs/architecture/naming/canonical-names.md        |   4 +
 docs/issues/README.md                              |  17 +-
 ...planted-idle-legs-and-phy-issue-7c963343e9bf.md |   6 +
 ...alls-waiting-for-server-a-issue-91d829eed477.md |  14 ++
 ...documented-and-verifiably-issue-73e423aeeda7.md |  11 +
 ...kes-dispatch-late-codex-p-issue-84c584957e65.md |  17 ++
 ...physics-and-car-based-mod-issue-e5a086b0a441.md |  12 +
 ...onsters-worlds-economy-ch-issue-f671d8d149fd.md |  12 +
 ...-project-browser-actions--issue-72fedaa9334b.md | 178 +++++++++++++++
 docs/specs/gamemodes/gamemodes.md                  |   1 +
 docs/specs/mods/luau-api-reference.md              |  32 +++
 docs/specs/npc-behavior/npc-behavior.md            |  30 ++-
 docs/specs/vehicles/rocketsim-parity.md            |   1 +
 src/effects/effect-part.cpp                        |   4 +-
 src/engine/engine-tick-camera.cpp                  |   4 +-
 src/gamemode/disaster-package.cpp                  |   2 +-
 src/gamemode/disaster-primitives.cpp               |   3 +-
 src/gui/gui-main.cpp                               |  70 ++++++
 src/luau/luau-script-host.cpp                      | 178 +++++++++++++++
 src/network/multiplayer-tick.cpp                   |  19 +-
 src/physics/physical-entity.cpp                    |  10 +-
 src/physics/physical-entity.h                      |   3 +
 src/vehicles/vehicle-system.cpp                    | 245 +++++++++++++++++++++
 36 files changed, 1146 insertions(+), 132 deletions(-)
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
M	docs/specs/gamemodes/gamemodes.md
M	docs/specs/mods/luau-api-reference.md
M	docs/specs/npc-behavior/npc-behavior.md
M	docs/specs/vehicles/rocketsim-parity.md
M	src/effects/effect-part.cpp
M	src/engine/engine-tick-camera.cpp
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

# Issue intake record

- Existing issue reused: [issue-91d829eed477](../../issues/bug/20261208-existing-server-join-stalls-waiting-for-server-a-issue-91d829eed477.md). It already tracks stale confirmed-damage queue teardown and has implementation attempts, so a second issue would split the same lifecycle investigation.
- Added the user's exact report as an immutable quote and appended a reproduction proposal for Juggernaut Horde leave -> immediate new server creation, including a separate old-server-termination case.
- The proposal requires pinned run/build identity, both session journals, process liveness, queue-cleared counts, no cross-session damage, and successful fresh damage after the new join.

# Decision

- Problem and evidence: the existing issue records the hypothesis to discard stale confirmed-damage queues on teardown, and `docs/specs/networking/npc-damage-batching.md` explicitly requires clearing them on leave, new connection, rejection, and session teardown. No runtime proof for the user's Juggernaut Horde leave/recreate sequence was identified during intake.
- Options considered: (1) create another bug issue, rejected because this exact stale-queue teardown behavior is already tracked under issue-91d829eed477; (2) append the verbatim report and specific runtime acceptance to that existing issue, chosen to retain one discussion/owner and link the report to the existing networking contract.
- Falsifiable check: pinned runtime shows leave -> create -> join without restarting the game, emits `network.client.damage.queue.cleared` with reason/counts, applies no prior-session damage, and accepts fresh-session damage; the separately terminated old server exits and does not block a new server.

# Specification alignment

- `docs/specs/networking/npc-damage-batching.md`, Ordering and authority rules: leave, new connection, rejection, or session teardown discards queued confirmed-damage presentation and emits `network.client.damage.queue.cleared`; old entries must not flush after joining.
- No source/config behavior changed. The root cause remains unproven; the issue requires tracing queue, packet dispatch, session identity, and old-server lifecycle before choosing a fix.
