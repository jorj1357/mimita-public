// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Add collision network regression goal and repair Horde journal audit

# Task

- Task ID: session-39e2c5a1e466
- Session ID: session-39e2c5a1e466
- Owner: juggernaut-horde-performance
- Focus: goal expansion, collision/networking regression intake, rotated visible-runtime journal evaluation
- Summary: Added the requested persistent visible-runtime collision and networking regression requirements to the active goal file and recorded the verbatim report as issue-d9a6456bcf78. Added the regression decision to the networking specification. Updated devscripts/perf-goal-gate.py to read rotated journals oldest-first with event filtering, included segment paths in reports, and tested the reader's ordering/filtering. Persisted the gate result and NPC phase breakdown for run 20261205_181356. The diagnostic client was visible but unfocused; performance failed and the reported collision route was not exercised.
- Status: performance FAIL; collision regression NOT TESTED; not release-ready
- Date, time, timezone: 2026-12-05T18:37:23+00:00
- Branch: codex/creative-studio
- Base commit: a8c06f537021f34d0bb5af0a99d67b5b8013906c
- Final commit: a8c06f537021f34d0bb5af0a99d67b5b8013906c

# Pre-existing changes

- Exact status output: the captured Git state below includes concurrent shared-checkout work.
- Files not created or modified by this session: all shared-tree files outside the owned paths listed in the table below. Their dirty status is not attributed to this session.

# Requested behavior

Add the reported player/NPC wall-containment and networking-position regression to the active Horde goal, preserve the exact user wording, and evaluate the visible candidate through its rotated journals without taking desktop focus.

# Specification alignment

- Current specification paths: `docs/specs/networking/networking.md`; `docs/specs/dev-loop/scenario-input-recording.md`; `docs/architecture/collision/collision.md`.
- Exact requirements: preserve per-tick collision/containment evidence; compare authoritative and replicated transforms; expose actual server position corrections; fail tests on penetration, stuck recovery loops, stale replication, or repeated large corrections.
- Why the change follows the specification: reused the documented scenario capture and server-disagreement owners; no collision tolerance was invented.
- Conflicts or decisions: a single passing route does not statistically establish 99.99% confidence; record the requested value as an aspiration unless a sample plan supports it.

# Exact implementation changes

## Session-owned implementation

- Goal objective: appended the collision/networking regression gate at line 63 of the external goal attachment.
- `devscripts/perf-goal-gate.py`: replaced single-file journal reading with rotated, oldest-first segments and event filtering; reports consumed segment paths; added a rotated-order/filter self-check.
- Networking decision: appended at line 5923 of `docs/specs/networking/networking.md`.
- Bug tracking: created the report and acceptance in `docs/issues/bug/20261205-player-gets-trapped-in-geometry-after-npc-contac-issue-d9a6456bcf78.md`; appended exact run evidence and phase breakdown to issue `issue-8bfc1ca56222` at lines 1412 and 1429.
- Persisted `logs/2026-12-05/20261205_181356/perf-goal-gate.json`; it is an ignored run artifact.
- Why unrelated behavior is preserved: only the paths above received edits in this session; the full shared-worktree status below is retained as context, not as an ownership claim.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `C:\Users\guita\.codex\attachments\01d57da9-2c38-457b-943d-5faead6fc8ca\goal-objective.md` | No collision/network regression gate | Added the persistent visible scenario, negative controls, future-candidate requirement, and bounded confidence statement at line 63 | User asked to add this to the active goal | Remove only the appended section if the user later changes this goal |
| `devscripts/perf-goal-gate.py` | Read only active `events.jsonl` and retained every parsed event | Reads rotated segments oldest first; filters to required events; reports segment paths; self-test checks order/filtering | Rotated active run evidence was otherwise omitted | Restore the prior `_read_events` implementation if the reader change is rejected; do not delete the pre-existing script |
| `docs/specs/networking/networking.md` | No 2026-12-05 collision-regression decision | Added the Decision log entry at line 5923 | Record user intent durably under the networking owner | Remove only that dated Decision log entry |
| `docs/issues/bug/20261205-player-gets-trapped-in-geometry-after-npc-contac-issue-d9a6456bcf78.md` | File absent | Created issue `issue-d9a6456bcf78` with exact report, acceptance, proof expectation, and linked context | Preserve new bug report and route future regression work | Append a superseding review; keep issue history and user quote immutable |
| `docs/issues/bug/20261120-juggernaut-67-npc-runtime-misses-60-hz-and-240-f-issue-8bfc1ca56222.md` | No record of run `20261205_181356` or its selected-window cost breakdown | Appended candidate gate results at line 1412, first-cost breakdown at line 1429, and build-request clarification at line 1437 | Preserve performance failure, next discriminating measurement, and build state | Append correction if evidence changes; retain prior evidence |
| `logs/2026-12-05/20261205_181356/perf-goal-gate.json` | No persisted gate report | Added pinned run report including rotated segment paths | Durable performance evidence | Keep with its run artifacts |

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

