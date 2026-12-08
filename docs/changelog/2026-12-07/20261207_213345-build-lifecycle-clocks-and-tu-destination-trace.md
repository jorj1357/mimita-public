// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Build lifecycle clocks and TU destination trace

# Task

- Task ID: codex-desktop-chat:build-lifecycle-clock-20261207
- Session ID: codex-desktop-chat:build-lifecycle-clock-20261207
- Owner: trace-clock-spec
- Focus: issue-136d4553ff92
- Summary: Add persistent issue work clocks and two completion levels, and trace compiler source-to-object progress with UTC and millisecond duration data.
- Status: complete
- Date, time, timezone: 2026-12-07T21:33:44+00:00
- Branch: codex/creative-studio
- Base commit: 85edd64bb811f53c4cd04ce12a2ecf770c0998be
- Final commit: 85edd64bb811f53c4cd04ce12a2ecf770c0998be

# Pre-existing changes

- Exact status output: full `git status --short` failed while traversing
  submodule `external/libjuice` with permission denied. Scoped `git diff` was
  used for the seven tracked paths below; the new persistent prompt is
  untracked. Do not interpret the generator's automatic `(clean)` placeholder
  as evidence that the workspace had no changes.
- Files not created or modified by this session: not fully enumerable because
  the full repository status command failed at the inaccessible submodule.

# Requested behavior

- Begin the delivery timer at first purposeful work, including planning.
- Track Level 1 runtime proof plus passing regression evidence separately from
  Level 2 human acceptance, and queue Level 1 work for review.
- Trace build translation units from submitted source through exact object
  destination, with ISO 8601 UTC and millisecond timing.
- Preserve a reusable persistent-agent prompt that continues to measure build
  latency and header fan-out over future attempts.
- Establish a current dependency-graph snapshot and keep fan-in counts separate
  from actual build-time cost.

# Decision record

Repeat this block once per change. A source or config change with no rejected
alternative or no falsifiable check is incomplete.

**Change: issue lifecycle clocks and two proof levels**
- Problem and observed evidence (run/issue link): issue-136d4553ff92 and the
  user's clarification distinguish purposeful work, autonomous proof, and
  human acceptance. Existing phase timing did not expose those endpoints or a
  human-review queue.
- Options considered:
  1. Count issue creation/claim as work start - rejected because creation can
     happen days before anyone begins purposeful planning or investigation.
  2. Start on first purposeful phase, persist UTC and process-scoped monotonic
     boundaries, and record Level 1/Level 2 independently - chosen.
- Why this option: it separates idea age, delivery latency, autonomous proof,
  and human acceptance without comparing monotonic values across processes.
- Falsifiable check: focused tests assert planning starts the clock, stage
  records contain process/monotonic boundaries, Level 1 requires proven runtime
  events and an existing passing regression artifact, and Level 1 appears in
  `issue review-queue` until Level 2 is recorded for the same runtime evidence.
- Rollback: revert `agent_coord.py`, its focused tests, and the lifecycle
  portions of the three linked specs; SQLite additions are additive columns and
  tables, so rollback leaves unused data but does not remove prior state.

**Change: per-translation-unit source-to-object trace**
- Problem and observed evidence (run/issue link): issue-136d4553ff92 requires
  reconstructing each compiler action and its destination; current live
  progress showed source paths but not the object output path.
- Options considered:
  1. Infer destination later from source/cache naming - rejected because
     inference may be wrong when cache selection or generation details change.
  2. Record the actual object path passed to the compiler at submission, start,
     and completion, with UTC and monotonic timing - chosen.
- Why this option: the object path is available where the worker schedules the
  compiler, so the trace can show the exact destination without reconstruction.
- Falsifiable check: the focused TU trace test verifies the structured start
  and completion rows contain source, object path, compiler, flags identity,
  submitted/start/end timestamps, queue wait, and duration milliseconds. It
  also verifies each line of a multiline compiler log becomes its own timed
  JSONL row.
- Rollback: revert the worker, GUI, and TU trace test hunks. No C++ artifact or
  cache state is changed by this instrumentation.

