// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Resizable Dev Loop dashboard panels

# Task

- Task ID: work-7a5e0d4bf45a
- Session ID: work-7a5e0d4bf45a
- Owner: devloop-window-resize
- Focus: devscripts/dev_loop/gui.py
- Summary: Add independently vertically resizable and scrollable dashboard panels with saved heights.
- Status: PASS_WITH_HUMAN_REVIEW
- Date, time, timezone: 2026-12-07T19:09:12+00:00
- Branch: codex/creative-studio
- Base commit: fa2a9e59cb0530a8bb799f1d900e81e32b531f3c
- Final commit: fa2a9e59cb0530a8bb799f1d900e81e32b531f3c

# Pre-existing changes

- The shared checkout already had a large unrelated dirty worktree before this task: modified config, dev-loop code, game sources, issues, changelogs, specs, animation assets, and untracked reports/tests. Those changes were preserved.
- This session changed only `devscripts/dev_loop/gui.py` and `docs/specs/dev-loop/dashboard.md` directly, created this changelog, and appended the user request/acceptance slice to existing issue `issue-f34aecfb16ba` through agent coordination.
- The automatic status snapshot below reported clean despite the observed dirty worktree; treat that generated snapshot as incomplete, not as proof there were no pre-existing edits.

# Requested behavior

The user asked: “can u make it so the dev loop gui  every window in the window  is resizable like up and down  each window in the  gui”. This means each major dashboard panel can be resized vertically by dragging, while remaining usable and remembering its height.

# Decision record (required for every source or config change)

Repeat this block once per change. A source or config change with no rejected
alternative or no falsifiable check is incomplete.

## Change: Add vertically resizable dashboard section viewports
- Problem and observed evidence (run/issue link): `issue-f34aecfb16ba` already specifies a customizable dashboard, but source review found `collapsible_section()` created content-sized sections and inner lists used fixed viewport heights. The outer top-level window was the only vertically resizable surface.
- Options considered:
  1. Rebuild the section hierarchy around native Tk paned windows - rejected because rebuilding all section composition would be a broader refactor.
  2. Add a bounded drag handle and scrollable canvas to each existing collapsible section - chosen because it keeps current section order, IDs, data owners, and controls while giving each panel independent height.
- Why this option: one reusable implementation covers Build, DLL Queue, Checkouts, Processes, Runtimes, Coordination, and Live Build/Loop Output. Heights persist alongside existing UI preferences.
- Falsifiable check (event or metric that proves it worked): drag each panel taller and shorter, scroll its overflow, collapse/expand, then reopen the dashboard and confirm each height persists without overlap. Syntax validation alone does not prove this visual behavior.
- Rollback: revert the `gui.py` panel viewport changes and the matching dashboard spec decision; preserve unrelated dirty files.

# Specification alignment

- Current specification paths: `docs/specs/dev-loop/dashboard.md`; coordination contract `docs/specs/dev-loop/agent-coordination.md`.
- Exact requirements: each major panel is vertically resizable, scrolls overflowing contents, persists its height under `.dev/dashboard-ui.json`, and does not interfere with outer scrolling or collapse state.
- Why the change follows the specification: the spec now turns the existing issue decision for user-resizable panels into concrete height bounds, persistence key, scrolling behavior, and acceptance.
- Conflicts or decisions: none. Visual acceptance remains unverified.

# Exact implementation changes

## File: `devscripts/dev_loop/gui.py`

- Lines/functions/headings: `PANEL_HEIGHT_DEFAULTS`, `_saved_panel_heights()`; `run()` UI state; `save_ui_state()`; `collapsible_section()`; `scroll_body()`; `scroll_canvases` registration.
- Old content or behavior: sections expanded to natural content height; scrolling relied on the outer view and a few fixed-size embedded lists.
- New content or behavior: each major section has a visible vertical drag strip, independent scrollbar, 72–1400 px height clamp, and persisted height keyed by section ID. Existing section scroll targets take priority over outer scrolling when the pointer is inside them.
- Reason: support independent vertical adjustment without hiding overflow.
- Why unrelated behavior is preserved: section IDs/order, data refresh, existing control callbacks, process/build ownership, top-level window resizing, and collapse preferences remain as before.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `devscripts/dev_loop/gui.py` | Content-sized dashboard panels | Independently resizable scroll viewports with persisted heights | User request and dashboard spec | Revert this file's panel resize changes only |
| `docs/specs/dev-loop/dashboard.md` | Resizable panel intent was underspecified | Adds height persistence, bounds, scrolling, and acceptance | Make the existing user arrangement decision implementable | Revert this decision and contract paragraph |