- Focused skill paths and results: no computer-use skill or UI automation used; all inspection and runtime evidence was gathered by commands.
- Tests and exact commands: `python -m py_compile devscripts/perf-goal-gate.py` passed; `python devscripts/perf-goal-gate.py --self-test` passed (16 failure mutations rejected plus a rotated-segment ordering/filter check); `python devscripts/changelog.py --check --session-id session-39e2c5a1e466` passed.
- Build status: no new build in this activation. Pinned EXE build `2026-12-05T18:06:42.732797Z:c35c94ba93ff3647865232197772c317b858f479a9e48e710c9dce0778dd6fbd` published; separate optional presentation DLL phase failed. Stale approved request `build-request-9a0211d92f22` released as superseded after its source evidence was covered by the published EXE.
- Runtime or hot-reload evidence: visible (not headless) test run `20261205_181356`, client PID 24112/server PID 28156; visible and unminimized for 69.17 s but unfocused. Exact collision route was not exercised.
- Output files: `logs/2026-12-05/20261205_181356/perf-goal-gate.json`; both process journals and their rotated segments under `logs/2026-12-05/20261205_181356/`.

# Measured evidence

- Before values: gate read zero rows because it inspected only the active segment. The 181356 journals were rotated at ~100 MB per segment.
- After values: gate selected a 68.8083 s common interval inside the observed visible window. Client: 3,007 frames; min 6.8383 ms, max 202.7215 ms; all 3,007 exceeded 4.167 ms; all FPS windows were unfocused. Server: 2,415 tick samples, 2,183 above 16.667 ms, 68 rate windows, 22.1807–59.9704 Hz, 1,733 dropped steps, summed simulation drift -28,951.813 ms. Horde active all 68 windows, 99 NPCs and one player; 79 spawn, 3,523 movement, 1,235 pursuit, 2,100 combat events.
- Timestamps: window 2026-12-05 18:16:06.300–18:17:15.467 UTC.
- Tick/frame/network measurements: selected-window server phase breakdown found mean npc_sim_ms 638.647 ms and physical_contact_ms 210.729 ms per one-second phase window; mean NPC AI 622.413 ms/window. This is attribution evidence, not a single-function root-cause proof.

# Regression review

- Regression entry appended: no dedicated runtime regression entry yet; complete issue `issue-d9a6456bcf78` created with proof requirements.
- Why this is or is not a confirmed regression: performance failure is confirmed on the pinned diagnostic run. The new player/NPC wall sequence remains NOT TESTED because the run did not exercise it.
- Related regression paths: `docs/regressions/collisions/npc-wall-containment-REG-2026-11-03.md`; `docs/regressions/collisions/npc-closed-block-REG-2026-11-01.md`; `docs/regressions/gameplay/npc-collision-stuck-REG-2026-11-15.md`.

