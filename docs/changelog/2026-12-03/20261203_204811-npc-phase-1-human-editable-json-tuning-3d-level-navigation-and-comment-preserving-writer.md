// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# NPC Phase 1: human-editable JSON tuning, 3D level navigation, and comment-preserving writer

# Task

- Task ID: session-4a0488ceeefd
- Session ID: session-4a0488ceeefd
- Owner: npc-tuning-build
- Focus: src/npc config/behavior-profiles.json config/npc-difficulty.json devscripts
- Summary: Moved NPC skill tiers and movement-technique values into hot-reloaded JSON, added the comment-preserving devscripts/npc-tune.py writer, the Phase 1 literal gate, resolved technique tuning for dash/bhop/air-strafe/slope-launch/rocket-jump, and 3D level-aware navigator arrival with climb/drop steps. Generation 1001 published; the shared prewarm stall was then fixed by rebuilding the stale recast-navigation cache pair (generation 1007), and the adoption crash by a coherent npc-header-dependent rebuild (generation 1009). Generation 1011 compiled the optional rocket-jump host path. `elite_npc` now uses the authored `elite_arsenal` weapon set so rocket jumps are reachable; `npc-tune.py` now handles profile-level and missing-nested-block edits. Runtime proof run in progress.
- Status: source/config/spec complete; generations 1007/1009/1011/1014 published; prewarm and adoption blockers closed with runtime evidence; generation 1014 proof run 20261203_235253 passed with 9 elite NPCs, elite_arsenal loadout, 674 rocket jumps, varied movement, live dash-chance and fire-cadence reload, and 0 crashes.
- Date, time, timezone: 2026-12-03T20:48:10+00:00
- Branch: checkpoint/one-checkout-condensation-20261111
- Base commit: 5803d2b7393b25a00df5ad488db1d2aac06cdbcf
- Final commit: 5803d2b7393b25a00df5ad488db1d2aac06cdbcf

# Runtime evidence (2026-12-03)

## Generation 1009/1011 movement and navigation (run 20261203_223110)

- 319 s online on mimita-pipes TDM, 9 NPCs, 0 crashes.
- `npc.technique` 21,815 samples: air_strafe 6003, walk 5873, down_dash 4080,
  dash 3102, slope_launch 1500, bhop 821, jump 436. Dash ~14%, not dominant.
- Movement medians: dash 164/min, bhop 23/min, down-dash 100/min, air-strafe
  gain 6.85 m/s, jump 42/min.
- `npc.nav.level-mismatch` 109, `npc.drop-step` 141, `npc.climb-step` 23;
  samples show 33-44 m vertical deltas and drop targets 4-10 m below the pipe.
- Server tick p50 6.58 ms, p95 17.84 ms, max 42.10 ms, 0 stalls >100 ms in the
  latest window.

## Rocket jump path (run 20261203_231515)

- Six `npc.rocket-jump` events: actor 1004, weapon `rocket_launcher`, hp 100,
  ammo ~660, ticks 619/871/1228/1480/1984/2887. No death within 5 s.
- Technique mix in that run: walk 190, air_strafe 96, dash 101, jump 31,
  down_dash 28, rocket_jump 6.
- This run used the duel-warmup bot and hot-swapped to generation 1012; the TDM
  team-roster NPCs did not spawn because the client never emitted
  `network.mode.active` (readiness blocker `issue-fa63aa4e218f`).

## Final build 1014 and proof run

- Attempt `game-dll-20261203T234658684512Z-4ad877`: published generation 1014,
  exit 0, 162.2 s, `build\game\generation-1014\game-g1014.dll`.
- `src/npc/npc.cpp` compiled in 56.5 s. The 94-dependant
  `npc-technique-tuning.h` fanout did not rebuild; two leftover network TUs from
  the timed-out attempt also compiled.
- Final behavior: `ultra_elite` `rocket_jump.min_health` 65,
  `optional_chance` 0.02, `elite_npc` uses `elite_arsenal`, and the optional
  gate uses `minHealth` directly.
