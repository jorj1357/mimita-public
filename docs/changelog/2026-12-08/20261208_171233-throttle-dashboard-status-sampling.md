// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Throttle dashboard status sampling

# Task

- Task ID: session-e048780aeb52
- Session ID: session-e048780aeb52
- Owner: Codex
- Focus: issue-acf28dc22c85
- Summary: Added a two-second minimum quiet interval after dashboard status reads while keeping the one-second Tk event loop. Updated the dashboard specification and decision log. Syntax validation passed; CPU savings and freshness are not yet measured.
- Status: implemented, runtime CPU evidence pending
- Date, time, timezone: 2026-12-08T17:12:32+00:00
- Branch: codex/creative-studio
- Base commit: 95190b08d325aafa4b12f64832a573c9d6ed96f6
- Final commit: 95190b08d325aafa4b12f64832a573c9d6ed96f6

# Pre-existing changes

- Exact status output: `git status` could not complete because the configured
  `external/libjuice` submodule denies access. The dashboard source and spec
  already contained unrelated work (regression-suite panel and DLL history
  presentation); those edits were preserved.
- Files not created or modified by this session: all other existing changes.

# Requested behavior

Make the Dev Loop Dashboard use as little CPU as possible. User request:
“can u make it so dev loop dahsboard takes as little cpu as possible”

# Decision record (required for every source or config change)

Repeat this block once per change. A source or config change with no rejected
alternative or no falsifiable check is incomplete.

## Change: Reduce repeated status polling while preserving the one-second UI loop
- Problem and observed evidence (run/issue link): `issue-acf28dc22c85` tracks
  the dashboard CPU budget. Historical evidence there measured 0.491% whole-host
  CPU with a two-second poll, but it was confounded and did not verify status
  freshness. Current source requested status/provider, DLL history, and host
  resource sampling every one-second refresh.
- Options considered:
  1. Slow the entire Tk event loop — rejected because slowing the whole Tk loop
     would delay button/control handling and visible interaction.
  2. Keep the one-second Tk event loop and enforce a two-second quiet interval
     after status reads — chosen because it reduces repeated polling while
     preserving the responsive UI loop.
- Why this option: most repeated background work is status/build/resource
  sampling; controls and rendering remain on the existing cadence.
- Falsifiable check (event or metric that proves it worked): matched five-minute
  idle samples show whole-host dashboard CPU below 1% and lower than the
  one-second baseline; status age remains <=2.5 seconds under normal load and
  controls remain responsive. These measurements are pending.
- Rollback: remove `STATUS_REFRESH_SECONDS` and the request/completion guards in
  `devscripts/dev_loop/gui.py`, then restore the one-second cadence sentence in
  `docs/specs/dev-loop/dashboard.md`.

# Specification alignment

- Current specification paths: `docs/specs/dev-loop/dashboard.md`,
  `docs/specs/dev-loop/system-resource-measurement.md`.
- Exact requirements: maintain responsive dashboard controls; keep resource
  sampling off the Tk thread; avoid heavyweight per-refresh sampling.
- Why the change follows the specification: it throttles the background status
  read while leaving the one-second Tk event loop and worker's progress writes
  unchanged.
- Conflicts or decisions:

# Exact implementation changes

## File: `devscripts/dev_loop/gui.py`

- Lines/functions/headings: `STATUS_REFRESH_SECONDS`, dashboard state, and
  `request_status_refresh` / `apply_status_refresh`.
- Old content or behavior: status reads started on every one-second UI refresh.
- New content or behavior: require at least two seconds since both the prior
  request and its completion before starting another read.
- Reason: reduce repeated status provider, DLL history, and resource sampling.
- Why unrelated behavior is preserved: Tk refresh, control application, and
  rendering cadence remain unchanged.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `devscripts/dev_loop/gui.py` | one-second status request | two-second completion quiet interval | reduce repeated polling | remove the guard/constant |
| `docs/specs/dev-loop/dashboard.md` | status read every second | Tk every second; status read at most every two seconds | durable contract and rationale | restore prior cadence language |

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