# Human acceptance

- Visual review: client window was read-only observed visible and unminimized; it was not foregrounded and user focus was left unchanged.
- Gameplay review: Horde NPCs spawned, moved, pursued, and fought in the diagnostic interval; no human gameplay acceptance was performed.
- Multiplayer review: same pinned run had client/server journals, but did not test the reported collision-reconciliation sequence.
- Still unverified: 240 FPS/60 Hz performance acceptance, focused client rendering, player-vs-NPC bounce into wall, NPC block containment in this candidate, and position-correction stability.

# Agent handoff context

- Owner: juggernaut-horde-performance
- Focus: goal expansion, collision/networking regression intake, rotated visible-runtime journal evaluation
- Files to check: `devscripts/perf-goal-gate.py`, `docs/issues/bug/issue-d9a6456bcf78`, `docs/issues/bug/issue-8bfc1ca56222`, and the goal attachment.
- What another agent should not redo: do not reread only active `events.jsonl`; the gate now streams rotated segments and persisted this run's report. Do not treat 181356 as collision proof or a focused performance pass.
- Next exact step: capture the actual visible player-to-NPC-to-wall route and its map/tick inputs, then implement a persistent scenario check using per-tick containment and `movement.position-correction.applied`; prove penetration, NPC containment, and repeated/stale correction negative controls fail. In parallel, split the dominant Horde AI and physical-contact costs under a matched workload.

# Automatic evidence

- Branch/base/final: codex/creative-studio / a8c06f537021f34d0bb5af0a99d67b5b8013906c / a8c06f537021f34d0bb5af0a99d67b5b8013906c
- Git status: captured below
- Diff stat: captured below
- Build identity: {"dev_loop": {"build_authority": "dev-loop", "build_status": "published_current", "latest_build_stale": false, "latest_successful_build": "2026-12-05T18:06:42.732797Z", "latest_successful_build_id": "2026-12-05T18:06:42.732797Z:c35c94ba93ff3647865232197772c317b858f479a9e48e710c9dce0778dd6fbd", "latest_successful_source_generation": 0}, "game_current": {"build_mode": "debug", "code_hash": "fa13a20b79597029c838eee9202088c80ada2791decfc77e685c66d36202824a", "dll": "build\\game\\generation-1047\\game-g1047.dll", "generation": 1047, "revision": "75a46a73f0b05b99c14e66c03de24651eb614d809b393d547ac88cea2b78581a", "status": "ok"}, "game_ready": {"dll": "build\\game\\generation-1047\\game-g1047.dll", "generation": 1047, "published_utc": "2026-12-05T17:29:58.135Z", "revision": "75a46a73f0b05b99c14e66c03de24651eb614d809b393d547ac88cea2b78581a", "status": "ready"}, "progress": {"compiled": 2, "elapsed_s": 41.379, "phase": "build_complete", "result": "success", "skipped": 85, "updated_utc": "2026-12-05T18:06:38.554Z"}}
- Generation: 1047
- Artifact: build\game\generation-1047\game-g1047.dll
- Journal path: C:\mimita-v9\logs\2026-12-05\20261205_173217\server-01\events.jsonl
- Session ID: session-39e2c5a1e466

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
 M config/vehicle-profiles/rl_soccar.json
 M config/vehicle-profiles/rl_soccar_freeplay.json
 M config/vehicles/octane_rl.json
 M config/video-settings.json
 m devscripts/blender-ai
 M docs/issues/README.md
 M docs/issues/bug/20261120-client-crashes-while-connecting-to-a-new-dev-loo-issue-55bd775c8026.md
 M docs/issues/bug/20261120-juggernaut-67-npc-runtime-misses-60-hz-and-240-f-issue-8bfc1ca56222.md
 M docs/issues/bug/20261121-payload-arcade-npcs-fall-through-the-world-issue-1d1b9c62ac08.md
 M docs/issues/bug/20261123-late-join-to-a-live-team-match-has-no-team-no-ho-issue-5d82fc58a875.md
 M docs/issues/bug/20261127-socket-lock-all-limbs-global-crouch-tick-advance-issue-2d4032ac8044.md
 M docs/issues/build-friction/20261120-measure-every-dev-loop-wait-stage-and-reduce-avo-issue-7d3dcfd7433b.md
 M docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md
 M docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-266f4fcaf861.md
 M docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-ce4c245a8a70.md
 M docs/issues/capability/20261124-automatically-show-host-resource-use-and-reasons-issue-b9edd402e658.md
 M docs/issues/capability/20261204-rl-freeplay-car-ball-1-1-physics-contract-rocket-issue-9a83c12db29a.md
 M docs/issues/improvement/20261120-end-to-end-mimita-development-and-networking-con-issue-cf9cd77eb056.md
 M docs/issues/improvement/20261120-measure-storage-usage-and-keep-log-retention-bou-issue-3f776ce60511.md
 M docs/issues/improvement/20261120-runtime-registry-and-build-to-proof-links-issue-b396205aaecf.md
 M docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md
 M docs/issues/improvement/20261121-automatically-trace-every-client-frame-below-240-issue-13d080318e1c.md
 M docs/specs/gamemodes/survive-the-disasters.md
 M docs/specs/networking/networking.md
 M docs/specs/performance/performance.md
 M docs/specs/performance/server-tick-budget.md
 M docs/specs/vehicles/rl-freeplay-1to1.md
 M docs/specs/vehicles/rocketsim-parity.md
 M src/network/server-packet-chat.cpp
 M src/network/server.cpp
 M src/perf/perf.cpp
 M src/physics/physical-entity.cpp
 M src/physics/physical-entity.h
 M src/vehicles/rl-constants.h
 M src/vehicles/vehicle-commands.cpp
 M src/vehicles/vehicle-profile.cpp
 M src/vehicles/vehicle-profile.h
 M src/vehicles/vehicle-system.cpp
 M src/vehicles/vehicle-system.h