**Change: persistent goal prompt and current fan-out snapshot**
- Problem and observed evidence (run/issue link): the user asked for a
  persistent goal agent that keeps improving measurement accuracy. Current
  graph evidence also showed stale depfiles, so raw fan-in needs a confidence
  label.
- Options considered:
  1. Put the request only in chat - rejected because future activations would
     not have a durable goal or baseline.
  2. Save a repo prompt with a dated graph snapshot and explicit uncertainty -
     chosen.
- Why this option: agents can resume from the same known evidence, then refresh
  it instead of assuming old counts remain current.
- Falsifiable check: prompt contains the exact graph command, revision,
  counts, top headers, stale-record count, and instructions to compare actual
  rebuilt TUs and wall time before selecting a split.
- Rollback: remove the new persistent prompt and revert this changelog section.

# Specification alignment

- Current specification paths: `docs/specs/dev-loop/change-to-evidence-latency.md`,
  `docs/specs/dev-loop/agent-coordination.md`,
  `docs/specs/dev-loop/build-time-observability.md`,
  `docs/architecture/headers/header-hygiene.md`.
- Exact requirements: first purposeful phase starts work timing; Level 1 is
  pinned runtime plus regression evidence; Level 2 is human acceptance of the
  same result; per-TU records preserve exact source/object and timing.
- Why the change follows the specification: it adds the storage, summary,
  timeline, CLI, GUI, and tests for the specified endpoints.
- Conflicts or decisions: no full build was started because this change only
  touches Python tooling and documentation; there is no changed C++ TU to
  compile. The next approved real build must verify the live progress stream.
- Level 2 limitation: the coordination CLI stores the caller and supplied
  reviewer name but does not authenticate a human identity. The persistent
  prompt forbids the agent from recording Level 2 and requires it to present
  the review queue and wait for the user. Treat the stored name as an
  unauthenticated acceptance claim.
- Current fan-out snapshot: `python devscripts/dependency_graph.py --top 20`
  reported 1,566 depfiles, 719 sources, 647 headers, and 25 stale source
  records at revision `8efd7cdb10ef548d2182243021c4b82b6fcdb147a00de8e08392dbc5732f51de`.
  Highest fan-in was `src/pch.h` 634, `src/debug/structured-log.h` 378,
  `src/physics/physics-types.h` 319, and
  `src/physics/movement/movement-types.h` 301. These are dependency counts,
  not build-time rankings.

# Exact implementation changes

## File: `devscripts/agent_coord.py`

- Lines/functions/headings: `issue_milestones`, `_ensure_work_columns`,
  `_ensure_issue_columns`, `_issue_time_summary`, `issue_timeline`, issue
  milestone methods/CLI, `work_start`, `work_phase`, `_close_active_work_phase`.
- Old content or behavior: issue effort/phase reports lacked explicit work,
  proof, acceptance milestones and process-scoped clock metadata.
- New content or behavior: adds additive SQLite migrations, separate
  Level 1/Level 2 milestones, a human review queue, issue lifecycle durations,
  monotonic boundaries with process identity when comparable, and UTC fallback.
- Reason: make elapsed time and proof state reviewable across activations.
- Why unrelated behavior is preserved: existing work phases, evidence records,
  and build authority remain intact.

## File: `devscripts/game_build_worker.py` and `devscripts/dev_loop/gui.py`

- Lines/functions/headings: `Progress.log`, `Progress.start_source`,
  `Progress.record`, `compile_one`, `record_compile_result`, and live/detail
  progress rendering.
- Old content or behavior: translation-unit progress omitted exact object path
  and structured log lines lacked per-line timestamp fields.
- New content or behavior: emits source and exact object destination, compiler
  and flags identity, submitted/start/end UTC, queue wait, duration, attempt and
  generation identity; the dashboard displays source -> object.
- Reason: expose exactly which file compiles to which output and how long it
  waits/runs.
- Why unrelated behavior is preserved: compiler commands and generated C++
  objects are unchanged.

## File: `devscripts/quality/test_agent_coord.py`

