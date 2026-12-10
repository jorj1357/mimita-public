// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Automatic issue context thread intake

# Task

- Task ID: session-36971ef26553
- Session ID: session-36971ef26553
- Owner: automatic-issue-context-routing
- Focus: issue-91e3384b219b; ctx-02fee99668e4; agent-context-contract
- Summary: Implemented durable append for user contexts linked to an issue, with source_ref idempotency, identical-text distinct occurrences, wrong-issue collision protection, and no duplicate copy on initial issue creation. Updated the context contract. Syntax and whitespace checks passed; replayed ctx-02fee99668e4 and confirmed one thread marker. Prompt adapter integration and 20-turn acceptance remain.
- Status: intake API implemented; adapter coverage incomplete
- Date, time, timezone: 2026-12-09T02:31:18+00:00
- Branch: codex/creative-studio
- Base commit: efe18126ccb1e4bc3b987a2cda47040166220a5d
- Final commit: efe18126ccb1e4bc3b987a2cda47040166220a5d

# Pre-existing changes

- Exact status output:
- Files not created or modified by this session:

# Requested behavior

Each time the user brings up an existing issue, preserve that utterance once
and add it to that issue's durable history automatically. Retries must not
duplicate it, and separate mentions must not disappear merely because their
wording is identical. Context with no safe issue route stays visible for review.

# Decision record (required for every source or config change)

This is Python coordination source, not game source/config. Record the choice
and a falsifiable check here because it changes the shared intake behavior.

## Change: Append issue-linked user context at the shared intake boundary
- Problem and observed evidence (run/issue link): User context was captured and
  linked but was not guaranteed to appear in the issue's append-only markdown.
  Issue `issue-91e3384b219b` and context `ctx-02fee99668e4` track this request.
- Options considered:
  1. Keep relying on agents to remember a separate `issue suggest` call -
     rejected because captured context can remain linked without a thread entry.
  2. Append from primary `context add`/`link`/`move` - chosen because these are
     the shared routing owners used by intake adapters.
- Why this option: The one owner makes the durable issue trail follow the
  context route; a stable context marker makes replay idempotent.
- Falsifiable check: Replaying context `ctx-02fee99668e4` with the same source
  reference returns `created=false` and leaves exactly one marker in issue
  `issue-91e3384b219b`. A second source reference with identical quote text
  creates a distinct context/entry.
- Rollback: Revert only `_append_user_context_to_issue`, the source-reference
  matching changes, and the primary-link calls in `devscripts/agent_coord.py`;
  keep unrelated edits in that shared file.

# Specification alignment

- Current specification paths: `docs/specs/dev-loop/agent-context-contract.md`.
- Exact requirements: linked user context must become one durable issue
  discussion entry; source-reference retries are idempotent; identical text
  from distinct messages remains distinct; ambiguous routes are not guessed.
- Why the change follows the specification: the coordination store's context
  intake and primary-link owners now perform the append once using a marker
  keyed to the immutable context ID.
- Conflicts or decisions: prompt adapters remain responsible for supplying the
  stable source reference and resolved issue ID. No adapter source was
  available in this checkout to modify.

# Exact implementation changes

## File: `path/to/file`

- Lines/functions/headings: `CoordStore.user_context_add`,
  `CoordStore.user_context_link`, `CoordStore.user_context_move`,
  `_append_user_context_to_issue`, and `CoordStore.issue_add`.
- Old content or behavior: same-quote messages could collapse by quote hash;
  context linking only updated link rows and did not ensure a thread entry.
- New content or behavior: occurrence identity follows stable `source_ref`,
  primary links append the exact quote with a context marker, same-ref retries
  avoid duplicate links/entries, changed text under a reused source ref fails,
  and initial issue creation avoids copying the initial quote twice.
- Reason: fulfill automatic durable issue history at the shared intake owner.
- Why unrelated behavior is preserved: a pre-existing diff in
  `build_request_lifecycle` was observed in `devscripts/agent_coord.py` and left
  untouched; rollback is scoped to the new hunks only.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `devscripts/agent_coord.py` | Linked context did not guarantee an issue-thread append; quote hash could collapse separate mentions. | Primary linked context appends once by context ID; stable source ref defines retry identity. | Shared intake owner enforces the behavior. | Revert only the listed helper and call-site hunks; preserve other changes. |