- Proof run `20261203_235253` (mimita-pipes, `tdm npc elite`, 9 NPCs) was online
  477 s with 0 crashes:
  - 20 `npc.roster-profile-resolved` records, all `role=elite_npc`; 10 resolved
    to `tdm_ultra` and every record includes `rocket_launcher`.
  - `npc.rocket-jump` 674; samples use `projectile_rifle`, hp 100, ammo ~998.
    Two jumpers died 2.6 s and 3.5 s after a jump, both killed by an opponent's
    shotgun, not by self-damage.
  - Technique mix: walk 9274, air_strafe 6994, dash 5003, down_dash 3851,
    slope_launch 1929, bhop 1366, rocket_jump 674, jump 649. Dash ~17%, not
    dominant.
  - `npc.nav.level-mismatch` 266, `npc.drop-step` 329, `npc.climb-step` 69;
    samples show 28-58 m level changes.
  - Server tick p50 8.02 ms, p95 18.43 ms, max 29.06 ms, 0 over 100 ms.
  - Live edit: `npc-tune.py set tdm_ultra techniques.dash.optional_chance 0.08`
    changed `npc.technique.dash_chance` from 0.10 (rev 1) to 0.08 (rev 2);
    restored 0.10 and validated. Comments survived; `--self-test` passed.
  - Fire cadence confirmed: `big_shotgun` burst floor ~0.667 s at multiplier 1.5
    and ~0.507 s at 2.0, matching `1.0 / multiplier`; hot reload 70 ms after
    the write (`config_revision` 5 -> 6 -> 7). Shots/min rose less than the
    nominal 33% because target acquisition/LOS/reload gates most gaps.
  - Persisted measurements:
    `docs/measurements/20261203_235253-npc-phase1-segment0024.json` and
    `docs/measurements/20261203_235253-npc-phase1-steady.json` (the steady
    report starts at 23:54:00Z and excludes the initial load spike).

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
| `AGENTS.md` |  |  |  | git checkout -- AGENTS.md |
| `config/npc-difficulty.json` |  |  |  | git checkout -- config/npc-difficulty.json |
| `devscripts/blender-ai` |  |  |  | git checkout -- devscripts/blender-ai |
| `devscripts/dev_loop/gui.py` |  |  |  | git checkout -- devscripts/dev_loop/gui.py |
| `docs/ROUTER.md` |  |  |  | git checkout -- docs/ROUTER.md |
| `docs/changelog/2026-12-03/20261203_1928-rl-controls-trigger-and-pad.md` |  |  |  | git checkout -- docs/changelog/2026-12-03/20261203_1928-rl-controls-trigger-and-pad.md |
| `docs/changelog/2026-12-03/20261203_2020-session-lifecycle-invariants.md` |  |  |  | git checkout -- docs/changelog/2026-12-03/20261203_2020-session-lifecycle-invariants.md |
| `docs/handoffs/2026-12-03-session-lifecycle-continuation.md` |  |  |  | git checkout -- docs/handoffs/2026-12-03-session-lifecycle-continuation.md |
| `docs/issues/README.md` |  |  |  | git checkout -- docs/issues/README.md |
| `docs/issues/bug/20261121-dev-loop-reliability-degrades-under-high-cpu-or--issue-2a5c5da53565.md` |  |  |  | git checkout -- docs/issues/bug/20261121-dev-loop-reliability-degrades-under-high-cpu-or--issue-2a5c5da53565.md |
| `docs/issues/bug/20261124-gen576-fcs-client-never-observes-active-phase-wh-issue-d2a8614db704.md` |  |  |  | git checkout -- docs/issues/bug/20261124-gen576-fcs-client-never-observes-active-phase-wh-issue-d2a8614db704.md |
| `docs/issues/bug/20261203-vehicle-freeplay-isolated-run-rl-arena-player-sp-issue-5874787922c2.md` |  |  |  | git checkout -- docs/issues/bug/20261203-vehicle-freeplay-isolated-run-rl-arena-player-sp-issue-5874787922c2.md |
| `docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md` |  |  |  | git checkout -- docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md |
| `docs/issues/build-friction/20261203-wait-over-budget-game-dll-build-at-game-build-issue-604ef1363e3e.md` |  |  |  | git checkout -- docs/issues/build-friction/20261203-wait-over-budget-game-dll-build-at-game-build-issue-604ef1363e3e.md |
| `docs/issues/capability/20261203-implement-disaster-primitives-runtime-avalanche--issue-18d36b1868bd.md` |  |  |  | git checkout -- docs/issues/capability/20261203-implement-disaster-primitives-runtime-avalanche--issue-18d36b1868bd.md |
| `docs/issues/capability/20261203-implement-survive-the-disasters-core-first-playa-issue-397c6c6d0e90.md` |  |  |  | git checkout -- docs/issues/capability/20261203-implement-survive-the-disasters-core-first-playa-issue-397c6c6d0e90.md |
| `docs/issues/capability/20261203-npc-behavior-numbers-are-live-editable-and-npcs--issue-efeaa9effcc3.md` |  |  |  | git checkout -- docs/issues/capability/20261203-npc-behavior-numbers-are-live-editable-and-npcs--issue-efeaa9effcc3.md |
| `docs/issues/improvement/20261120-automatic-over-budget-wait-issues-and-proof-firs-issue-9a4503f6ed68.md` |  |  |  | git checkout -- docs/issues/improvement/20261120-automatic-over-budget-wait-issues-and-proof-firs-issue-9a4503f6ed68.md |
| `docs/issues/improvement/20261120-end-to-end-mimita-development-and-networking-con-issue-cf9cd77eb056.md` |  |  |  | git checkout -- docs/issues/improvement/20261120-end-to-end-mimita-development-and-networking-con-issue-cf9cd77eb056.md |
| `docs/issues/improvement/20261120-runtime-registry-and-build-to-proof-links-issue-b396205aaecf.md` |  |  |  | git checkout -- docs/issues/improvement/20261120-runtime-registry-and-build-to-proof-links-issue-b396205aaecf.md |
| `docs/issues/tech-debt/20261122-wait-issue-reason-field-stores-raw-truncated-wor-issue-6e08d89b55e3.md` |  |  |  | git checkout -- docs/issues/tech-debt/20261122-wait-issue-reason-field-stores-raw-truncated-wor-issue-6e08d89b55e3.md |
| `docs/specs/dev-loop/dashboard.md` |  |  |  | git checkout -- docs/specs/dev-loop/dashboard.md |
| `docs/specs/gamemodes/disaster-primitives.md` |  |  |  | git checkout -- docs/specs/gamemodes/disaster-primitives.md |
| `docs/specs/gamemodes/vehicle-arena.md` |  |  |  | git checkout -- docs/specs/gamemodes/vehicle-arena.md |
| `docs/specs/npc-behavior/npc-behavior.md` |  |  |  | git checkout -- docs/specs/npc-behavior/npc-behavior.md |
| `docs/specs/npc-behavior/npc-tuning-inventory.md` |  |  |  | git checkout -- docs/specs/npc-behavior/npc-tuning-inventory.md |
| `src/gamemode/disaster-primitives.h` |  |  |  | git checkout -- src/gamemode/disaster-primitives.h |
| `src/network/server-gamemode.cpp` |  |  |  | git checkout -- src/network/server-gamemode.cpp |
| `src/npc/npc-behavior.cpp` |  |  |  | git checkout -- src/npc/npc-behavior.cpp |
| `src/npc/npc-combat.cpp` |  |  |  | git checkout -- src/npc/npc-combat.cpp |
| `src/npc/npc-navigator.cpp` |  |  |  | git checkout -- src/npc/npc-navigator.cpp |
| `src/npc/npc-technique-tuning.h` |  |  |  | git checkout -- src/npc/npc-technique-tuning.h |
| `src/npc/npc-traversal.cpp` |  |  |  | git checkout -- src/npc/npc-traversal.cpp |
| `src/npc/npc.cpp` |  |  |  | git checkout -- src/npc/npc.cpp |
| `config/coverage/npc-tuning-literals.json` |  |  |  | Remove-Item -LiteralPath 'config/coverage/npc-tuning-literals.json' |
| `devscripts/check-npc-tuning-literals.py` |  |  |  | Remove-Item -LiteralPath 'devscripts/check-npc-tuning-literals.py' |
| `devscripts/dev-profiles/survive-core.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/dev-profiles/survive-core.json' |
| `devscripts/npc-tune.py` |  |  |  | Remove-Item -LiteralPath 'devscripts/npc-tune.py' |
| `docs/handoffs/2026-12-03-npc-live-tuning-phase1-handoff.md` |  |  |  | Remove-Item -LiteralPath 'docs/handoffs/2026-12-03-npc-live-tuning-phase1-handoff.md' |
| `docs/issues/build-friction/20261203-wait-over-budget-game-dll-build-at-game-build-issue-494144c862c7.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261203-wait-over-budget-game-dll-build-at-game-build-issue-494144c862c7.md' |
| `docs/issues/improvement/20261203-replace-main-agent-build-waiting-with-a-first-cl-issue-15e04a1c9d6e.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/improvement/20261203-replace-main-agent-build-waiting-with-a-first-cl-issue-15e04a1c9d6e.md' |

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

- Owner: npc-tuning-build
- Focus: src/npc config/behavior-profiles.json config/npc-difficulty.json devscripts
- Files to check:
- What another agent should not redo:
- Next exact step:

# Automatic evidence

- Branch/base/final: checkpoint/one-checkout-condensation-20261111 / 5803d2b7393b25a00df5ad488db1d2aac06cdbcf / 5803d2b7393b25a00df5ad488db1d2aac06cdbcf
- Git status: captured below
- Diff stat: captured below
- Build identity: {"dev_loop": {"build_authority": "dev-loop", "build_status": "published_stale", "latest_build_stale": true, "latest_successful_build": "2026-12-02T11:50:21.385428Z", "latest_successful_build_id": "2026-12-02T11:50:21.385428Z:2ebde52820fbe42c290db210dc9033ba0d8bea6b4865ac92ca22940ba8cb37c5", "latest_successful_source_generation": 19}, "game_current": {"build_mode": "debug", "code_hash": "e4cb7eb00d71962aa45b2386f865361d232d63fef8275b172b7ee9d054368047", "dll": "build\\game\\generation-993\\game-g993.dll", "generation": 993, "revision": "a5e269874798edd2fca280439bff637dbd1409903ef053a5ae87d8c6f43b8ba1", "status": "ok"}, "game_ready": {"dll": "build\\game\\generation-993\\game-g993.dll", "generation": 993, "published_utc": "2026-12-03T19:45:13.950Z", "revision": "a5e269874798edd2fca280439bff637dbd1409903ef053a5ae87d8c6f43b8ba1", "status": "ready"}, "progress": {"elapsed_s": 104.614, "phase": "compiling", "updated_utc": "2026-12-03T19:03:14.937Z"}}
- Generation: 993
- Artifact: build\game\generation-993\game-g993.dll
- Journal path: C:\mimita-v9\logs\2026-12-03\20261203_193622_01\dev-loop\events.jsonl
- Session ID: session-4a0488ceeefd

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
M AGENTS.md
 M config/npc-difficulty.json
 m devscripts/blender-ai
 M devscripts/dev_loop/gui.py
 M docs/ROUTER.md
 M docs/changelog/2026-12-03/20261203_1928-rl-controls-trigger-and-pad.md
 M docs/changelog/2026-12-03/20261203_2020-session-lifecycle-invariants.md
 M docs/handoffs/2026-12-03-session-lifecycle-continuation.md
 M docs/issues/README.md
 M docs/issues/bug/20261121-dev-loop-reliability-degrades-under-high-cpu-or--issue-2a5c5da53565.md
 M docs/issues/bug/20261124-gen576-fcs-client-never-observes-active-phase-wh-issue-d2a8614db704.md
 M docs/issues/bug/20261203-vehicle-freeplay-isolated-run-rl-arena-player-sp-issue-5874787922c2.md
 M docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md
 M docs/issues/build-friction/20261203-wait-over-budget-game-dll-build-at-game-build-issue-604ef1363e3e.md
 M docs/issues/capability/20261203-implement-disaster-primitives-runtime-avalanche--issue-18d36b1868bd.md
 M docs/issues/capability/20261203-implement-survive-the-disasters-core-first-playa-issue-397c6c6d0e90.md
 M docs/issues/capability/20261203-npc-behavior-numbers-are-live-editable-and-npcs--issue-efeaa9effcc3.md
 M docs/issues/improvement/20261120-automatic-over-budget-wait-issues-and-proof-firs-issue-9a4503f6ed68.md
 M docs/issues/improvement/20261120-end-to-end-mimita-development-and-networking-con-issue-cf9cd77eb056.md
 M docs/issues/improvement/20261120-runtime-registry-and-build-to-proof-links-issue-b396205aaecf.md
 M docs/issues/tech-debt/20261122-wait-issue-reason-field-stores-raw-truncated-wor-issue-6e08d89b55e3.md
 M docs/specs/dev-loop/dashboard.md
 M docs/specs/gamemodes/disaster-primitives.md
 M docs/specs/gamemodes/vehicle-arena.md
 M docs/specs/npc-behavior/npc-behavior.md
 M docs/specs/npc-behavior/npc-tuning-inventory.md
 M src/gamemode/disaster-primitives.h
 M src/network/server-gamemode.cpp
 M src/npc/npc-behavior.cpp
 M src/npc/npc-combat.cpp
 M src/npc/npc-navigator.cpp
 M src/npc/npc-technique-tuning.h
 M src/npc/npc-traversal.cpp
 M src/npc/npc.cpp
?? config/coverage/npc-tuning-literals.json
?? devscripts/check-npc-tuning-literals.py
?? devscripts/dev-profiles/survive-core.json
?? devscripts/npc-tune.py
?? docs/handoffs/2026-12-03-npc-live-tuning-phase1-handoff.md
?? docs/issues/build-friction/20261203-wait-over-budget-game-dll-build-at-game-build-issue-494144c862c7.md
?? docs/issues/improvement/20261203-replace-main-agent-build-waiting-with-a-first-cl-issue-15e04a1c9d6e.md
```

