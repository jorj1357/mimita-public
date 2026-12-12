// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Repo source attribution draft

# Task

- Task ID: session-20261210-182527
- Session ID: session-20261210-182527
- Owner: repo-work-attribution
- Focus: issue-74a220f83f1f
- Summary: Drafted a language-neutral, test-linked CPU and memory source attribution contract and created its implementation issue.
- Status: NEEDS_SPEC_DECISION
- Date, time, timezone: 2026-12-10T18:25:30+00:00
- Branch: codex/creative-studio
- Base commit: 8af2a754d7416ef1cc7421a3f2175a8a6b9c404d
- Final commit: 8af2a754d7416ef1cc7421a3f2175a8a6b9c404d

# Pre-existing changes

- Path-scoped status before changelog creation: `M docs/ROUTER.md`,
  `M docs/specs/performance/perf-evidence-automation.md`, plus the new issue and
  spec files listed below. These are this session's edits.
- Full repository status could not be read because Git reported permission
  denied in submodule `external/libjuice`; unrelated submodule/worktree state is
  unknown and was preserved.
- Files not created or modified by this session: all other paths.

# Requested behavior

The user wants a repository-wide, language-neutral report mapping CPU and
memory to source locations over exact ISO 8601 UTC bounds, identifying how the
measurements were collected, linking the exact test/run/build/journals, and
suggesting what to inspect next.

# Decision record (required for every source or config change)

Repeat this block once per change. A source or config change with no rejected
alternative or no falsifiable check is incomplete.

## Change: Draft the source attribution contract and route
- Problem and observed evidence: existing WPR capture and selected C++
  callsite/runtime scopes identify some source costs, but no unified report
  joins language source locations, live allocation sites, process memory,
  test identity, and UTC bounds. Existing allocation hooks count cumulative
  bytes but do not identify currently live bytes by source line. Issue:
  `issue-74a220f83f1f`.
- Options considered:
  1. Attribute process RSS/private bytes to source lines - rejected because
     those counters do not identify which source allocated resident or
     committed pages.
  2. Claim one profiler resolves every runtime - rejected because native,
     Python, and JavaScript samples need different symbol/allocation adapters.
  3. Define a language-neutral report contract with adapters and explicit
     coverage while reusing current owners - chosen.
- Why this option: it makes estimates, denominators, coverage, process memory,
  allocation bytes, and test identity auditable without implying exact
  per-line RAM ownership.
- Falsifiable check: after agreement and implementation, profile a pinned
  C++/Python/JavaScript scenario with known hot functions and allocation sites;
  verify resolved locations, measured coverage, normalized CPU shares, separate
  process-memory counters, exact UTC/test/build links, measured overhead, and
  explicit unsupported/unresolved results.
- Rollback: remove the DRAFT spec and router link; the prior tools remain
  independently valid.

# Specification alignment

- Current specification paths: `docs/specs/performance/performance.md`,
  `docs/specs/performance/perf-evidence-automation.md`,
  `docs/specs/dev-loop/system-resource-measurement.md`,
  `docs/operations/performance/wpr-cpu-capture.md`,
  `docs/specs/debug-logging/canonical-jsonl.md`, and
  `docs/workflows/measurement-hypothesis-driven-improvement.md`.
- Exact requirements: tie source samples to process/build/run identity; state
  CPU and memory denominators; label missing symbols/counters unknown; keep
  profiler failure separate from build/test status.
- Why this follows the specifications: it reuses current resource sampling,
  WPR, runtime scopes, and run journals; it stays DRAFT and does not supersede
  active performance rules.
- Conflicts or decisions: supported adapters, event names, overhead thresholds,
  and artifact retention remain open and block implementation.

# Exact implementation changes

## Files

- `docs/specs/performance/repo-source-attribution.md`: added the DRAFT report
  contract, evidence, owners/reuse, CPU/memory definitions, failure handling,
  acceptance, open decisions, migration phases, and decision log.
- `docs/ROUTER.md`: added a route for repository-wide source-level CPU/memory
  profiling.
- `docs/specs/performance/perf-evidence-automation.md`: linked the DRAFT as a
  companion without changing its active runtime-scope contract.
- `docs/issues/capability/20261210-repo-wide-source-level-cpu-and-memory-attributio-issue-74a220f83f1f.md`:
  created a complete capability issue with the user request and proof criteria.
- No source, config, runtime, build, or test behavior changed.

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

- Focused skill paths and results: `docs/skills/spec-writing-v1.md`,
  `docs/skills/spec-behavior-review-v1.md`, and
  `docs/skills/documentation-checker-v1.md` read. The new report distinguishes
  sampled CPU, process memory, and allocation-site bytes.
- Tests and exact commands: none run; this activation created a design draft,
  not an implementation.