- Lines/functions/headings: lifecycle milestone, clock, and TU trace tests.
- Old content or behavior: no assertions for the new clocks or exact object
  destination.
- New content or behavior: focused coverage for planning start, monotonic clock
  identity, Level 1/2 queue behavior, and TU trace fields.
- Reason: keep the new evidence contract executable.
- Why unrelated behavior is preserved: test-only fixtures use temporary state.

## Files: linked specs and `docs/workflows/persistent-build-and-fanout-measurement-agent.md`

- Lines/functions/headings: lifecycle timing rules, build-TU trace acceptance,
  and copyable persistent goal prompt.
- Old content or behavior: no integrated prompt encoded the clarified timer,
  two completion levels, and future fan-out measurement goal.
- New content or behavior: durable contracts and an agent prompt that ranks
  measured bottlenecks, compares controlled attempts, and preserves build
  authority.
- Reason: keep the goal continuous across chats and agents.
- Why unrelated behavior is preserved: no shared build policy is changed.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `devscripts/agent_coord.py` | issue phases only | lifecycle clocks, two milestones, review queue | requested latency accounting | revert this file's changes; additive SQLite records remain unused |
| `devscripts/game_build_worker.py` | TU path only | source-to-object trace and time fields | exact compiler destination and duration | revert worker changes |
| `devscripts/dev_loop/gui.py` | source path display | source -> object display | make current compiler output visible | revert GUI changes |
| `devscripts/quality/test_agent_coord.py` | no focused coverage | clock, milestone, and TU tests | verification | revert test changes |
| three dev-loop specs | prior coverage | clocks, proof levels, TU output | durable contract | revert spec edits |
| `docs/workflows/persistent-build-and-fanout-measurement-agent.md` | no prompt | reusable persistent goal prompt | user request | remove the new file |

# Contract / ABI changes

- Contract:
- Version bump:
- Compatibility:
- Reverse:

# State / schema changes

- Domain: shared coordination SQLite database.
- Old schema: issue had plan readiness but no first-purposeful-work column;
  work phases had UTC/elapsed only; no issue milestone table.
- New schema: `first_intentional_work_utc`, process-scoped monotonic and process
  identity fields on work phases, plus `issue_milestones` rows for Level 1/2.
- Migration: idempotent `CREATE TABLE IF NOT EXISTS` and additive column checks
  in `CoordStore` initialization. Existing records receive neutral defaults.
- Reverse: code rollback can leave additive columns/tables unused. Do not drop
  milestone or timing rows as part of rollback.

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

- Focused skill paths and results: no skill-specific changes.
- Tests and exact commands: `python -m py_compile devscripts/agent_coord.py
  devscripts/game_build_worker.py devscripts/dev_loop/gui.py
  devscripts/quality/test_agent_coord.py`; and
  `python -m unittest
  devscripts.quality.test_agent_coord.AgentCoordTests.test_build_translation_unit_trace_pins_source_and_object
  devscripts.quality.test_agent_coord.AgentCoordTests.test_issue_time_age_timeline_and_report
  devscripts.quality.test_agent_coord.AgentCoordTests.test_issue_two_completion_levels_and_review_queue`;
  all passed.
- Build status: no build requested. At inspection, generation 1099 was
  published and the root loop reported idle/waiting for an explicit build; this
  Python-only change does not alter C++ build inputs.
- Runtime or hot-reload evidence: none for this change; existing live server
  was left untouched. This is not Level 1 or human acceptance evidence.
- Output files: no generated build artifacts.
- `git diff --stat` for tracked implementation/spec files: 601 insertions,
  27 deletions across seven tracked files; the persistent prompt is a new
  untracked file. The full status command remains blocked by the submodule
  permission error noted above.

# Measured evidence

- Before values:
- After values:
- Timestamps:
- Tick/frame/network measurements:

# Regression review

- Regression entry appended: no.
- Why this is or is not a confirmed regression: no confirmed regression was
  observed; focused validation found and corrected a test query ordering issue
  before completion.
- Related regression paths: focused tests in
  `devscripts/quality/test_agent_coord.py`.

# Human acceptance

