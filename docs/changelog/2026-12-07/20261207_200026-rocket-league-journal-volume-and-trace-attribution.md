// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Rocket League journal volume and trace attribution

# Task

- Task ID: session-85d9a4d3307c
- Session ID: session-85d9a4d3307c
- Owner: agent-mimita-overseer
- Focus: oversight
- Summary: Measured current low-NPC RL journal growth and sampled one 100 MB segment per role; vehicle.physics.tick dominates both samples and the configured trace level conflicts with the stated default-off policy. Routed evidence and timestamp correction to the existing storage issue; no process was controlled and no source/config changed.
- Status: evidence routed; owner review pending
- Date, time, timezone: 2026-12-07T20:00:25+00:00
- Branch: codex/creative-studio
- Base commit: 85edd64bb811f53c4cd04ce12a2ecf770c0998be
- Final commit: 85edd64bb811f53c4cd04ce12a2ecf770c0998be

# Pre-existing changes

- Exact status output: shared checkout contained pre-existing modifications `devscripts/blender-ai`, earlier changelog `20261207_193759...`, issue-f7/e69 threads and issue-cf9; not edited here. This session appended to issue-3f and the coordinator refreshed the issue index. The RL run was read-only inspected.
- Files not created or modified by this session: `devscripts/blender-ai`; `docs/changelog/2026-12-07/20261207_193759-overseer-performance-evidence-journal-sample-and-build-request-watch.md`; prior issue-f7/e69 edits; issue-cf9 work.

# Requested behavior

The user asked how to make `events.jsonl` contain only what is needed, rather than unnecessary data. The original log-space report is preserved verbatim in `issue-3f776ce60511`.

# Decision record (required for every source or config change)

Repeat this block once per change. A source or config change with no rejected
alternative or no falsifiable check is incomplete.

## Change: Route live journal volume and trace-default mismatch evidence
- Problem and observed evidence (run/issue link): live RL run `20261207_190347_01` had 5,710,345,825 bytes across 58 client/server JSONL files in a file inventory. Recent role snapshots indicated ~134.4 MB/min combined growth. One closed 100 MB client segment attributed 71.92% of bytes to `vehicle.physics.tick`; one server segment attributed 83.27%. The current config sets `vehicle_physics` to trace while the logging spec describes the trace switch as default-off.
- Options considered:
  1. Delete or thin the live trace rows immediately - rejected because deletion would destroy other-agent/human-owned evidence and the trace may be needed for RL diagnosis.
  2. Preserve the run, measure bounded segments, and ask the storage/log owner to verify effective config and default-off capture policy - chosen.
- Why this option: it identifies the dominant sampled event family and a concrete config/spec mismatch without destroying evidence or changing runtime behavior.
- Falsifiable check: a matched RL Free Play run with normal default-off tracing and bounded opt-in capture must report bytes/min, tick coverage, and client frame/server tick distributions; ordinary mode emits no per-tick vehicle trace while opt-in mode preserves complete rows or explicit incomplete markers.
- Rollback: append corrected measurements if the timestamped snapshots or effective config are disputed; no runtime, source, or configuration state was changed.

# Specification alignment

- Current specification paths: `docs/specs/debug-logging/debug-logging.md` §11; `docs/specs/vehicles/rocketsim-parity.md`; `docs/specs/performance/performance.md`; existing storage issue `issue-3f776ce60511`.
- Exact requirements: vehicle trace is opt-in/default-off and bounded; use the canonical journal, retain useful proof coverage, and report incompleteness instead of silently losing required records.
- Why the change follows the specification: the finding records sampled volume and asks the owner to validate config provenance before thinning; it preserves the live journal and does not claim logging caused performance cost.
- Conflicts or decisions: `config/debuglogger.json` currently says `vehicle_physics.level=trace`; whether that exact file was effective from run start is unknown. No default was changed.

# Exact implementation changes

## Files: existing issue discussion and generated index

