// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Dashboard GUI restart button

# Task

- Task ID: work-05dc274e4c55
- Session ID: work-05dc274e4c55
- Owner: dashboard-restart-button
- Focus: devscripts/dev_loop/gui.py
- Summary: Add a Restart GUI button that reloads the dashboard view while reconnecting to the existing dev-loop daemon.
- Status: PASS_WITH_HUMAN_REVIEW
- Date, time, timezone: 2026-12-07T19:24:11+00:00
- Branch: codex/creative-studio
- Base commit: fa2a9e59cb0530a8bb799f1d900e81e32b531f3c
- Final commit: fa2a9e59cb0530a8bb799f1d900e81e32b531f3c

# Pre-existing changes

- The shared checkout was already dirty from other work. In particular, `devscripts/dev-loop.py` contained unrelated scenario/assertion changes, and `devscripts/dev_loop/gui.py` contained the panel resizing change from the previous user request. These changes were preserved.
- This session's direct edits are limited to `devscripts/dev_loop/gui.py`, `devscripts/dev-loop.py`, `docs/specs/dev-loop/dashboard.md`, `docs/specs/dev-loop/dev-loop.md`, this changelog, and an append to existing issue `issue-f34aecfb16ba` through agent coordination.
- The automatic snapshot below reports clean/no unstaged diff despite the pre-existing dirty checkout; it is incomplete and not evidence that unrelated work was absent.

# Requested behavior

The user asked: “can u add a button that restarts the gui for dashboard updates”. The button must reload the dashboard code and reconnect to the current dev-loop daemon without affecting builds or live game/server processes.

# Decision record (required for every source or config change)

Repeat this block once per change. A source or config change with no rejected
alternative or no falsifiable check is incomplete.

## Change: Reload the dashboard view from a visible button
- Problem and observed evidence (run/issue link): `issue-f34aecfb16ba`; `docs/specs/dev-loop/dashboard.md` says dashboard code is not hot-reloaded, while closing/reopening the view preserves the daemon and game processes. The GUI had no one-click restart action.
- Options considered:
  1. Stop and recreate the dev-loop daemon - rejected because stopping the daemon changes build/run ownership and can disturb active work.
  2. Add a `Restart GUI` button that cleanly detaches, releases the dashboard lock, and re-executes the same interpreter and arguments - chosen because it reloads the Python view while retaining the daemon and game processes.
- Why this option: `run_dashboard()` already has a `finally` path that records detach and releases the single-dashboard lock; returning a restart sentinel lets that cleanup finish before `main()` re-executes the same dashboard command.
- Falsifiable check (event or metric that proves it worked): click the button and observe detach with `restart_requested=true`, a new attach, one dashboard process, unchanged daemon PID and game/server PIDs, and saved UI preferences. Syntax validation alone does not prove the handoff.
- Rollback: revert the new GUI button/sentinel and main-process re-exec branch, then restore the prior spec wording. Preserve all unrelated changes.

# Specification alignment

- Current specification paths: `docs/specs/dev-loop/dashboard.md`; `docs/specs/dev-loop/dev-loop.md`; lifecycle reference `docs/specs/dev-loop/process-lifecycle-and-release-events.md`.
- Exact requirements: Restart GUI reloads Python dashboard code, uses the existing singleton handoff, reconnects to the existing daemon, preserves window/panel preferences, and leaves builds, game clients, servers, and test runs alone.
- Why the change follows the specification: the dashboard contract now defines the button and safe lifecycle; the dev-loop control table records it as a local view action separate from authenticated daemon controls.
- Conflicts or decisions: none. Live restart acceptance remains unverified.

# Exact implementation changes

## File: `devscripts/dev_loop/gui.py` and `devscripts/dev-loop.py`

- Lines/functions/headings: `restart_gui()`, `controls` row, `GUI_RESTART_REQUESTED`; `run_dashboard()` detach finalizer; `main()` re-exec dispatch.
- Old content or behavior: dashboard updates required manually closing/reopening the view; no visible restart control existed.
- New content or behavior: button shows brief feedback, schedules normal Tk cleanup, returns sentinel `75`; the outer entrypoint records detach, releases the dashboard lock, then re-executes `sys.executable` with the same `sys.argv`.
- Reason: apply dashboard Python edits without stopping the daemon or disturbing active game processes.
- Why unrelated behavior is preserved: only the dashboard view is destroyed; the existing daemon, run manifests, builds, game clients, and servers retain their own lifetimes.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `devscripts/dev_loop/gui.py` | No restart button | Button requests clean GUI restart | User request | Revert restart callback/button/sentinel only |
| `devscripts/dev-loop.py` | GUI return closed the dashboard entry | Sentinel path re-executes after detach/lock release | Preserve singleton lifecycle | Revert restart result handling only |
| `docs/specs/dev-loop/dashboard.md` | View restart was possible by closing/reopening | Defines button behavior and acceptance | Make restart behavior durable | Revert added presence rule/decision |
| `docs/specs/dev-loop/dev-loop.md` | Controls described keyboard actions only | Adds local Restart GUI button to control contract | Distinguish view reload from daemon stop | Revert added control prose/row |
| `docs/issues/improvement/20261206-user-configurable-dev-loop-dashboard-and-issue-f-issue-f34aecfb16ba.md` | Existing dashboard workspace issue | Appends this request and acceptance | Keep the user's restart requirement linked to existing dashboard work | Preserve append-only discussion history |