## Captured diff stat

```text
AGENTS.md                                          |  13 +
 config/npc-difficulty.json                         |   5 +
 devscripts/blender-ai                              |   0
 devscripts/dev_loop/gui.py                         |   9 +-
 docs/ROUTER.md                                     |   2 +-
 .../20261203_1928-rl-controls-trigger-and-pad.md   |   3 +
 .../20261203_2020-session-lifecycle-invariants.md  |  18 +-
 .../2026-12-03-session-lifecycle-continuation.md   |  21 +-
 docs/issues/README.md                              |  20 +-
 ...grades-under-high-cpu-or--issue-2a5c5da53565.md |   8 +
 ...-observes-active-phase-wh-issue-d2a8614db704.md |  48 ++++
 ...ed-run-rl-arena-player-sp-issue-5874787922c2.md |  26 ++
 ...kes-dispatch-late-codex-p-issue-84c584957e65.md |  15 ++
 ...e-dll-build-at-game-build-issue-604ef1363e3e.md |  26 ++
 ...itives-runtime-avalanche--issue-18d36b1868bd.md |  48 ++++
 ...isasters-core-first-playa-issue-397c6c6d0e90.md |  16 ++
 ...e-live-editable-and-npcs--issue-efeaa9effcc3.md | 271 +++++++++++++++++++++
 ...ait-issues-and-proof-firs-issue-9a4503f6ed68.md |  10 +
 ...opment-and-networking-con-issue-cf9cd77eb056.md |  46 ++++
 ...-and-build-to-proof-links-issue-b396205aaecf.md |  12 +
 ...-stores-raw-truncated-wor-issue-6e08d89b55e3.md |  18 ++
 docs/specs/dev-loop/dashboard.md                   |  14 +-
 docs/specs/gamemodes/disaster-primitives.md        |   7 +
 docs/specs/gamemodes/vehicle-arena.md              |   6 +-
 docs/specs/npc-behavior/npc-behavior.md            |   2 +-
 docs/specs/npc-behavior/npc-tuning-inventory.md    |   5 +
 src/gamemode/disaster-primitives.h                 |   1 -
 src/network/server-gamemode.cpp                    |   2 +-
 src/npc/npc-behavior.cpp                           |  12 +
 src/npc/npc-combat.cpp                             |   7 +-
 src/npc/npc-navigator.cpp                          |   6 +-
 src/npc/npc-technique-tuning.h                     |   2 +
 src/npc/npc-traversal.cpp                          |   5 +-
 src/npc/npc.cpp                                    |  85 ++++++-
 34 files changed, 742 insertions(+), 47 deletions(-)
```