?? config/effects/vehicle-boost.json
?? devscripts/perf-goal-gate.py
?? docs/changelog/2026-12-05/20261205_1110-juggernaut-visible-diagnostic-and-evidence-contract.md
?? docs/changelog/2026-12-05/20261205_1332-build-wait-review-game-dll-build-issue-d2e1de9d2320.md
?? docs/changelog/2026-12-05/20261205_1613-root-visible-not-headless-context-ack.md
?? docs/changelog/2026-12-05/20261205_1615-root-goal-objective-context-ack.md
?? docs/changelog/2026-12-05/20261205_1618-npc-phase1-proof-goal-contract-review.md
?? docs/changelog/2026-12-05/20261205_1735-ai-low-involvement-intent-capture.md
?? docs/changelog/2026-12-05/20261205_1752-observe-natural-build-context-ack.md
?? docs/changelog/2026-12-05/20261205_1753-build-wait-review-game-dll-build-issue-c32599df5cbd.md
?? docs/changelog/2026-12-05/20261205_175750-horde-visible-performance-acceptance-gate.md
?? docs/handoffs/2026-12-05-rl-physics-build-1-2-3.md
?? docs/issues/bug/20261205-player-gets-trapped-in-geometry-after-npc-contac-issue-d9a6456bcf78.md
?? docs/issues/build-friction/20261205-wait-over-budget-game-dll-build-at-game-build-issue-a9b80334b9e4.md
?? docs/issues/build-friction/20261205-wait-over-budget-game-dll-build-at-game-build-issue-c32599df5cbd.md
?? docs/issues/build-friction/20261205-wait-over-budget-game-dll-build-at-game-build-issue-d2e1de9d2320.md
?? docs/issues/capability/20261205-make-mimita-ai-work-observable-increasingly-auto-issue-4023ec6d0092.md
?? docs/specs/dev-loop/continuous-evidence-and-regression-loop.md
?? docs/specs/gamemodes/bloody-mary.md
```

## Captured diff stat

```text
config/accounts/default.json                       |   6 +-
 config/analytics.json                              |   4 +-
 config/audio/music-settings.json                   |   2 +-
 config/vehicle-profiles/rl_soccar.json             |   5 +-
 config/vehicle-profiles/rl_soccar_freeplay.json    |   5 +-
 config/vehicles/octane_rl.json                     |   8 +-
 config/video-settings.json                         |   2 +-
 devscripts/blender-ai                              |   0
 docs/issues/README.md                              |  37 ++-
 ...nnecting-to-a-new-dev-loo-issue-55bd775c8026.md |  49 +++
 ...me-misses-60-hz-and-240-f-issue-8bfc1ca56222.md | 214 +++++++++++++
 ...cs-fall-through-the-world-issue-1d1b9c62ac08.md |  52 +++
 ...m-match-has-no-team-no-ho-issue-5d82fc58a875.md |  59 ++++
 ...lobal-crouch-tick-advance-issue-2d4032ac8044.md |  42 +++
 ...wait-stage-and-reduce-avo-issue-7d3dcfd7433b.md |  28 ++
 ...kes-dispatch-late-codex-p-issue-84c584957e65.md |  16 +
 ...e-dll-build-at-game-build-issue-266f4fcaf861.md |  36 +++
 ...e-dll-build-at-game-build-issue-ce4c245a8a70.md |  41 +++
 ...-resource-use-and-reasons-issue-b9edd402e658.md |   8 +
 ...1-physics-contract-rocket-issue-9a83c12db29a.md |  56 ++++
 ...opment-and-networking-con-issue-cf9cd77eb056.md |  10 +
 ...nd-keep-log-retention-bou-issue-3f776ce60511.md |   8 +
 ...-and-build-to-proof-links-issue-b396205aaecf.md |  12 +
 ...uild-stage-and-investigat-issue-136d4553ff92.md |  18 ++
 ...ry-client-frame-below-240-issue-13d080318e1c.md |   6 +
 docs/specs/gamemodes/survive-the-disasters.md      |  98 ++++++
 docs/specs/networking/networking.md                |  21 ++
 docs/specs/performance/performance.md              |  60 ++++
 docs/specs/performance/server-tick-budget.md       |  46 +++
 docs/specs/vehicles/rl-freeplay-1to1.md            |  60 ++--
 docs/specs/vehicles/rocketsim-parity.md            |   6 +
 src/network/server-packet-chat.cpp                 |   6 +
 src/network/server.cpp                             | 120 +++++--
 src/perf/perf.cpp                                  |  28 +-
 src/physics/physical-entity.cpp                    | 140 +++++++-
 src/physics/physical-entity.h                      |   9 +
 src/vehicles/rl-constants.h                        |   7 +
 src/vehicles/vehicle-commands.cpp                  |  60 ++++
 src/vehicles/vehicle-profile.cpp                   |   3 +
 src/vehicles/vehicle-profile.h                     |   3 +
 src/vehicles/vehicle-system.cpp                    | 352 ++++++++++++++++++---
 src/vehicles/vehicle-system.h                      |   6 +
 42 files changed, 1604 insertions(+), 145 deletions(-)