# Contract / ABI changes

- Contract:
- Version bump: none.
- Compatibility: existing dashboard preferences without `panel_heights` use defaults.
- Reverse: remove the optional JSON field and resize viewport code.

# State / schema changes

- Domain: `.dev/dashboard-ui.json`
- Old schema: `collapsed`, `geometry`, `window_bounds`
- New schema: adds optional `panel_heights` object keyed by stable section ID; invalid values are ignored, out-of-range values are clamped.
- Migration: existing files continue using per-section defaults until a panel is resized.
- Reverse: remove `panel_heights`; existing window geometry and collapse state remain compatible.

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

- Focused skill paths and results: `docs/skills/spec-behavior-review-v1.md` read; implementation/spec alignment reviewed. No spec-code mismatch remains in the intended resize behavior.
- Tests and exact commands: no tests were added or run. `python -m py_compile devscripts/dev_loop/gui.py` passed; `git diff --check -- devscripts/dev_loop/gui.py docs/specs/dev-loop/dashboard.md` passed.
- Build status: no game build requested; this is dashboard Python UI code, not a game compiler input.
- Runtime or hot-reload evidence: not tested. Dashboard process was not restarted, so this edit is not yet loaded into a live GUI.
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
- Still unverified: drag interaction on each panel, nested-vs-outer wheel behavior, persisted heights after GUI reopen, and no-overlap/content access in the live dashboard.

# Agent handoff context

- Owner: devloop-window-resize
- Focus: devscripts/dev_loop/gui.py
- Files to check:
- What another agent should not redo: the source/spec implementation of per-panel drag resizing and height persistence.
- Next exact step: restart the dashboard view through its existing dev-loop control and visually drag/scroll/collapse/reopen every section; record observed acceptance in `issue-f34aecfb16ba`.

# Automatic evidence

- Branch/base/final: codex/creative-studio / fa2a9e59cb0530a8bb799f1d900e81e32b531f3c / fa2a9e59cb0530a8bb799f1d900e81e32b531f3c
- Git status: captured below
- Diff stat: captured below
- Build identity: {"dev_loop": {"build_authority": "dev-loop", "build_status": "published_stale", "latest_build_stale": true, "latest_successful_build": "2026-12-06T19:03:00.569282Z", "latest_successful_build_id": "2026-12-06T19:03:00.569282Z:932e6f5d13b5e7eb074e3fa18d83c02a8a72de1b80bf014ce6ef738165faed2f", "latest_successful_source_generation": 5}, "game_current": {"build_mode": "debug", "code_hash": "91e441a40e180d394fecedae16d37a24ccc5aaa4d1596b007795221709046ea8", "dll": "build\\game\\generation-1092\\game-g1092.dll", "generation": 1092, "revision": "6963dee4d827d72d72740440d9825a67018bb98477b4b253af7a5735d9a58cc0", "status": "ok"}, "game_ready": {"dll": "build\\game\\generation-1092\\game-g1092.dll", "generation": 1092, "published_utc": "2026-12-06T23:20:42.429Z", "revision": "6963dee4d827d72d72740440d9825a67018bb98477b4b253af7a5735d9a58cc0", "status": "ready"}, "progress": {"compiled": 20, "elapsed_s": 262.01, "phase": "build_complete", "result": "success", "skipped": 67, "updated_utc": "2026-12-06T19:02:57.551Z"}}
- Generation: 1092
- Artifact: build\game\generation-1092\game-g1092.dll
- Journal path: C:\mimita-v9\logs\2026-12-07\20261207_190347_01\client-01\events.jsonl
- Session ID: work-7a5e0d4bf45a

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
The earlier automatic snapshot said clean, but the shared checkout had many unrelated modified and untracked files at task start; preserve them.
```

## Captured diff stat

```text
Automatic snapshot incomplete; the session directly changed the dashboard Python file and dashboard spec, plus this changelog.
```

## Captured changed paths

```text
devscripts/dev_loop/gui.py
docs/specs/dev-loop/dashboard.md
docs/changelog/2026-12-07/20261207_190912-resizable-dev-loop-dashboard-panels.md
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
