// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Overseer stale approved build request review

# Task

- Task ID: session-237f7e85205e
- Session ID: session-237f7e85205e
- Owner: agent-mimita-overseer
- Focus: oversight
- Summary: Found an approved stale console request, which became superseded; the RL request then entered the root dev-loop build. Recorded late note timing, 157-source header fanout, and co-consumption of the superseded console note; notified both owners and delegated terminal observation. No build/process controls or compiler inputs changed by oversight.
- Status: RL attempt game-dll-20261207T202924491202Z-66e9f3 building; no terminal result yet
- Date, time, timezone: 2026-12-07T20:26:58+00:00
- Branch: codex/creative-studio
- Base commit: 85edd64bb811f53c4cd04ce12a2ecf770c0998be
- Final commit: 85edd64bb811f53c4cd04ce12a2ecf770c0998be

# Pre-existing changes

- Exact status output:
- Files not created or modified by this session:

# Requested behavior

- Monitor approved/queued/running build authority and route blockers without starting an unauthorized or competing build.

## Follow-up evidence from the same activation

- Request 510 (`build-request-8a7cf301874f`, console owner) transitioned to `superseded`, reason `stale_no_update`, with no build attempt or generation.
- Request 511 (`build-request-38e515c5f69f`, RL owner) transitioned through queue to `building` in the root dev-loop. Attempt: `game-dll-20261207T202924491202Z-66e9f3`; generation remains unassigned. Dev-loop reports revision `6e19e61b33538429c5130523e0c0c8d6783ebc49ecc03367062e611befe5b1d5`, 730 sources and 8 jobs. First compile error, postmortem, terminal status and runtime proof are not available yet.
- Direct timestamps: RL build note `a5e4dcc0961b` was created 20:28:21.651Z, after modified request compiler inputs were last written (20:21:15Z through 20:28:07.669Z), but before build start at 20:29:24Z. This missed the before-first-compiler-input-save gate.
- The same consumed-note directory contains superseded console note `20ef0cc20bab` for `src/game/game-input-module.cpp`; request 511's path list excludes that file. Both owners were notified to preserve attribution and audit published `changed_sources`. This does not prove console behavior.
- `python devscripts/dependency_graph.py --affected src/camera.h` confirms 157 affected sources. `AGENTS.md` requires human/root review above 100; no review evidence was found in the coordinator or issue record.

# Decision record (required for every source or config change)

No source/config was changed. The generated whole-checkout snapshot includes unrelated pre-existing dirty source/spec files that this task did not edit. Chosen option: record the stale approved permit against its owning console issue and ask its owner to explicitly run or release/amend it; inform the RL agent not to consume it. Rejected alternative: start another request or use the existing approval for RL files, rejected because existing permit authorizes different paths and build policy allows one approved/queued/building request at a time. Why this option: it preserves request ownership and avoids a build that would combine unrelated notes/paths without approval. Falsifiable check: coordinator state shows the console request terminal (published or released/amended) before any distinct RL build request is made; then the RL request has its own approved permit and build note attached to its changed files. Rollback: remove only the new issue discussion note/message if the request record proves not stale; do not mutate another agent's request or note.

# Specification alignment

- Current specification paths: `AGENTS.md` build approval gate 0; issue `issue-433863e8495b`; issue `issue-76c1a6c2ff82`.
- Exact requirements: only the root dev-loop builds; no second request while one is approved, queued or building; each build has an approved request and matching note; peer ownership must be coordinated.
- Why this action follows the specification: observed request path ownership and pending note were preserved; signal asks its owner; RL owner was told not to reuse it.
- Conflicts or decisions: dev-loop says no active build while coordinator still has one approved request. The request owner's current intent is unknown; no automatic release was attempted.

# Exact implementation changes

## Durable coordination updates (no compiler-input edits)