## Captured changed paths

```text
M	AGENTS.md
M	config/npc-difficulty.json
M	devscripts/blender-ai
M	devscripts/dev_loop/gui.py
M	docs/ROUTER.md
M	docs/changelog/2026-12-03/20261203_1928-rl-controls-trigger-and-pad.md
M	docs/changelog/2026-12-03/20261203_2020-session-lifecycle-invariants.md
M	docs/handoffs/2026-12-03-session-lifecycle-continuation.md
M	docs/issues/README.md
M	docs/issues/bug/20261121-dev-loop-reliability-degrades-under-high-cpu-or--issue-2a5c5da53565.md
M	docs/issues/bug/20261124-gen576-fcs-client-never-observes-active-phase-wh-issue-d2a8614db704.md
M	docs/issues/bug/20261203-vehicle-freeplay-isolated-run-rl-arena-player-sp-issue-5874787922c2.md
M	docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md
M	docs/issues/build-friction/20261203-wait-over-budget-game-dll-build-at-game-build-issue-604ef1363e3e.md
M	docs/issues/capability/20261203-implement-disaster-primitives-runtime-avalanche--issue-18d36b1868bd.md
M	docs/issues/capability/20261203-implement-survive-the-disasters-core-first-playa-issue-397c6c6d0e90.md
M	docs/issues/capability/20261203-npc-behavior-numbers-are-live-editable-and-npcs--issue-efeaa9effcc3.md
M	docs/issues/improvement/20261120-automatic-over-budget-wait-issues-and-proof-firs-issue-9a4503f6ed68.md
M	docs/issues/improvement/20261120-end-to-end-mimita-development-and-networking-con-issue-cf9cd77eb056.md
M	docs/issues/improvement/20261120-runtime-registry-and-build-to-proof-links-issue-b396205aaecf.md
M	docs/issues/tech-debt/20261122-wait-issue-reason-field-stores-raw-truncated-wor-issue-6e08d89b55e3.md
M	docs/specs/dev-loop/dashboard.md
M	docs/specs/gamemodes/disaster-primitives.md
M	docs/specs/gamemodes/vehicle-arena.md
M	docs/specs/npc-behavior/npc-behavior.md
M	docs/specs/npc-behavior/npc-tuning-inventory.md
M	src/gamemode/disaster-primitives.h
M	src/network/server-gamemode.cpp
M	src/npc/npc-behavior.cpp
M	src/npc/npc-combat.cpp
M	src/npc/npc-navigator.cpp
M	src/npc/npc-technique-tuning.h
M	src/npc/npc-traversal.cpp
M	src/npc/npc.cpp
```

