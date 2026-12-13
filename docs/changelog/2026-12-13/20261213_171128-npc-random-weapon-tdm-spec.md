// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# NPC Random Weapon TDM spec

# Task

- Task ID: session-ffb0725c4240
- Session ID: session-ffb0725c4240
- Owner: npc-lua-weapon-rotation
- Focus: Spec-first game mode and NPC policy ownership
- Summary: Created issue issue-2b0780a4d20c, linked primary context ctx-e4d3df58a0f8, wrote the mode contract and implementation handoff, and marked the issue plan_ready. Clarified incremental Luau policy ownership; the active owner was notified and will continue that shared spec. Runtime mode registration remains pending generic mode-script binding and state-preserving NPC equip capability.
- Status: BLOCKED: specification is durable; mode implementation and runtime proof are pending capability inventory/owner coordination
- Date, time, timezone: 2026-12-13T17:19:00Z (UTC)
- Branch: codex/creative-studio
- Base commit: 93b972e721c248efcc3f9b45388acd380947eb82
- Final commit: 93b972e721c248efcc3f9b45388acd380947eb82

# Pre-existing changes

- Exact status output: full final `git status --short` is under Captured git state. At activation, the repository already had dirty changes in `config/accounts/default.json`, `config/gamemodes/tdm.json`, `config/luau/capabilities.json`, `src/luau/luau-script-host.cpp`, `docs/architecture/naming/canonical-names.md`, `docs/issues/README.md`, other config/dev-loop/RocketSim/Wasp files, and unrelated untracked handoffs/issues/reports.
- Files not created or modified by this session: all initially dirty files stayed untouched except `docs/issues/README.md`, where issue intake appended this issue's index row. No source or configuration file was edited.

# Requested behavior

Add a selectable TDM-like mode whose NPCs independently choose a random legal weapon and hold it for an independent random 1–999 authoritative simulation ticks. Put the choice and timer policy in Luau. Keep native weapon state/execution authoritative and keep melee redesign separate.

# Decision record (no source/config change)

## Change: Define a separate Lua-authored NPC weapon-rotation mode
- Problem and observed evidence (run/issue link): User asks for a new TDM-like mode in the canonical masterlist. Current Luau declarations expose `world.find_actors` and `npc.set_loadout`; the NPC behavior spec assigns existing policy to C++. `npc.set_loadout` rebuilds `weaponRuntimes` in `npcApplyLoadout` (`src/npc/npc-spawn.cpp`), so using it at every rotation may reset ammo and reload state. Issue: `issue-2b0780a4d20c`.
- Options considered:
  1. Add a static NPC loadout and rely on existing C++ selection - rejected because the user explicitly requested Lua-authored mode behavior.
  2. Rotate by calling `npc.set_loadout` every interval - rejected because it clears and rebuilds weapon runtimes.
  3. Define the mode and require generic Luau mode binding, legal weapon query, and equip-only native switch - chosen.
- Why this option: It keeps the requested policy in Luau while retaining one native owner for legal equipment and combat state.
- Falsifiable check: In a pinned live run, three or more NPCs each retain a legal weapon until their own due tick, then actually switch; every duration is within [1,999], ammo/cooldown state is not reset, and fixed shared weapon/timer mutation fails the matching assertion.
- Rollback: Revert only this mode contract and incremental ownership clarification; no gameplay source/config was changed.

# Specification alignment

- Current specification paths: `docs/specs/gamemodes/gamemodes.md`, `docs/specs/gamemodes/npc-random-weapon-tdm.md`, `docs/specs/npc-behavior/npc-behavior.md`, `docs/specs/mods/luau-scripting.md`, `docs/specs/mods/luau-api-reference.md`.
- Exact requirements: canonical mode registration; separate per-NPC random legal weapon and 1–999 fixed-tick duration; retain weapon until due tick; preserve TDM human loadout and shared native combat owners; exclude melee redesign.
- Why the change follows the specification: the new mode contract defines those requirements and records that mode-specific policy may migrate to Luau incrementally. No implementation claim is made.
- Conflicts or decisions: the existing NPC spec's blanket C++ policy ownership conflicted with the user's Lua direction; it now describes a staged Luau transition. Script-to-mode binding, fixed-tick/mode context, legal weapon enumeration, and equip-only NPC switch remain implementation prerequisites.