- Paths/issues: `issue-433863e8495b` received the stuck-approval observation; `issue-76c1a6c2ff82` received the RL-specific build constraint; `issue-34969db31bf6` is the oversight coordination issue. Message/signal routed to `console-all-windows` and `rl-physics-p0-p6`.
- Old content or behavior: one approved console request and note were present; active RL agent's current activity still said session started/planning.
- New content or behavior: owner has a bounded ask to confirm run versus release/amend; RL implementer knows not to consume the permit. No request status was changed.
- Reason: prevent unsafe or unapproved cross-agent compilation.
- Why unrelated behavior is preserved: no code/config/spec edits, build, process launch, or stop occurred.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `ROADMAP.md` |  |  |  | git checkout -- ROADMAP.md |
| `config/cameras/vehicle-camera.json` |  |  |  | git checkout -- config/cameras/vehicle-camera.json |
| `config/maps/rl_arena.json` |  |  |  | git checkout -- config/maps/rl_arena.json |
| `config/vehicle-profiles/rl_soccar.json` |  |  |  | git checkout -- config/vehicle-profiles/rl_soccar.json |
| `config/vehicle-profiles/rl_soccar_freeplay.json` |  |  |  | git checkout -- config/vehicle-profiles/rl_soccar_freeplay.json |
| `devscripts/blender-ai` |  |  |  | git checkout -- devscripts/blender-ai |
| `docs/architecture/naming/canonical-names.md` |  |  |  | git checkout -- docs/architecture/naming/canonical-names.md |
| `docs/changelog/2026-12-07/20261207_193759-overseer-performance-evidence-journal-sample-and-build-request-watch.md` |  |  |  | git checkout -- docs/changelog/2026-12-07/20261207_193759-overseer-performance-evidence-journal-sample-and-build-request-watch.md |
| `docs/issues/README.md` |  |  |  | git checkout -- docs/issues/README.md |
| `docs/issues/bug/20261207-open-the-in-game-console-from-every-window-state-issue-433863e8495b.md` |  |  |  | git checkout -- docs/issues/bug/20261207-open-the-in-game-console-from-every-window-state-issue-433863e8495b.md |
| `docs/issues/build-friction/20261122-wait-over-budget-exe-build-at-setup-issue-34969db31bf6.md` |  |  |  | git checkout -- docs/issues/build-friction/20261122-wait-over-budget-exe-build-at-setup-issue-34969db31bf6.md |
| `docs/issues/capability/20261120-any-device-normalized-input-for-gameplay-and-cre-issue-22e043046cd0.md` |  |  |  | git checkout -- docs/issues/capability/20261120-any-device-normalized-input-for-gameplay-and-cre-issue-22e043046cd0.md |
| `docs/issues/capability/20261121-long-horizon-vr-cross-platform-live-creator-and--issue-5534074d9309.md` |  |  |  | git checkout -- docs/issues/capability/20261121-long-horizon-vr-cross-platform-live-creator-and--issue-5534074d9309.md |
| `docs/issues/capability/20261204-rl-freeplay-car-ball-1-1-physics-contract-rocket-issue-9a83c12db29a.md` |  |  |  | git checkout -- docs/issues/capability/20261204-rl-freeplay-car-ball-1-1-physics-contract-rocket-issue-9a83c12db29a.md |
| `docs/issues/capability/20261206-automated-60-hz-240-fps-acceptance-gate-for-the--issue-e69d9b2c3837.md` |  |  |  | git checkout -- docs/issues/capability/20261206-automated-60-hz-240-fps-acceptance-gate-for-the--issue-e69d9b2c3837.md |
| `docs/issues/capability/20261207-all-mode-performance-and-rocket-league-regressio-issue-f7be57b463a0.md` |  |  |  | git checkout -- docs/issues/capability/20261207-all-mode-performance-and-rocket-league-regressio-issue-f7be57b463a0.md |
| `docs/issues/capability/20261207-rocket-league-end-to-end-implementation-backlog-issue-76c1a6c2ff82.md` |  |  |  | git checkout -- docs/issues/capability/20261207-rocket-league-end-to-end-implementation-backlog-issue-76c1a6c2ff82.md |
| `docs/issues/improvement/20261120-end-to-end-mimita-development-and-networking-con-issue-cf9cd77eb056.md` |  |  |  | git checkout -- docs/issues/improvement/20261120-end-to-end-mimita-development-and-networking-con-issue-cf9cd77eb056.md |
| `docs/issues/improvement/20261120-measure-storage-usage-and-keep-log-retention-bou-issue-3f776ce60511.md` |  |  |  | git checkout -- docs/issues/improvement/20261120-measure-storage-usage-and-keep-log-retention-bou-issue-3f776ce60511.md |
| `docs/issues/improvement/20261121-review-and-sort-the-new-autonomy-vehicle-and-pla-issue-4392f56334ef.md` |  |  |  | git checkout -- docs/issues/improvement/20261121-review-and-sort-the-new-autonomy-vehicle-and-pla-issue-4392f56334ef.md |
| `docs/specs/creator-tools/code-editor.md` |  |  |  | git checkout -- docs/specs/creator-tools/code-editor.md |
| `docs/specs/entity-editor/entity-editor.md` |  |  |  | git checkout -- docs/specs/entity-editor/entity-editor.md |
| `docs/specs/input/input-router.md` |  |  |  | git checkout -- docs/specs/input/input-router.md |
| `docs/specs/mods/luau-scripting.md` |  |  |  | git checkout -- docs/specs/mods/luau-scripting.md |
| `docs/specs/world-projects/world-projects.md` |  |  |  | git checkout -- docs/specs/world-projects/world-projects.md |
| `src/camera.cpp` |  |  |  | git checkout -- src/camera.cpp |
| `src/camera.h` |  |  |  | git checkout -- src/camera.h |
| `src/engine/engine-tick-camera.cpp` |  |  |  | git checkout -- src/engine/engine-tick-camera.cpp |
| `src/gamemode/arena-ball.cpp` |  |  |  | git checkout -- src/gamemode/arena-ball.cpp |
| `src/gamemode/map-config.cpp` |  |  |  | git checkout -- src/gamemode/map-config.cpp |
| `src/gamemode/map-config.h` |  |  |  | git checkout -- src/gamemode/map-config.h |
| `src/network/multiplayer-physical-entities.cpp` |  |  |  | git checkout -- src/network/multiplayer-physical-entities.cpp |
| `src/network/physical-entity-replication.cpp` |  |  |  | git checkout -- src/network/physical-entity-replication.cpp |
| `src/network/server-packet-chat.cpp` |  |  |  | git checkout -- src/network/server-packet-chat.cpp |
| `src/physics/physical-entity.cpp` |  |  |  | git checkout -- src/physics/physical-entity.cpp |
| `src/physics/physical-entity.h` |  |  |  | git checkout -- src/physics/physical-entity.h |
| `src/vehicles/vehicle-profile.cpp` |  |  |  | git checkout -- src/vehicles/vehicle-profile.cpp |
| `src/vehicles/vehicle-profile.h` |  |  |  | git checkout -- src/vehicles/vehicle-profile.h |
| `src/vehicles/vehicle-system.cpp` |  |  |  | git checkout -- src/vehicles/vehicle-system.cpp |
| `src/vehicles/vehicle-types.h` |  |  |  | git checkout -- src/vehicles/vehicle-types.h |
| `docs/changelog/2026-12-07/20261207_194901-one-command-240-fps-and-60-hz-test-proposal.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-07/20261207_194901-one-command-240-fps-and-60-hz-test-proposal.md' |
| `docs/changelog/2026-12-07/20261207_200026-rocket-league-journal-volume-and-trace-attribution.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-07/20261207_200026-rocket-league-journal-volume-and-trace-attribution.md' |
| `docs/changelog/2026-12-07/20261207_201044-rl-physics-first-controls-and-performance-handoff.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-07/20261207_201044-rl-physics-first-controls-and-performance-handoff.md' |
| `docs/changelog/2026-12-07/20261207_201336-overseer-rl-journal-growth-follow-up.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-07/20261207_201336-overseer-rl-journal-growth-follow-up.md' |
| `docs/changelog/2026-12-07/20261207_202132-overseer-rl-wall-contact-and-journal-freshness-follow-up.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-07/20261207_202132-overseer-rl-wall-contact-and-journal-freshness-follow-up.md' |
| `docs/changelog/2026-12-07/20261207_202500-controller-shooter-input-spec.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-07/20261207_202500-controller-shooter-input-spec.md' |
| `docs/handoffs/2026-12-07-rl-physics-first-controls-and-performance-handoff.md` |  |  |  | Remove-Item -LiteralPath 'docs/handoffs/2026-12-07-rl-physics-first-controls-and-performance-handoff.md' |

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