## Final files changed by this session

| File | Why |
|---|---|
| `config/behavior-profiles.json` | skill tiers, technique numbers, `ultra_elite` min_health 65 / optional rocket 0.02, profile override 0.10 |
| `config/npc-difficulty.json` | global technique fallback and Phase 1 movement numbers |
| `config/roles.json` | `elite_npc` uses the authored `elite_arsenal` loadout |
| `config/coverage/npc-tuning-literals.json` | Phase 1 literal baseline |
| `src/npc/npc-technique-tuning.h` | typed tuning reader and dash ability cooldowns |
| `src/npc/npc-behavior.cpp` | JSON parse/resolve for tiers and techniques |
| `src/npc/npc.cpp` | optional rocket jump, technique event, 3D navigation hooks |
| `src/npc/npc-traversal.cpp` | traversal tuning and optional dash cooldown |
| `src/npc/npc-combat.cpp` | rocket-jump self-launch tuning |
| `src/npc/npc-navigator.cpp` | 3D arrival, drop step, level-mismatch evidence |
| `devscripts/npc-tune.py` | comment-preserving editor, profile-level and nested-block support |
| `devscripts/check-npc-tuning-literals.py` | literal gate |
| `docs/specs/npc-behavior/npc-behavior.md` | normative contract and 3D navigation |
| `docs/specs/npc-behavior/npc-tuning-inventory.md` | Phase 1 value inventory |
| `docs/handoffs/2026-12-03-npc-live-tuning-phase1-handoff.md` | continuation record |
| `docs/measurements/20261203_235253-npc-phase1-*.json` | persisted proof measurements |