# Exact implementation changes

## File: `docs/issues/capability/20261213-lua-authored-tdm-mode-with-per-npc-random-weapon-issue-2b0780a4d20c.md`
- Lines/functions/headings: complete issue intent, acceptance, risk, evidence, and proof contract.
- Old content or behavior: no issue for this separate mode request.
- New content or behavior: exact user report retained verbatim; acceptance requires multiple NPCs, independent schedules, actual equip, runtime proof, and a failing mutation. The separate melee/Lua behavior issue is linked.
- Reason: durable implementation tracker.
- Why unrelated behavior is preserved: no existing issue text or gameplay behavior was changed.

## File: `docs/specs/gamemodes/npc-random-weapon-tdm.md`
- Lines/functions/headings: new mode identity, `R-LUAU-NPC-WEAPON-ROTATION-01`, Luau/native boundary, event contract, and live acceptance.
- Old content or behavior: no specification for this mode.
- New content or behavior: defines proposed mode ID `tdm_random_weapon`, human-player TDM loadout preservation, per-NPC independent uniform weapon/duration draws, fixed-tick expiry, legal inventory, state-preserving equip, and evidence requirements.
- Reason: establish behavior and proof before multi-owner implementation.
- Why unrelated behavior is preserved: no engine, config, or source file changed.

## File: `docs/specs/gamemodes/gamemodes.md`
- Lines/functions/headings: `Mode specifications` list.
- Old content or behavior: no link to the new mode contract.
- New content or behavior: links `npc-random-weapon-tdm.md`.
- Reason: make the mode contract discoverable from the general mode spec.
- Why unrelated behavior is preserved: one list entry only.

## File: `docs/specs/npc-behavior/npc-behavior.md`
- Lines/functions/headings: live decision ownership paragraph/table and new `Luau-authored mode policy transition` section.
- Old content or behavior: decision logic was described as permanently owned by C++.
- New content or behavior: existing built-in policy stays with current owners; explicitly specified new mode policy may be Luau, while native execution and authority remain native.
- Reason: record the user's incremental Lua-first direction without claiming all NPC behavior migrated.
- Why unrelated behavior is preserved: existing NPC policies are not moved or rewritten.

## File: `docs/issues/README.md`
- Lines/functions/headings: issue index row for `issue-2b0780a4d20c`.
- Old content or behavior: no index row for this issue.
- New content or behavior: issue intake appended one row; pre-existing rows were preserved.
- Reason: expose the new issue in the repository issue index.
- Why unrelated behavior is preserved: other pre-existing dirty rows were preserved.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `docs/issues/README.md` | Pre-existing dirty index | New issue row appended | Discoverability | Remove only the row for `issue-2b0780a4d20c`; preserve all other rows |
| `docs/issues/capability/20261213-lua-authored-tdm-mode-with-per-npc-random-weapon-issue-2b0780a4d20c.md` | Absent | New complete issue | Track requested feature | Remove this new file and close the issue through coordinator tooling |
| `docs/specs/gamemodes/npc-random-weapon-tdm.md` | Absent | New behavior/evidence spec | Spec-first contract | Remove this new file |
| `docs/specs/gamemodes/gamemodes.md` | No link to mode contract | Added one list link | Discoverability | Remove the single `NPC Random Weapon TDM` list entry |
| `docs/specs/npc-behavior/npc-behavior.md` | C++ ownership described as permanent | Staged Luau policy transition recorded | Honor the Lua direction | Revert only the transition paragraph/table changes |
| `docs/handoffs/2026-12-13-npc-random-weapon-tdm-handoff.md` | Absent | New implementation handoff with inventory, owner notes, and next steps | Cold continuation | Remove this new file only |
| `docs/changelog/2026-12-13/20261213_171128-npc-random-weapon-tdm-spec.md` | Absent | This record | Required session record | Remove this new file only |

# Contract / ABI changes

- Contract: documentation/specification only; no ABI or runtime contract changed.
- Version bump: none.
- Compatibility: unchanged.
- Reverse: remove the new issue/spec and revert only the two spec edits noted above.