- Focused skill paths and results: mandatory activation checks run; direct board command returned database locked, while sync/dev-loop status were available.
- Tests and exact commands: read-only `python devscripts/agent-coord.py build list`, `python devscripts/dev-loop.py --status`, pending build-note inventory; bounded `agent-signal.py` sent.
- Build status: request 510 superseded; request 511 building under root dev-loop, attempt `game-dll-20261207T202924491202Z-66e9f3`; no generation/error/postmortem yet. No build was requested or started by oversight.
- Runtime or hot-reload evidence: none for this change; old RL run is stale and no behavior proof exists. No runtime process was controlled.
- Output files: issue notes/messages in `issue-433863e8495b` and `issue-76c1a6c2ff82`; bounded signal to `console-all-windows`; observer `/root/watch_rl_build_511`; this changelog.

# Measured evidence

- Before values: request 510 was approved; request 511 queued on resource pressure.
- After values: request 510 superseded; request 511 building; dev-loop reported 730 sources and 8 jobs, CPU 41.03%, RAM 4264.9 MB. These are status samples, not a matched resource-pressure baseline.
- Timestamps: request 510 approved 04:43:57Z and superseded 20:28:28Z; request 511 created 20:28:27Z and started 20:29:24Z; status last read around 20:33Z.
- Tick/frame/network measurements: none; generation and runtime proof are pending.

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