## Captured build identity

```json
{
  "dev_loop": {
    "build_authority": "dev-loop",
    "build_status": "published_current",
    "latest_build_stale": false,
    "latest_successful_build": "2026-12-03T23:46:58.684512Z",
    "latest_successful_build_id": "game-dll-20261203T234658684512Z-4ad877",
    "game_generation": 1014
  },
  "game_current": {
    "build_mode": "debug",
    "code_hash": "5bdfa7b77cd69f9070122fe9835f85f2b818da9ce12b1cf5677a67370c88453d",
    "dll": "build\\game\\generation-1014\\game-g1014.dll",
    "generation": 1014,
    "revision": "e01a45d4493ed371a69a6fec49f431db63d01b066ad86e992622840942cb8b61",
    "status": "ok"
  },
  "game_ready": {
    "dll": "build\\game\\generation-1014\\game-g1014.dll",
    "generation": 1014,
    "published_utc": "2026-12-03T23:49:40.083Z",
    "revision": "e01a45d4493ed371a69a6fec49f431db63d01b066ad86e992622840942cb8b61",
    "status": "ready"
  },
  "proof_run": {
    "run_id": "20261203_235253",
    "status": "stopped_after_proof",
    "online_seconds": 477,
    "npcs": 9,
    "crashes": 0
  }
}
```
