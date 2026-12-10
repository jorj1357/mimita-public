// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Measure current C++ header fanout

# Task

- Task ID: session-a071666889d3
- Session ID: session-a071666889d3
- Owner: admin
- Focus: docs/issues/tech-debt/20261123-header-fan-out-split-high-inclusion-headers-npc--issue-196c3045b4cb
- Summary: Recorded a current compiler-dependency ranking and a focused packets.h trace on the existing issue. Distinguished textual direct include directives from transitive .d dependencies and documented stale-depfile limits.
- Status: completed
- Date, time, timezone: 2026-12-09T21:30:51+00:00
- Branch: codex/creative-studio
- Base commit: efe18126ccb1e4bc3b987a2cda47040166220a5d
- Final commit: efe18126ccb1e4bc3b987a2cda47040166220a5d

# Pre-existing changes

- Exact status output:
- Files not created or modified by this session:

# Requested behavior

# Decision record (required for every source or config change)

Repeat this block once per change. A source or config change with no rejected
alternative or no falsifiable check is incomplete.

## Change: <one line>
- Problem and observed evidence (run/issue link):
- Options considered:
  1. <option> - rejected because <reason or measurement>
  2. <option> - chosen
- Why this option:
- Falsifiable check (event or metric that proves it worked):
- Rollback:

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
| _none_ |  |  |  |  |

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

- Owner: admin
- Focus: docs/issues/tech-debt/20261123-header-fan-out-split-high-inclusion-headers-npc--issue-196c3045b4cb
- Files to check:
- What another agent should not redo:
- Next exact step:

# Automatic evidence

- Branch/base/final: codex/creative-studio / efe18126ccb1e4bc3b987a2cda47040166220a5d / efe18126ccb1e4bc3b987a2cda47040166220a5d
- Git status: captured below
- Diff stat: captured below
- Build identity: {"dev_loop": {"build_authority": "dev-loop", "build_status": "published_stale", "latest_build_stale": true, "latest_successful_build": "2026-12-09T06:49:27.878121Z", "latest_successful_build_id": "2026-12-09T06:49:27.878121Z:549b48b5ea2bba3dd6e34d6a311694dbc6bb39641f5c376ebac687e02681d610", "latest_successful_source_generation": 15}, "game_current": {"build_mode": "debug", "code_hash": "079e1b99d6a5d748189f5898d0daea3c7fa9046a8aa9451b54493033ba838efe", "dll": "build\\game\\generation-1138\\game-g1138.dll", "generation": 1138, "revision": "7d3d2a799a040eb6cadcf976b9dba188ae728852c354eb47c6d159223253d4c3", "status": "ok"}, "game_ready": {"dll": "build\\game\\generation-1138\\game-g1138.dll", "generation": 1138, "published_utc": "2026-12-09T20:50:21.631Z", "revision": "7d3d2a799a040eb6cadcf976b9dba188ae728852c354eb47c6d159223253d4c3", "status": "ready"}, "progress": {"compiled": 11, "elapsed_s": 55.657, "phase": "build_complete", "result": "success", "skipped": 76, "updated_utc": "2026-12-09T06:49:25.850Z"}}
- Generation: 1138
- Artifact: build\game\generation-1138\game-g1138.dll
- Journal path: C:\mimita-v9\logs\2026-12-09\20261209_212126\server-01\events.jsonl
- Session ID: session-a071666889d3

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
    "latest_successful_build": "2026-12-09T06:49:27.878121Z",
    "latest_successful_build_id": "2026-12-09T06:49:27.878121Z:549b48b5ea2bba3dd6e34d6a311694dbc6bb39641f5c376ebac687e02681d610",
    "latest_successful_source_generation": 15
  },
  "game_current": {
    "build_mode": "debug",
    "code_hash": "079e1b99d6a5d748189f5898d0daea3c7fa9046a8aa9451b54493033ba838efe",
    "dll": "build\\game\\generation-1138\\game-g1138.dll",
    "generation": 1138,
    "revision": "7d3d2a799a040eb6cadcf976b9dba188ae728852c354eb47c6d159223253d4c3",
    "status": "ok"
  },
  "game_ready": {
    "dll": "build\\game\\generation-1138\\game-g1138.dll",
    "generation": 1138,
    "published_utc": "2026-12-09T20:50:21.631Z",
    "revision": "7d3d2a799a040eb6cadcf976b9dba188ae728852c354eb47c6d159223253d4c3",
    "status": "ready"
  },
  "progress": {
    "compiled": 11,
    "elapsed_s": 55.657,
    "phase": "build_complete",
    "result": "success",
    "skipped": 76,
    "updated_utc": "2026-12-09T06:49:25.850Z"
  }
}
```