```

## Captured changed paths

```text
M	config/accounts/default.json
M	config/analytics.json
M	config/audio/music-settings.json
M	config/vehicle-profiles/rl_soccar.json
M	config/vehicle-profiles/rl_soccar_freeplay.json
M	config/vehicles/octane_rl.json
M	config/video-settings.json
M	devscripts/blender-ai
M	docs/issues/README.md
M	docs/issues/bug/20261120-client-crashes-while-connecting-to-a-new-dev-loo-issue-55bd775c8026.md
M	docs/issues/bug/20261120-juggernaut-67-npc-runtime-misses-60-hz-and-240-f-issue-8bfc1ca56222.md
M	docs/issues/bug/20261121-payload-arcade-npcs-fall-through-the-world-issue-1d1b9c62ac08.md
M	docs/issues/bug/20261123-late-join-to-a-live-team-match-has-no-team-no-ho-issue-5d82fc58a875.md
M	docs/issues/bug/20261127-socket-lock-all-limbs-global-crouch-tick-advance-issue-2d4032ac8044.md
M	docs/issues/build-friction/20261120-measure-every-dev-loop-wait-stage-and-reduce-avo-issue-7d3dcfd7433b.md
M	docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md
M	docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-266f4fcaf861.md
M	docs/issues/build-friction/20261122-wait-over-budget-game-dll-build-at-game-build-issue-ce4c245a8a70.md
M	docs/issues/capability/20261124-automatically-show-host-resource-use-and-reasons-issue-b9edd402e658.md
M	docs/issues/capability/20261204-rl-freeplay-car-ball-1-1-physics-contract-rocket-issue-9a83c12db29a.md
M	docs/issues/improvement/20261120-end-to-end-mimita-development-and-networking-con-issue-cf9cd77eb056.md
M	docs/issues/improvement/20261120-measure-storage-usage-and-keep-log-retention-bou-issue-3f776ce60511.md
M	docs/issues/improvement/20261120-runtime-registry-and-build-to-proof-links-issue-b396205aaecf.md
M	docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md
M	docs/issues/improvement/20261121-automatically-trace-every-client-frame-below-240-issue-13d080318e1c.md
M	docs/specs/gamemodes/survive-the-disasters.md
M	docs/specs/networking/networking.md
M	docs/specs/performance/performance.md
M	docs/specs/performance/server-tick-budget.md
M	docs/specs/vehicles/rl-freeplay-1to1.md
M	docs/specs/vehicles/rocketsim-parity.md
M	src/network/server-packet-chat.cpp
M	src/network/server.cpp
M	src/perf/perf.cpp
M	src/physics/physical-entity.cpp
M	src/physics/physical-entity.h
M	src/vehicles/rl-constants.h
M	src/vehicles/vehicle-commands.cpp
M	src/vehicles/vehicle-profile.cpp
M	src/vehicles/vehicle-profile.h
M	src/vehicles/vehicle-system.cpp
M	src/vehicles/vehicle-system.h
```

## Captured build identity

```json
{
  "dev_loop": {
    "build_authority": "dev-loop",
    "build_status": "published_current",
    "latest_build_stale": false,
    "latest_successful_build": "2026-12-05T18:06:42.732797Z",
    "latest_successful_build_id": "2026-12-05T18:06:42.732797Z:c35c94ba93ff3647865232197772c317b858f479a9e48e710c9dce0778dd6fbd",
    "latest_successful_source_generation": 0
  },
  "game_current": {
    "build_mode": "debug",
    "code_hash": "fa13a20b79597029c838eee9202088c80ada2791decfc77e685c66d36202824a",
    "dll": "build\\game\\generation-1047\\game-g1047.dll",
    "generation": 1047,
    "revision": "75a46a73f0b05b99c14e66c03de24651eb614d809b393d547ac88cea2b78581a",
    "status": "ok"
  },
  "game_ready": {
    "dll": "build\\game\\generation-1047\\game-g1047.dll",
    "generation": 1047,
    "published_utc": "2026-12-05T17:29:58.135Z",
    "revision": "75a46a73f0b05b99c14e66c03de24651eb614d809b393d547ac88cea2b78581a",
    "status": "ready"
  },
  "progress": {
    "compiled": 2,
    "elapsed_s": 41.379,
    "phase": "build_complete",
    "result": "success",
    "skipped": 85,
    "updated_utc": "2026-12-05T18:06:38.554Z"
  }
}
```