- Focused skill paths and results: not applicable; no gameplay behavior changed.
- Tests and exact commands: `python -m py_compile devscripts/dev_loop/gui.py` passed;
  `git diff --check -- devscripts/dev_loop/gui.py docs/specs/dev-loop/dashboard.md`
  passed. No runtime CPU sample was collected.
- Build status: no C++ compiler input changed; no build requested.
- Runtime or hot-reload evidence:
- Output files:

# Measured evidence

- Before values: status read requested every 1 second; dashboard CPU baseline not
  measured in this session.
- After values: status read has a 2 second post-completion quiet interval; CPU
  savings and freshness are unmeasured.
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
- Still unverified: live CPU reduction, 2.5-second status freshness under normal
  load, and live dashboard responsiveness.

# Agent handoff context

- Owner: Codex
- Focus: issue-acf28dc22c85
- Files to check: `devscripts/dev_loop/gui.py`,
  `docs/specs/dev-loop/dashboard.md`.
- What another agent should not redo: the two-second quiet interval is already
  implemented; do not remove it without matched CPU/freshness evidence.
- Next exact step: collect matched idle-dashboard CPU samples and verify status
  freshness and controls on the live dashboard.

# Automatic evidence

- Branch/base/final: codex/creative-studio / 95190b08d325aafa4b12f64832a573c9d6ed96f6 / 95190b08d325aafa4b12f64832a573c9d6ed96f6
- Git status: captured below
- Diff stat: captured below
- Build identity: {"dev_loop": {"build_authority": "dev-loop", "build_status": "published_stale", "latest_build_stale": true, "latest_successful_build": "2026-12-06T19:03:00.569282Z", "latest_successful_build_id": "2026-12-06T19:03:00.569282Z:932e6f5d13b5e7eb074e3fa18d83c02a8a72de1b80bf014ce6ef738165faed2f", "latest_successful_source_generation": 5}, "game_current": {"build_mode": "debug", "code_hash": "4852808c5cbd015cdce157edfe4b8a08af40f49d46632d6cfd4ab6b946170761", "dll": "build\\game\\generation-1124\\game-g1124.dll", "generation": 1124, "revision": "8a97bb517fa79e9bc2ddb9203c19ff4146ba0068972fa1e9fa0d7ff5397c9ff2", "status": "ok"}, "game_ready": {"dll": "build\\game\\generation-1124\\game-g1124.dll", "generation": 1124, "published_utc": "2026-12-08T17:05:03.722Z", "revision": "8a97bb517fa79e9bc2ddb9203c19ff4146ba0068972fa1e9fa0d7ff5397c9ff2", "status": "ready"}, "progress": {"compiled": 20, "elapsed_s": 262.01, "phase": "build_complete", "result": "success", "skipped": 67, "updated_utc": "2026-12-06T19:02:57.551Z"}}
- Generation: 1124
- Artifact: build\game\generation-1124\game-g1124.dll
- Journal path: C:\mimita-v9\logs\2026-12-08\20261208_170655\client-01\events.jsonl
- Session ID: session-e048780aeb52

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
(clean)
```

## Captured diff stat

```text
(no unstaged diff)
```

## Captured changed paths

```text
(no unstaged diff)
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
    "code_hash": "4852808c5cbd015cdce157edfe4b8a08af40f49d46632d6cfd4ab6b946170761",
    "dll": "build\\game\\generation-1124\\game-g1124.dll",
    "generation": 1124,
    "revision": "8a97bb517fa79e9bc2ddb9203c19ff4146ba0068972fa1e9fa0d7ff5397c9ff2",
    "status": "ok"
  },
  "game_ready": {
    "dll": "build\\game\\generation-1124\\game-g1124.dll",
    "generation": 1124,
    "published_utc": "2026-12-08T17:05:03.722Z",
    "revision": "8a97bb517fa79e9bc2ddb9203c19ff4146ba0068972fa1e9fa0d7ff5397c9ff2",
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