- Lines/functions/headings: appended evidence under `issue-3f776ce60511` and a timestamp correction; coordinator refreshed the issue index. Message IDs `msg-8b6315e93f04`, `msg-f60705be0140`.
- Old content or behavior: issue had earlier journal samples and requested bounded segment/category attribution, but not this run's segment breakdown or config/spec comparison.
- New content or behavior: records interval and per-segment bytes, event shares/counts, config/spec/source paths, inference/unknowns, and asks the issue owner to validate provenance and a default-off bounded-capture approach.
- Reason: route an actionable recurring storage problem with measurable evidence to its existing owner.
- Why unrelated behavior is preserved: no logs were deleted; no run/process was adopted, stopped, or restarted; no source/config, build, or game setting changed.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `devscripts/blender-ai` | Pre-existing | unchanged here | Other shared work | none; preserve |
| `docs/changelog/2026-12-07/20261207_193759-overseer-performance-evidence-journal-sample-and-build-request-watch.md` | Pre-existing | unchanged here | Earlier overseer work | none; preserve |
| `docs/issues/README.md` | Existing index | Coordinator refreshed | Keep issue index synchronized | Regenerate if correction is needed |
| `docs/issues/capability/20261206-automated-60-hz-240-fps-acceptance-gate-for-the--issue-e69d9b2c3837.md` | Prior-session edit | unchanged here | Prior performance-gate thread | none; preserve |
| `docs/issues/capability/20261207-all-mode-performance-and-rocket-league-regressio-issue-f7be57b463a0.md` | Prior-session edit | unchanged here | Prior performance-matrix thread | none; preserve |
| `docs/issues/improvement/20261120-end-to-end-mimita-development-and-networking-con-issue-cf9cd77eb056.md` | Pre-existing | unchanged here | Other shared work | none; preserve |
| `docs/issues/improvement/20261120-measure-storage-usage-and-keep-log-retention-bou-issue-3f776ce60511.md` | Prior log-volume samples | Appended current run evidence and timestamp correction | Existing owner/forum thread | Append correction if needed; do not erase prior entries |
| `docs/changelog/2026-12-07/20261207_194901-one-command-240-fps-and-60-hz-test-proposal.md` | Prior-session changelog | unchanged here | Earlier user request review | none; preserve |
| `docs/changelog/2026-12-07/20261207_200026-rocket-league-journal-volume-and-trace-attribution.md` | Did not exist | This evidence record | Record current oversight work | Remove only if this session is intentionally reverted |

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

- Focused skill paths and results: none used.
- Tests and exact commands: read-only `python devscripts/evidence-watch.py list --json`; parsed one closed ~100 MB segment per role with Python JSONL counters; inspected `run.json`, debug-logging spec, config, and trace-enable call sites. The `evidence-watch tail --event vehicle.physics.trace.started` attempt was interrupted after it remained active while scanning the multi-gigabyte journal; no journal contents changed.
- Build status: no build requested or started; published EXE is stale, game DLL generation 1092.
- Runtime or hot-reload evidence: live run identity and journal bytes only; no behavior or performance acceptance claimed. PIDs 13092 and 3112 were left untouched.
- Output files: issue `issue-3f776ce60511`, timestamp-correction message, and this changelog.

# Measured evidence

- Before values: previous role snapshots at freshest event times 19:45:51.885Z client and 19:45:50.712Z server: 1,280,082,955 / 3,038,899,956 bytes.
- After values: later role snapshots 19:54:34.268Z client and 19:54:33.994Z server: 1,717,924,602 / 3,772,266,049 bytes. Combined growth 1,171,207,740 bytes in ~522.8 s midpoint interval, ~134.4 MB/min decimal; client ~50.3, server ~84.1 MB/min. Timing approximate because role snapshots are independent.
- Timestamps: file inventory around 19:55:28Z showed 58 JSONL files totaling 5,710,345,825 bytes. Client segment `events-0054.jsonl`: 99,995,147 bytes; 31,951 valid rows; 0 malformed; `vehicle.physics.tick` 71,915,033 bytes / 71.92% / 14,388 rows. Server segment `events-0053.jsonl`: 99,998,542 bytes; 28,248 valid rows; 0 malformed; `vehicle.physics.tick` 83,265,600 bytes / 83.27% / 16,781 rows.
- Tick/frame/network measurements: none collected for acceptance. Segment values are not whole-run event distributions and do not establish logger overhead.

# Regression review

- Regression entry appended: no; evidence was appended to the existing storage issue.
- Why this is or is not a confirmed regression: journal volume and trace share are observed; a product-performance regression caused by logging is not confirmed.
- Related regression paths: `docs/issues/capability/20261204-rocket-league-mode-freeze-current-good-behavior--issue-52c98d955e08`; `docs/issues/capability/20261204-rl-freeplay-car-ball-1-1-physics-contract-rocket-issue-9a83c12db29a`.

# Human acceptance

- Visual review: not performed.
- Gameplay review: not performed.
- Multiplayer review: not performed.
- Still unverified: effective logger config loaded by the run; whole-run byte distribution; log-induced CPU/disk cost; matched default-off versus opt-in behavior and proof completeness.

# Agent handoff context