# State / schema changes

- Domain: none.
- Old schema: unchanged.
- New schema: none.
- Migration: none.
- Reverse: not applicable.

# Deleted paths

- Path: none.
- Before: none.
- Why: no paths deleted.
- Reverse: not applicable.

# Diagnostics

- Owner/category: issue/spec documentation.
- Input: the user's mode request and current Luau/NPC ownership contracts.
- Decision: require legal-weapon lookup and equip-only switching before implementation.
- Output: durable acceptance and event requirements in `issue-2b0780a4d20c`.
- Failure or rejection reason: not applicable; no runtime behavior was exercised.
- Rate limiting: not applicable.

# Validation

- Focused skill paths and results: no skill was needed. Read gamemode, Luau, NPC behavior, issue-intake, spec-first workflow, and task-completion specifications.
- Tests and exact commands: no tests run. Static source searches used `rg` over `src/luau`, `src/npc`, `src/worldproject`, `config/luau`, and relevant specs. Coordinator issue readiness reported no missing fields.
- Build status: no source/config compiler input changed; no build requested.
- Runtime or hot-reload evidence: not tested; mode is not registered or implemented.
- Output files: issue, mode spec, implementation handoff, general mode spec link, and NPC policy ownership clarification.

# Measured evidence

- Before values: no mode/runtime measurements. Code inspection found `npcApplyLoadout` clears `weaponRuntimes`; this supports rejecting repeated loadout replacement as the rotation mechanism.
- After values: not measured; runtime behavior remains unimplemented.
- Timestamps: work started 2026-12-13T17:05:25Z; changelog generated 2026-12-13T17:11:26Z.
- Tick/frame/network measurements: none.

# Regression review

- Regression entry appended: no.
- Why this is or is not a confirmed regression: feature planning/specification, no observed break.
- Related regression paths: none.

# Human acceptance

- Visual review: not performed.
- Gameplay review: not performed; no live mode exists yet.
- Multiplayer review: not performed.
- Still unverified: mode registration, Lua activation, independent schedules, native equip preservation, combat behavior, and feel.

# Agent handoff context

- Owner: unassigned implementation owner (issue remains available).
- Focus: Spec-first game mode and NPC policy ownership
- Files to check: `docs/specs/gamemodes/npc-random-weapon-tdm.md`; `config/luau/capabilities.json`; `src/luau/luau-script-host.cpp`; `src/npc/npc-spawn.cpp`; canonical names and gamemode masterlist.
- What another agent should not redo: intent/spec capture; melee redesign is tracked separately in `issue-b3d7a9a0efb8`. The shared NPC behavior spec was edited in this activation and the active owner was notified for merge; do not overwrite either change.
- Next exact step: verify script-to-mode loading and actor generation/tick APIs, coordinate `src/luau/luau-script-host.cpp` ownership, add generic mode binding and safe legal weapon/equip-only capabilities through existing owners, then register the mode and run pinned live acceptance.

# Automatic evidence

- Branch/base/final: codex/creative-studio / 93b972e721c248efcc3f9b45388acd380947eb82 / 93b972e721c248efcc3f9b45388acd380947eb82
- Git status: captured below
- Diff stat: captured below
- Build identity: {"dev_loop": {"build_authority": "dev-loop", "build_status": "published_stale", "latest_build_stale": true, "latest_successful_build": "2026-12-10T19:09:50.806543Z", "latest_successful_build_id": "2026-12-10T19:09:50.806543Z:7117261c493b95b5d3255eee43dee4138b86eacf104ef533b1a78e4899b05d8f", "latest_successful_source_generation": 20}, "game_current": {"build_mode": "debug", "code_hash": "c57eba2752885ce3529e48f408ac00d660413dd55e54d1b0fab738c54e672c6c", "dll": "build\\game\\generation-1206\\game-g1206.dll", "generation": 1206, "revision": "61915d3a2a70d7f61570540a01bdacde223ab65dc1ca9ac197d05322448d603a", "status": "ok"}, "game_ready": {"dll": "build\\game\\generation-1206\\game-g1206.dll", "generation": 1206, "published_utc": "2026-12-13T16:45:35.852Z", "revision": "61915d3a2a70d7f61570540a01bdacde223ab65dc1ca9ac197d05322448d603a", "status": "ready"}, "progress": {"elapsed_s": 265.015, "phase": "failed", "result": "failed", "updated_utc": "2026-12-11T01:22:39.881Z"}}
- Generation: 1206
- Artifact: build\game\generation-1206\game-g1206.dll
- Journal path: C:\mimita-v9\logs\2026-12-13\20261213_160221_01\client-01\events.jsonl
- Session ID: session-ffb0725c4240