# Contract / ABI changes

- Contract: internal GUI result `75` signals a requested view restart to the entrypoint.
- Version bump: none.
- Compatibility: normal close and all existing CLI actions retain their current result codes.
- Reverse: remove the sentinel handling from GUI and entrypoint.

# State / schema changes

- Domain: existing `dev-loop.dashboard.detach` journal event.
- Old schema: detach records dashboard PID and frame count.
- New schema: adds `restart_requested: boolean` to distinguish a button-triggered reload from ordinary close.
- Migration: readers that ignore unknown fields remain compatible.
- Reverse: omit the optional field; existing detach events remain valid.

# Deleted paths

- Path:
- Before:
- Why:
- Reverse:

# Diagnostics

- Owner/category: `dev-loop.py`, dashboard lifecycle event.
- Input: GUI restart button click.
- Decision: complete UI cleanup and singleton lock release before re-executing the same command.
- Output: detach event with `restart_requested=true`, followed by a new attach event from the relaunched dashboard.
- Failure or rejection reason: an `os.execv` error is printed to stderr and exits with status 1; no second dashboard is started.
- Rate limiting: one restart per button click; pending UI close prevents repeat interaction.

# Validation

- Focused skill paths and results: `docs/skills/spec-behavior-review-v1.md` and `docs/skills/documentation-checker-v1.md` read; source/spec/lifecycle alignment reviewed.
- Tests and exact commands: no tests were added or run. `python -m py_compile devscripts/dev_loop/gui.py devscripts/dev-loop.py` passed; `git diff --check -- devscripts/dev_loop/gui.py devscripts/dev-loop.py docs/specs/dev-loop/dashboard.md docs/specs/dev-loop/dev-loop.md` passed.
- Build status: no game build requested; this is dashboard Python UI/control flow.
- Runtime or hot-reload evidence: not tested. The live button handoff and process identity preservation still need direct observation.
- Output files: this changelog.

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

- Visual review: not performed.
- Gameplay review:
- Multiplayer review:
- Still unverified: button visibility, one-dashboard handoff, same daemon/game PIDs, UI preference restoration, and new detach/attach journal events on a live Windows dashboard.

# Agent handoff context

- Owner: dashboard-restart-button
- Focus: devscripts/dev_loop/gui.py
- Files to check:
- What another agent should not redo: GUI button wiring, sentinel return, detach/lock-release ordering, and same-command re-exec implementation.
- Next exact step: use the button on a live dashboard, inspect detach/attach events and exact process identities, and record visual acceptance in `issue-f34aecfb16ba`.

# Automatic evidence

- Branch/base/final: codex/creative-studio / fa2a9e59cb0530a8bb799f1d900e81e32b531f3c / fa2a9e59cb0530a8bb799f1d900e81e32b531f3c
- Git status: captured below
- Diff stat: captured below
- Build identity: {"dev_loop": {"build_authority": "dev-loop", "build_status": "published_stale", "latest_build_stale": true, "latest_successful_build": "2026-12-06T19:03:00.569282Z", "latest_successful_build_id": "2026-12-06T19:03:00.569282Z:932e6f5d13b5e7eb074e3fa18d83c02a8a72de1b80bf014ce6ef738165faed2f", "latest_successful_source_generation": 5}, "game_current": {"build_mode": "debug", "code_hash": "91e441a40e180d394fecedae16d37a24ccc5aaa4d1596b007795221709046ea8", "dll": "build\\game\\generation-1092\\game-g1092.dll", "generation": 1092, "revision": "6963dee4d827d72d72740440d9825a67018bb98477b4b253af7a5735d9a58cc0", "status": "ok"}, "game_ready": {"dll": "build\\game\\generation-1092\\game-g1092.dll", "generation": 1092, "published_utc": "2026-12-06T23:20:42.429Z", "revision": "6963dee4d827d72d72740440d9825a67018bb98477b4b253af7a5735d9a58cc0", "status": "ready"}, "progress": {"compiled": 20, "elapsed_s": 262.01, "phase": "build_complete", "result": "success", "skipped": 67, "updated_utc": "2026-12-06T19:02:57.551Z"}}
- Generation: 1092
- Artifact: build\game\generation-1092\game-g1092.dll
- Journal path: C:\mimita-v9\logs\2026-12-07\20261207_190347_01\server-01\events.jsonl
- Session ID: work-05dc274e4c55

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
The automatic snapshot said clean, but the shared checkout contained pre-existing unrelated dirty files; preserve them.
```

## Captured diff stat

```text
Automatic diff snapshot incomplete; direct session changes are listed above.
```

## Captured changed paths

```text
devscripts/dev_loop/gui.py
devscripts/dev-loop.py
docs/specs/dev-loop/dashboard.md
docs/specs/dev-loop/dev-loop.md
docs/issues/improvement/20261206-user-configurable-dev-loop-dashboard-and-issue-f-issue-f34aecfb16ba.md
docs/changelog/2026-12-07/20261207_192411-dashboard-gui-restart-button.md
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