| `docs/specs/dev-loop/agent-context-contract.md` | Described context capture/linking without the issue-thread append guarantee. | Defines append, idempotency, repeated-text, and routing behavior. | Durable contract. | Revert the added user-context rules and decision entry. |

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

- Focused skill paths and results: `docs/specs/dev-loop/agent-context-contract.md`
  and `docs/workflows/issue-intake-and-triage.md` reviewed.
- Tests and exact commands: no test suite run. `python -m py_compile
  devscripts/agent_coord.py` passed; `git diff --check --
  devscripts/agent_coord.py docs/specs/dev-loop/agent-context-contract.md`
  passed. Replayed the same context with the same source reference; it returned
  `created=false` and the issue document contains one
  `<!-- user-context:ctx-02fee99668e4 -->` marker.
- Build status: not applicable; no C++ or game build inputs changed.
- Runtime or hot-reload evidence: not applicable; no game runtime changed.
- Output files: issue `issue-91e3384b219b` and its linked context.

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

- Owner: automatic-issue-context-routing
- Focus: issue-91e3384b219b; ctx-02fee99668e4; agent-context-contract
- Files to check:
- What another agent should not redo:
- Next exact step:

# Automatic evidence

- Branch/base/final: codex/creative-studio / efe18126ccb1e4bc3b987a2cda47040166220a5d / efe18126ccb1e4bc3b987a2cda47040166220a5d
- Git status: captured below
- Diff stat: captured below
- Build identity: {"dev_loop": {"build_authority": "dev-loop", "build_status": "published_stale", "latest_build_stale": true, "latest_successful_build": "2026-12-06T19:03:00.569282Z", "latest_successful_build_id": "2026-12-06T19:03:00.569282Z:932e6f5d13b5e7eb074e3fa18d83c02a8a72de1b80bf014ce6ef738165faed2f", "latest_successful_source_generation": 5}, "game_current": {"build_mode": "debug", "code_hash": "c209740d6cb29dd64aa54b1be2eb9f768eaca43428a5dbe7d7cb8f877a980cf6", "dll": "build\\game\\generation-1128\\game-g1128.dll", "generation": 1128, "revision": "296c958444153454cb23c0e5a8b3cfa875e65c7a851d4a37ac6acf2b77d8ae28", "status": "ok"}, "game_ready": {"dll": "build\\game\\generation-1128\\game-g1128.dll", "generation": 1128, "published_utc": "2026-12-09T01:38:11.378Z", "revision": "296c958444153454cb23c0e5a8b3cfa875e65c7a851d4a37ac6acf2b77d8ae28", "status": "ready"}, "progress": {"compiled": 20, "elapsed_s": 262.01, "phase": "build_complete", "result": "success", "skipped": 67, "updated_utc": "2026-12-06T19:02:57.551Z"}}
- Generation: 1128
- Artifact: build\game\generation-1128\game-g1128.dll
- Journal path: C:\mimita-v9\logs\2026-12-09\20261209_011345\server-01\events.jsonl
- Session ID: session-36971ef26553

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
    "code_hash": "c209740d6cb29dd64aa54b1be2eb9f768eaca43428a5dbe7d7cb8f877a980cf6",
    "dll": "build\\game\\generation-1128\\game-g1128.dll",
    "generation": 1128,
    "revision": "296c958444153454cb23c0e5a8b3cfa875e65c7a851d4a37ac6acf2b77d8ae28",
    "status": "ok"
  },
  "game_ready": {
    "dll": "build\\game\\generation-1128\\game-g1128.dll",
    "generation": 1128,
    "published_utc": "2026-12-09T01:38:11.378Z",
    "revision": "296c958444153454cb23c0e5a8b3cfa875e65c7a851d4a37ac6acf2b77d8ae28",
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