- Owner: agent-mimita-overseer
- Focus: oversight
- Files to check:
- What another agent should not redo:
- Next exact step:

# Automatic evidence

- Branch/base/final: codex/creative-studio / 85edd64bb811f53c4cd04ce12a2ecf770c0998be / 85edd64bb811f53c4cd04ce12a2ecf770c0998be
- Git status: captured below
- Diff stat: captured below
- Build identity: {"dev_loop": {"build_authority": "dev-loop", "build_status": "published_stale", "latest_build_stale": true, "latest_successful_build": "2026-12-06T19:03:00.569282Z", "latest_successful_build_id": "2026-12-06T19:03:00.569282Z:932e6f5d13b5e7eb074e3fa18d83c02a8a72de1b80bf014ce6ef738165faed2f", "latest_successful_source_generation": 5}, "game_current": {"build_mode": "debug", "code_hash": "91e441a40e180d394fecedae16d37a24ccc5aaa4d1596b007795221709046ea8", "dll": "build\\game\\generation-1092\\game-g1092.dll", "generation": 1092, "revision": "6963dee4d827d72d72740440d9825a67018bb98477b4b253af7a5735d9a58cc0", "status": "ok"}, "game_ready": {"dll": "build\\game\\generation-1092\\game-g1092.dll", "generation": 1092, "published_utc": "2026-12-06T23:20:42.429Z", "revision": "6963dee4d827d72d72740440d9825a67018bb98477b4b253af7a5735d9a58cc0", "status": "ready"}, "progress": {"compiled": 20, "elapsed_s": 262.01, "phase": "build_complete", "result": "success", "skipped": 67, "updated_utc": "2026-12-06T19:02:57.551Z"}}
- Generation: 1092
- Artifact: build\game\generation-1092\game-g1092.dll
- Journal path: C:\mimita-v9\logs\2026-12-07\20261207_190347_01\server-01\events.jsonl
- Session ID: session-237f7e85205e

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
M ROADMAP.md
 M config/cameras/vehicle-camera.json
 M config/maps/rl_arena.json
 M config/vehicle-profiles/rl_soccar.json
 M config/vehicle-profiles/rl_soccar_freeplay.json
 m devscripts/blender-ai
 M docs/architecture/naming/canonical-names.md
 M docs/changelog/2026-12-07/20261207_193759-overseer-performance-evidence-journal-sample-and-build-request-watch.md
 M docs/issues/README.md
 M docs/issues/bug/20261207-open-the-in-game-console-from-every-window-state-issue-433863e8495b.md
 M docs/issues/build-friction/20261122-wait-over-budget-exe-build-at-setup-issue-34969db31bf6.md
 M docs/issues/capability/20261120-any-device-normalized-input-for-gameplay-and-cre-issue-22e043046cd0.md
 M docs/issues/capability/20261121-long-horizon-vr-cross-platform-live-creator-and--issue-5534074d9309.md
 M docs/issues/capability/20261204-rl-freeplay-car-ball-1-1-physics-contract-rocket-issue-9a83c12db29a.md
 M docs/issues/capability/20261206-automated-60-hz-240-fps-acceptance-gate-for-the--issue-e69d9b2c3837.md
 M docs/issues/capability/20261207-all-mode-performance-and-rocket-league-regressio-issue-f7be57b463a0.md
 M docs/issues/capability/20261207-rocket-league-end-to-end-implementation-backlog-issue-76c1a6c2ff82.md
 M docs/issues/improvement/20261120-end-to-end-mimita-development-and-networking-con-issue-cf9cd77eb056.md
 M docs/issues/improvement/20261120-measure-storage-usage-and-keep-log-retention-bou-issue-3f776ce60511.md
 M docs/issues/improvement/20261121-review-and-sort-the-new-autonomy-vehicle-and-pla-issue-4392f56334ef.md
 M docs/specs/creator-tools/code-editor.md
 M docs/specs/entity-editor/entity-editor.md
 M docs/specs/input/input-router.md
 M docs/specs/mods/luau-scripting.md
 M docs/specs/world-projects/world-projects.md
 M src/camera.cpp
 M src/camera.h
 M src/engine/engine-tick-camera.cpp
 M src/gamemode/arena-ball.cpp
 M src/gamemode/map-config.cpp
 M src/gamemode/map-config.h
 M src/network/multiplayer-physical-entities.cpp
 M src/network/physical-entity-replication.cpp
 M src/network/server-packet-chat.cpp
 M src/physics/physical-entity.cpp
 M src/physics/physical-entity.h
 M src/vehicles/vehicle-profile.cpp
 M src/vehicles/vehicle-profile.h
 M src/vehicles/vehicle-system.cpp
 M src/vehicles/vehicle-types.h
