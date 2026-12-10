// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Bloodtest variants and clarified physics targets

# Task

- Task ID: work-7bb7c256b30c
- Session ID: work-7bb7c256b30c
- Owner: admin
- Focus: Bloodtest clarification answers
- Summary: Updated Bloodtest default/variant structure and incorporated user-confirmed movement, stamina, jump, injury, ragdoll, impact, reload, sniper, and performance acceptance decisions.
- Status: Specifications updated; runtime behavior and performance remain unverified
- Date, time, timezone: 2026-12-10T01:36:40+00:00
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
- Focus: Bloodtest clarification answers
- Files to check:
- What another agent should not redo:
- Next exact step:

# Automatic evidence

- Branch/base/final: codex/creative-studio / efe18126ccb1e4bc3b987a2cda47040166220a5d / efe18126ccb1e4bc3b987a2cda47040166220a5d
- Git status: captured below
- Diff stat: captured below
- Build identity: {"dev_loop": {"build_authority": "dev-loop", "build_status": "published_stale", "latest_build_stale": true, "latest_successful_build": "2026-12-09T06:49:27.878121Z", "latest_successful_build_id": "2026-12-09T06:49:27.878121Z:549b48b5ea2bba3dd6e34d6a311694dbc6bb39641f5c376ebac687e02681d610", "latest_successful_source_generation": 15}, "game_current": {"build_mode": "debug", "code_hash": "bce7612444d4fe0815e0f5eb2901a77b1d55cbc17f4336a4c7a85bf82f8ea538", "dll": "build\\game\\generation-1158\\game-g1158.dll", "generation": 1158, "revision": "1be8d9264902b82db49c6ca2c1b59797d9b9ef2ead006901c3210cf1c11fd85e", "status": "ok"}, "game_ready": {"dll": "build\\game\\generation-1158\\game-g1158.dll", "generation": 1158, "published_utc": "2026-12-10T00:58:19.824Z", "revision": "1be8d9264902b82db49c6ca2c1b59797d9b9ef2ead006901c3210cf1c11fd85e", "status": "ready"}, "progress": {"compiled": 11, "elapsed_s": 55.657, "phase": "build_complete", "result": "success", "skipped": 76, "updated_utc": "2026-12-09T06:49:25.850Z"}}
- Generation: 1158
- Artifact: build\game\generation-1158\game-g1158.dll
- Journal path: C:\mimita-v9\logs\2026-12-10\20261210_010115\dev-loop\events.jsonl
- Session ID: work-7bb7c256b30c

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

## Session detail

- Requested behavior: apply the user's 20 answers to the Bloodtest design.
- Updated: `docs/specs/gamemodes/bloodtest.md` and
  `docs/specs/weapons/reload-modes.md`.
- Decisions recorded: root Bloodtest defaults to Sandbox; TDM remains
  unchanged and Bloodtest: TDM is explicit; Hunt is round-based; 70° from
  horizontal is walkable; stamina defaults to 100 capacity, 600 sprint ticks,
  and 1 recovery per nonsprinting tick; jump costs 5; movement and camera timing
  are editable; ragdoll recovery is G at tick 61 then 30 get-up ticks; E toggles
  two ragdoll modes; collision damage applies to living and ragdoll parts with
  no upper cap; fall damage uses that same rule; injuries cause editable speed
  recovery; AK and revolver both use manual T/R reload; sniper is new; near-miss
  is the first implementation slice; every variant must pass 240 FPS / 60 Hz.
- Alternatives considered: make generic TDM the Bloodtest default (rejected
  because the user said TDM should be left alone); keep Sandbox as a separate
  top-level mode (rejected because the user wants it as Bloodtest now); add a
  scripted Space+G launch force (rejected because the user wants lift to emerge
  from articulated body momentum).
- Falsifiable check: source/spec review confirms each selected variant resolves
  only its own match rules; runtime acceptance requires all variants to sustain
  the 240 FPS and 60 Hz gates with intended effects active. No runtime proof was
  produced in this documentation session.
- Validation: `git diff --check -- docs/specs/gamemodes/bloodtest.md
  docs/specs/weapons/reload-modes.md` passed. `python
  devscripts/spec-lint.py --changed` reported one unrelated error in
  `docs/specs/dev-loop/agent-coordination.md` (`R-COORD-BUILD-WINDOW-01` missing
  Falsifier), plus unrelated warnings/pending rules in other changed specs; no
  Bloodtest rule was reported. Changelog validation is recorded after this file
  is complete. No build or gameplay test was run.
- Human acceptance: requested design clarification is received and recorded;
  runtime, performance, and visual acceptance remain unverified.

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
    "code_hash": "bce7612444d4fe0815e0f5eb2901a77b1d55cbc17f4336a4c7a85bf82f8ea538",
    "dll": "build\\game\\generation-1158\\game-g1158.dll",
    "generation": 1158,
    "revision": "1be8d9264902b82db49c6ca2c1b59797d9b9ef2ead006901c3210cf1c11fd85e",
    "status": "ok"
  },
  "game_ready": {
    "dll": "build\\game\\generation-1158\\game-g1158.dll",
    "generation": 1158,
    "published_utc": "2026-12-10T00:58:19.824Z",
    "revision": "1be8d9264902b82db49c6ca2c1b59797d9b9ef2ead006901c3210cf1c11fd85e",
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