- Owner: agent-mimita-overseer
- Focus: oversight
- Files to check: `config/debuglogger.json`; `src/debug/structured-log.cpp`; `src/vehicles/vehicle-system.cpp`; `docs/specs/debug-logging/debug-logging.md`; `docs/specs/vehicles/rocketsim-parity.md`.
- What another agent should not redo: the two segment files were already parsed; do not read the entire multi-gigabyte journals to reproduce this sample.
- Next exact step: `codex-log-space-efficiency` verifies config provenance, then proposes a matched bounded-capture comparison with the RL behavior owner.

# Automatic evidence

- Branch/base/final: codex/creative-studio / 85edd64bb811f53c4cd04ce12a2ecf770c0998be / 85edd64bb811f53c4cd04ce12a2ecf770c0998be
- Git status: captured below
- Diff stat: captured below
- Build identity: {"dev_loop": {"build_authority": "dev-loop", "build_status": "published_stale", "latest_build_stale": true, "latest_successful_build": "2026-12-06T19:03:00.569282Z", "latest_successful_build_id": "2026-12-06T19:03:00.569282Z:932e6f5d13b5e7eb074e3fa18d83c02a8a72de1b80bf014ce6ef738165faed2f", "latest_successful_source_generation": 5}, "game_current": {"build_mode": "debug", "code_hash": "91e441a40e180d394fecedae16d37a24ccc5aaa4d1596b007795221709046ea8", "dll": "build\\game\\generation-1092\\game-g1092.dll", "generation": 1092, "revision": "6963dee4d827d72d72740440d9825a67018bb98477b4b253af7a5735d9a58cc0", "status": "ok"}, "game_ready": {"dll": "build\\game\\generation-1092\\game-g1092.dll", "generation": 1092, "published_utc": "2026-12-06T23:20:42.429Z", "revision": "6963dee4d827d72d72740440d9825a67018bb98477b4b253af7a5735d9a58cc0", "status": "ready"}, "progress": {"compiled": 20, "elapsed_s": 262.01, "phase": "build_complete", "result": "success", "skipped": 67, "updated_utc": "2026-12-06T19:02:57.551Z"}}
- Generation: 1092
- Artifact: build\game\generation-1092\game-g1092.dll
- Journal path: C:\mimita-v9\logs\2026-12-07\20261207_190347_01\client-01\events.jsonl
- Session ID: session-85d9a4d3307c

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
m devscripts/blender-ai
 M docs/changelog/2026-12-07/20261207_193759-overseer-performance-evidence-journal-sample-and-build-request-watch.md
 M docs/issues/README.md
 M docs/issues/capability/20261206-automated-60-hz-240-fps-acceptance-gate-for-the--issue-e69d9b2c3837.md
 M docs/issues/capability/20261207-all-mode-performance-and-rocket-league-regressio-issue-f7be57b463a0.md
 M docs/issues/improvement/20261120-end-to-end-mimita-development-and-networking-con-issue-cf9cd77eb056.md
 M docs/issues/improvement/20261120-measure-storage-usage-and-keep-log-retention-bou-issue-3f776ce60511.md
?? docs/changelog/2026-12-07/20261207_194901-one-command-240-fps-and-60-hz-test-proposal.md
```

## Captured diff stat

```text
devscripts/blender-ai                              |  0
 ...dence-journal-sample-and-build-request-watch.md | 43 +++++++++++-----------
 docs/issues/README.md                              |  6 +--
 ...-acceptance-gate-for-the--issue-e69d9b2c3837.md | 10 +++++
 ...d-rocket-league-regressio-issue-f7be57b463a0.md |  6 +++
 ...opment-and-networking-con-issue-cf9cd77eb056.md |  6 +++
 ...nd-keep-log-retention-bou-issue-3f776ce60511.md | 26 +++++++++++++
 7 files changed, 72 insertions(+), 25 deletions(-)
```

## Captured changed paths

```text
M	devscripts/blender-ai
M	docs/changelog/2026-12-07/20261207_193759-overseer-performance-evidence-journal-sample-and-build-request-watch.md
M	docs/issues/README.md
M	docs/issues/capability/20261206-automated-60-hz-240-fps-acceptance-gate-for-the--issue-e69d9b2c3837.md
M	docs/issues/capability/20261207-all-mode-performance-and-rocket-league-regressio-issue-f7be57b463a0.md
M	docs/issues/improvement/20261120-end-to-end-mimita-development-and-networking-con-issue-cf9cd77eb056.md
M	docs/issues/improvement/20261120-measure-storage-usage-and-keep-log-retention-bou-issue-3f776ce60511.md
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