?? docs/changelog/2026-12-07/20261207_194901-one-command-240-fps-and-60-hz-test-proposal.md
?? docs/changelog/2026-12-07/20261207_200026-rocket-league-journal-volume-and-trace-attribution.md
?? docs/changelog/2026-12-07/20261207_201044-rl-physics-first-controls-and-performance-handoff.md
?? docs/changelog/2026-12-07/20261207_201336-overseer-rl-journal-growth-follow-up.md
?? docs/changelog/2026-12-07/20261207_202132-overseer-rl-wall-contact-and-journal-freshness-follow-up.md
?? docs/changelog/2026-12-07/20261207_202500-controller-shooter-input-spec.md
?? docs/handoffs/2026-12-07-rl-physics-first-controls-and-performance-handoff.md
```

## Captured diff stat

```text
ROADMAP.md                                         |  39 ++++
 config/cameras/vehicle-camera.json                 |  27 ++-
 config/maps/rl_arena.json                          |   4 +-
 config/vehicle-profiles/rl_soccar.json             |   9 +
 config/vehicle-profiles/rl_soccar_freeplay.json    |   9 +
 devscripts/blender-ai                              |   0
 docs/architecture/naming/canonical-names.md        |   3 +-
 ...dence-journal-sample-and-build-request-watch.md |  43 ++--
 docs/issues/README.md                              |  16 +-
 ...e-from-every-window-state-issue-433863e8495b.md |   6 +
 ...budget-exe-build-at-setup-issue-34969db31bf6.md |  30 +++
 ...nput-for-gameplay-and-cre-issue-22e043046cd0.md |   6 +
 ...latform-live-creator-and--issue-5534074d9309.md |   6 +
 ...1-physics-contract-rocket-issue-9a83c12db29a.md |  16 ++
 ...-acceptance-gate-for-the--issue-e69d9b2c3837.md |  10 +
 ...d-rocket-league-regressio-issue-f7be57b463a0.md |  22 ++
 ...nd-implementation-backlog-issue-76c1a6c2ff82.md |  40 ++++
 ...opment-and-networking-con-issue-cf9cd77eb056.md |  12 +
 ...nd-keep-log-retention-bou-issue-3f776ce60511.md |  66 ++++++
 ...-autonomy-vehicle-and-pla-issue-4392f56334ef.md |   6 +
 docs/specs/creator-tools/code-editor.md            |  66 ++++++
 docs/specs/entity-editor/entity-editor.md          |  96 +++++++-
 docs/specs/input/input-router.md                   | 259 +++++++++++++++++++++
 docs/specs/mods/luau-scripting.md                  |  86 ++++++-
 docs/specs/world-projects/world-projects.md        |  68 ++++++
 src/camera.cpp                                     |  19 ++
 src/camera.h                                       |   5 +
 src/engine/engine-tick-camera.cpp                  | 221 +++++++++++++-----
 src/gamemode/arena-ball.cpp                        |  36 ++-
 src/gamemode/map-config.cpp                        |   4 +
 src/gamemode/map-config.h                          |   5 +
 src/network/multiplayer-physical-entities.cpp      | 220 +++++++++--------
 src/network/physical-entity-replication.cpp        |  12 +-
 src/network/server-packet-chat.cpp                 |  48 +++-
 src/physics/physical-entity.cpp                    |   7 +-
 src/physics/physical-entity.h                      |   4 +
 src/vehicles/vehicle-profile.cpp                   |  14 ++
 src/vehicles/vehicle-profile.h                     |  11 +
 src/vehicles/vehicle-system.cpp                    | 210 ++++++++++++-----
 src/vehicles/vehicle-types.h                       |  11 +
 40 files changed, 1482 insertions(+), 290 deletions(-)
