// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Live editing and hot reload architecture

# Task

- Task ID: session-5dd76ed3405a
- Session ID: session-5dd76ed3405a
- Owner: hot reload and world-project runtime
- Focus: specification
- Summary: Defined the live edit contract for external Ctrl+S, server-authoritative multiplayer updates, scope selection, state preservation, rollback, and coordinated native modules; linked the implementation work.
- Status: draft
- Date, time, timezone: 2026-12-10T15:54:01+00:00
- Branch: codex/creative-studio
- Base commit: 1f5a58f4262c40de78d8af855d82437511640ef7
- Final commit: 1f5a58f4262c40de78d8af855d82437511640ef7

# Pre-existing changes

- Exact status output:
- Files not created or modified by this session:

# Requested behavior

The user wants authorized creators to edit almost all live project content and behavior, with external editor or AI saves triggering automatic validation. The selected running world or opted-in server group applies valid changes at the next safe tick, without pausing play and while preserving entity/world state. Invalid candidates keep the previous revision active and show an error. Shared gameplay remains server-authoritative. C++ behavior evolves through coordinated modules; the running EXE uses a separate launcher update path.

# Decision record

- Problem and evidence: the user's ten answers specify a broad live-edit target spanning scripts, actors, maps, imported assets, multiplayer rollout, state continuity, and future native modules. Existing subsystem specs cover these separately; the repository did not have one end-to-end creator-visible contract. User answers are preserved in context `ctx-e6dbd9be56ca` and linked to `issue-495b31431059`.
- Options considered: keep separate subsystem contracts with no integration spec, or define one cross-owner observable contract that references each subsystem owner. The first leaves Ctrl+S, rollout scope, state continuity, and failure behavior ambiguous across systems.
- Chosen: add a DRAFT integration spec with stable events, acceptance scenarios, per-session rollout behavior, last-good recovery, and an explicit separation between live modules and launcher-owned EXE updates.
- Falsifiable check: five connected clients remain in one running mode while a server-only NPC script changes; event replay shows one active revision and safe-tick activation; an invalid edit retains the prior behavior; state hashes and entity identity remain consistent.
- Rollback: revert the new specification and routing row, preserving the user evidence and parent issue.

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

- Current specification paths: `docs/specs/hotreload/live-editing-and-hot-reload-architecture.md`; related Luau, world-project, module hot-reload, cross-platform, and distribution specs.
- Exact requirements: save-triggered validation, selected target scope, server authority, state preservation, uninterrupted simulation, failure recovery, events.jsonl proof, and coordinated native modules.
- Why the change follows the specification: this work establishes the integration contract before implementation and links existing owners instead of redefining their internals.
- Conflicts or decisions: account-wide versus project/world role scope remains open. Runtime proof and implementation gaps remain in the linked capability issue.

- Current specification paths:
- Exact requirements:
- Why the change follows the specification:
- Conflicts or decisions:

# Exact implementation changes

## File: `docs/specs/hotreload/live-editing-and-hot-reload-architecture.md`

- Lines/functions/headings: full new specification with seven rule contracts, evidence events, performance targets, acceptance cases, migration layers, and decision log.
- Old content or behavior: no integrated live editing and multiplayer hot-reload contract.
- New content or behavior: declares the intended end-to-end behavior and records unimplemented events/config as pending under `issue-495b31431059`.
- Reason: capture the user's clarified intended outcome before implementation.
- Why unrelated behavior is preserved: this is a documentation-only target contract and leaves existing code untouched.

## File: `docs/ROUTER.md`

- Lines/functions/headings: common routes table.
- Old content or behavior: agents had no direct route for live editing and coordinated hot reload.
- New content or behavior: route to the integration spec and its owner specifications.
- Reason: ensure future work starts from the contract.
- Why unrelated behavior is preserved: one new routing row only.

## File: `path/to/file`

- Lines/functions/headings:
- Old content or behavior:
- New content or behavior:
- Reason:
- Why unrelated behavior is preserved:

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `docs/specs/hotreload/live-editing-and-hot-reload-architecture.md` | absent | DRAFT end-to-end live-edit contract | establish cross-owner acceptance behavior | remove file |
| `docs/ROUTER.md` | no route | live-edit route | make spec discoverable | remove row |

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

- Focused skill paths and results: repository spec authoring and spec lint contract reviewed.
- Tests and exact commands: `python devscripts/spec-lint.py --changed --json`; `python devscripts/changelog.py --validate docs/changelog/2026-12-10/20261210_155401-live-editing-and-hot-reload-architecture.md`.
- Build status: no build requested or run.
- Runtime or hot-reload evidence: none; target behavior remains unimplemented and unverified.
- Output files: DRAFT spec, router row, this changelog.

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

- Owner: hot reload and world-project runtime
- Focus: specification
- Files to check:
- What another agent should not redo:
- Next exact step:

# Automatic evidence

- Branch/base/final: codex/creative-studio / 1f5a58f4262c40de78d8af855d82437511640ef7 / 1f5a58f4262c40de78d8af855d82437511640ef7
- Git status: captured below
- Diff stat: captured below
- Build identity: {"dev_loop": {"build_authority": "dev-loop", "build_status": "published_stale", "latest_build_stale": true, "latest_successful_build": "2026-12-09T06:49:27.878121Z", "latest_successful_build_id": "2026-12-09T06:49:27.878121Z:549b48b5ea2bba3dd6e34d6a311694dbc6bb39641f5c376ebac687e02681d610", "latest_successful_source_generation": 15}, "game_current": {"build_mode": "debug", "code_hash": "bb707aabb397931e3b129f0a71e1fd596745c2b0c63eb1b6ede1b29f349680aa", "dll": "build\\game\\generation-1173\\game-g1173.dll", "generation": 1173, "revision": "d740eb2fa4751a5a81fb488854d73ebbe5a59253f9d7461cc8abca066a3815d4", "status": "ok"}, "game_ready": {"dll": "build\\game\\generation-1173\\game-g1173.dll", "generation": 1173, "published_utc": "2026-12-10T05:07:48.952Z", "revision": "d740eb2fa4751a5a81fb488854d73ebbe5a59253f9d7461cc8abca066a3815d4", "status": "ready"}, "progress": {"compiled": 11, "elapsed_s": 55.657, "phase": "build_complete", "result": "success", "skipped": 76, "updated_utc": "2026-12-09T06:49:25.850Z"}}
- Generation: 1173
- Artifact: build\game\generation-1173\game-g1173.dll
- Journal path: C:\mimita-v9\logs\2026-12-10\20261210_154414_01\server-01\events.jsonl
- Session ID: session-5dd76ed3405a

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
    "code_hash": "bb707aabb397931e3b129f0a71e1fd596745c2b0c63eb1b6ede1b29f349680aa",
    "dll": "build\\game\\generation-1173\\game-g1173.dll",
    "generation": 1173,
    "revision": "d740eb2fa4751a5a81fb488854d73ebbe5a59253f9d7461cc8abca066a3815d4",
    "status": "ok"
  },
  "game_ready": {
    "dll": "build\\game\\generation-1173\\game-g1173.dll",
    "generation": 1173,
    "published_utc": "2026-12-10T05:07:48.952Z",
    "revision": "d740eb2fa4751a5a81fb488854d73ebbe5a59253f9d7461cc8abca066a3815d4",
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