- Build status: no build requested; no compiler inputs changed.
- Runtime or hot-reload evidence: none collected for the proposed pipeline.
- Output files: DRAFT spec, complete issue, router route, and this changelog.

# Measured evidence

- Before values: existing WPR/C++ callsite and runtime-scope examples are
  documented in the DRAFT. Existing process memory and aggregate allocation
  counters do not provide source-level live-memory attribution.
- After values: not applicable; no profiler was implemented or run.
- Timestamps: generated changelog metadata records
  `2026-12-10T18:25:30Z`.
- Tick/frame/network measurements: none.

# Regression review

- Regression entry appended: yes/no
- Why this is or is not a confirmed regression:
- Related regression paths:

# Human acceptance

- Visual review:
- Gameplay review:
- Multiplayer review:
- Still unverified: profiler-owner agreement, sampling overhead, language
  adapter coverage, allocation-site accuracy, and final human acceptance.

# Agent handoff context

- Owner: repo-work-attribution
- Focus: issue-74a220f83f1f
- Files to check: the DRAFT spec and `issue-74a220f83f1f`, WPR and system
  resource specifications, `devscripts/perf-watch.py`,
  `devscripts/perf-attribution.py`, `src/perf/perf-frame.cpp`, and
  `src/perf/perf-allocator.cpp`.
- What another agent should not redo: the existing WPR sampled C++ source-line
  path, runtime frame-scope report, or process/host resource sampler.
- Next exact step: performance, runtime, and memory-profiler owners review the
  open decisions in Section 12; record decisions in the issue and spec; set the
  spec to AGREED only when the owners agree.

# Automatic evidence

- Branch/base/final: codex/creative-studio / 8af2a754d7416ef1cc7421a3f2175a8a6b9c404d / 8af2a754d7416ef1cc7421a3f2175a8a6b9c404d
- Git status: captured below
- Diff stat: captured below
- Build identity: {"dev_loop": {"build_authority": "dev-loop", "build_status": "published_stale", "latest_build_stale": true, "latest_successful_build": "2026-12-09T06:49:27.878121Z", "latest_successful_build_id": "2026-12-09T06:49:27.878121Z:549b48b5ea2bba3dd6e34d6a311694dbc6bb39641f5c376ebac687e02681d610", "latest_successful_source_generation": 15}, "game_current": {"build_mode": "debug", "code_hash": "10249fd9e458cf6bb31008b5eafff5ac4392dce78d5f9814edf8f8a77c144465", "dll": "build\\game\\generation-1179\\game-g1179.dll", "generation": 1179, "revision": "73b25697e671ebf2dfa3969407e2db1591105f243a68c022da876aa6b8b7617b", "status": "ok"}, "game_ready": {"dll": "build\\game\\generation-1179\\game-g1179.dll", "generation": 1179, "published_utc": "2026-12-10T17:27:16.769Z", "revision": "73b25697e671ebf2dfa3969407e2db1591105f243a68c022da876aa6b8b7617b", "status": "ready"}, "progress": {"compiled": 11, "elapsed_s": 55.657, "phase": "build_complete", "result": "success", "skipped": 76, "updated_utc": "2026-12-09T06:49:25.850Z"}}
- Generation: 1179
- Artifact: build\game\generation-1179\game-g1179.dll
- Journal path: C:\mimita-v9\logs\2026-12-10\20261210_154414_01\server-01\events.jsonl
- Session ID: session-20261210-182527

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
Path-scoped edits: docs/ROUTER.md; docs/specs/performance/perf-evidence-automation.md; plus new issue/spec/changelog. Full status blocked by permission denied in external/libjuice submodule.
```

## Captured diff stat

```text
Documentation and issue intake only; full repository diff unavailable because Git status fails on external/libjuice submodule.
```

## Captured changed paths

```text
docs/ROUTER.md
docs/specs/performance/perf-evidence-automation.md
docs/specs/performance/repo-source-attribution.md
docs/issues/capability/20261210-repo-wide-source-level-cpu-and-memory-attributio-issue-74a220f83f1f.md
docs/changelog/2026-12-10/20261210_182531-repo-source-attribution-draft.md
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
    "code_hash": "10249fd9e458cf6bb31008b5eafff5ac4392dce78d5f9814edf8f8a77c144465",
    "dll": "build\\game\\generation-1179\\game-g1179.dll",
    "generation": 1179,
    "revision": "73b25697e671ebf2dfa3969407e2db1591105f243a68c022da876aa6b8b7617b",
    "status": "ok"
  },
  "game_ready": {
    "dll": "build\\game\\generation-1179\\game-g1179.dll",
    "generation": 1179,
    "published_utc": "2026-12-10T17:27:16.769Z",
    "revision": "73b25697e671ebf2dfa3969407e2db1591105f243a68c022da876aa6b8b7617b",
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