# How to reverse

- Uncommitted source file: `git checkout -- <file>`
- Deleted file: `git restore --source=<base> -- <file>`
- Committed change: `git revert <commit>`
- Generated file: rerun its generator
- ABI/state/schema change: restore the old generation and state backup; do not
  assume a migration reverse is automatic.
- Reverse only files touched by this session. Preserve pre-existing changes.

# Related feature record

- Feature path: `docs/specs/gamemodes/npc-random-weapon-tdm.md`; implementation handoff: `docs/handoffs/2026-12-13-npc-random-weapon-tdm-handoff.md` (implementation pending).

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
config/accounts/default.json                       |  10 +-
 config/analytics.json                              |   2 +-
 config/audio/music-settings.json                   |   2 +-
 config/gamemodes/tdm.json                          |   1 +
 config/gui/my-creations-menu.json                  |  41 +++++
 config/hot-reload/packet-ledger.json               | 200 ++++++++++-----------
 config/luau/capabilities.json                      |  61 +++++++
 config/luau/mimita-api.luau                        |   8 +
 devscripts/blender-ai                              |   0
 devscripts/dev-loop.py                             |   7 +
 devscripts/dev-profiles/survive-core.json          |   1 +
 devscripts/dev_loop/parallel_test_runs.py          |   9 +
 devscripts/game_build_worker.py                    |  63 +++++++
 docs/architecture/naming/canonical-names.md        |   4 +
 docs/issues/README.md                              |  15 +-
 ...planted-idle-legs-and-phy-issue-7c963343e9bf.md |   6 +
 ...documented-and-verifiably-issue-73e423aeeda7.md |  11 ++
 ...kes-dispatch-late-codex-p-issue-84c584957e65.md |  17 ++
 ...physics-and-car-based-mod-issue-e5a086b0a441.md |   6 +
 ...onsters-worlds-economy-ch-issue-f671d8d149fd.md |  12 ++
 ...-project-browser-actions--issue-72fedaa9334b.md | 160 +++++++++++++++++
 docs/specs/gamemodes/gamemodes.md                  |   1 +
 docs/specs/mods/luau-api-reference.md              |  32 ++++
 docs/specs/npc-behavior/npc-behavior.md            |  30 +++-
 docs/specs/vehicles/rocketsim-parity.md            |   1 +
 src/effects/effect-part.cpp                        |   4 +-
 src/engine/engine-tick-camera.cpp                  |   4 +-
 src/gamemode/disaster-package.cpp                  |   2 +-
 src/gamemode/disaster-primitives.cpp               |   3 +-
 src/gui/gui-main.cpp                               |  70 ++++++++
 src/luau/luau-script-host.cpp                      | 178 ++++++++++++++++++
 src/network/multiplayer-tick.cpp                   |  19 +-
 src/physics/physical-entity.cpp                    |  10 +-
 src/physics/physical-entity.h                      |   3 +
 src/vehicles/vehicle-system.cpp                    | 188 +++++++++++++++++++
 35 files changed, 1050 insertions(+), 131 deletions(-)
```

## Captured changed paths

```text
M docs/issues/README.md (issue intake appended issue-2b0780a4d20c; file was already dirty)
M docs/specs/gamemodes/gamemodes.md
M docs/specs/npc-behavior/npc-behavior.md
?? docs/changelog/2026-12-13/20261213_171128-npc-random-weapon-tdm-spec.md
?? docs/handoffs/2026-12-13-npc-random-weapon-tdm-handoff.md
?? docs/issues/capability/20261213-lua-authored-tdm-mode-with-per-npc-random-weapon-issue-2b0780a4d20c.md
?? docs/specs/gamemodes/npc-random-weapon-tdm.md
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