- Visual review: not performed.
- Gameplay review: not applicable to this tooling-only change.
- Multiplayer review: not performed.
- Still unverified: live progress output in a canonical build and measured
  telemetry overhead; the new code has only focused Python test evidence.

# Agent handoff context

- Owner: trace-clock-spec
- Focus: issue-136d4553ff92
- Files to check: the changed worker, progress GUI, coordination store, specs,
  persistent prompt, and focused tests listed above.
- What another agent should not redo: lifecycle clocks, two-level milestone
  model, and source-to-object fields are implemented and focused tests pass.
- Next exact step: on the next relevant approved build, verify JSONL and live
  dashboard show actual source -> object, queue/compile timing, and build
  attempt identity; measure logging overhead and update issue-136d4553ff92.

# Automatic evidence

- Branch/base/final: codex/creative-studio / 85edd64bb811f53c4cd04ce12a2ecf770c0998be / 85edd64bb811f53c4cd04ce12a2ecf770c0998be
- Git status: captured below
- Diff stat: captured below
- Build identity: {"dev_loop": {"build_authority": "dev-loop", "build_status": "published_stale", "latest_build_stale": true, "latest_successful_build": "2026-12-06T19:03:00.569282Z", "latest_successful_build_id": "2026-12-06T19:03:00.569282Z:932e6f5d13b5e7eb074e3fa18d83c02a8a72de1b80bf014ce6ef738165faed2f", "latest_successful_source_generation": 5}, "game_current": {"build_mode": "debug", "code_hash": "a3e6fb5d5db9c0f051e5c37b41f2cffe9c2181dcd6625692628d2fcd8f877cdf", "dll": "build\\game\\generation-1099\\game-g1099.dll", "generation": 1099, "revision": "8efd7cdb10ef548d2182243021c4b82b6fcdb147a00de8e08392dbc5732f51de", "status": "ok"}, "game_ready": {"dll": "build\\game\\generation-1099\\game-g1099.dll", "generation": 1099, "published_utc": "2026-12-07T21:28:54.773Z", "revision": "8efd7cdb10ef548d2182243021c4b82b6fcdb147a00de8e08392dbc5732f51de", "status": "ready"}, "progress": {"compiled": 20, "elapsed_s": 262.01, "phase": "build_complete", "result": "success", "skipped": 67, "updated_utc": "2026-12-06T19:02:57.551Z"}}
- Generation: 1099
- Artifact: build\game\generation-1099\game-g1099.dll
- Journal path: C:\mimita-v9\logs\2026-12-07\20261207_205810\server-01\events.jsonl
- Session ID: codex-desktop-chat:build-lifecycle-clock-20261207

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
Full git status unavailable: permission denied in external/libjuice submodule.
Scoped diff: seven tracked files; persistent prompt is untracked.
```

## Captured diff stat

```text
Seven tracked files: 601 insertions(+), 27 deletions(-); one new untracked
prompt file is not included in git diff --stat.
```

## Captured changed paths

```text
devscripts/agent_coord.py
devscripts/game_build_worker.py
devscripts/dev_loop/gui.py
devscripts/quality/test_agent_coord.py
docs/specs/dev-loop/agent-coordination.md
docs/specs/dev-loop/build-time-observability.md
docs/specs/dev-loop/change-to-evidence-latency.md
docs/workflows/persistent-build-and-fanout-measurement-agent.md (untracked)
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
    "code_hash": "a3e6fb5d5db9c0f051e5c37b41f2cffe9c2181dcd6625692628d2fcd8f877cdf",
    "dll": "build\\game\\generation-1099\\game-g1099.dll",
    "generation": 1099,
    "revision": "8efd7cdb10ef548d2182243021c4b82b6fcdb147a00de8e08392dbc5732f51de",
    "status": "ok"
  },
  "game_ready": {
    "dll": "build\\game\\generation-1099\\game-g1099.dll",
    "generation": 1099,
    "published_utc": "2026-12-07T21:28:54.773Z",
    "revision": "8efd7cdb10ef548d2182243021c4b82b6fcdb147a00de8e08392dbc5732f51de",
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