```

## Captured changed paths

```text
M	ROADMAP.md
M	config/cameras/vehicle-camera.json
M	config/maps/rl_arena.json
M	config/vehicle-profiles/rl_soccar.json
M	config/vehicle-profiles/rl_soccar_freeplay.json
M	devscripts/blender-ai
M	docs/architecture/naming/canonical-names.md
M	docs/changelog/2026-12-07/20261207_193759-overseer-performance-evidence-journal-sample-and-build-request-watch.md
M	docs/issues/README.md
M	docs/issues/bug/20261207-open-the-in-game-console-from-every-window-state-issue-433863e8495b.md
M	docs/issues/build-friction/20261122-wait-over-budget-exe-build-at-setup-issue-34969db31bf6.md
M	docs/issues/capability/20261120-any-device-normalized-input-for-gameplay-and-cre-issue-22e043046cd0.md
M	docs/issues/capability/20261121-long-horizon-vr-cross-platform-live-creator-and--issue-5534074d9309.md
M	docs/issues/capability/20261204-rl-freeplay-car-ball-1-1-physics-contract-rocket-issue-9a83c12db29a.md
M	docs/issues/capability/20261206-automated-60-hz-240-fps-acceptance-gate-for-the--issue-e69d9b2c3837.md
M	docs/issues/capability/20261207-all-mode-performance-and-rocket-league-regressio-issue-f7be57b463a0.md
M	docs/issues/capability/20261207-rocket-league-end-to-end-implementation-backlog-issue-76c1a6c2ff82.md
M	docs/issues/improvement/20261120-end-to-end-mimita-development-and-networking-con-issue-cf9cd77eb056.md
M	docs/issues/improvement/20261120-measure-storage-usage-and-keep-log-retention-bou-issue-3f776ce60511.md
M	docs/issues/improvement/20261121-review-and-sort-the-new-autonomy-vehicle-and-pla-issue-4392f56334ef.md
M	docs/specs/creator-tools/code-editor.md
M	docs/specs/entity-editor/entity-editor.md
M	docs/specs/input/input-router.md
M	docs/specs/mods/luau-scripting.md
M	docs/specs/world-projects/world-projects.md
M	src/camera.cpp
M	src/camera.h
M	src/engine/engine-tick-camera.cpp
M	src/gamemode/arena-ball.cpp
M	src/gamemode/map-config.cpp
M	src/gamemode/map-config.h
M	src/network/multiplayer-physical-entities.cpp
M	src/network/physical-entity-replication.cpp
M	src/network/server-packet-chat.cpp
M	src/physics/physical-entity.cpp
M	src/physics/physical-entity.h
M	src/vehicles/vehicle-profile.cpp
M	src/vehicles/vehicle-profile.h
M	src/vehicles/vehicle-system.cpp
M	src/vehicles/vehicle-types.h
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
