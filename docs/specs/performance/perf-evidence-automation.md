# Perf evidence automation

Status: **ACTIVE (2026-12-02)**. Owner: performance evidence. Companions:
[performance.md](performance.md), [culling-and-work-avoidance.md](culling-and-work-avoidance.md),
`docs/specs/dev-loop/dev-loop.md`, and the DRAFT
[repository source-level attribution contract](repo-source-attribution.md).

## Purpose

A human should be able to watch any agent test run and see the performance
state without asking an agent, and the journal should already contain the
answer. No FPS claim may depend on a number that was not recorded with its
context.

## The 1 Hz record

Every client run writes, once per second while the performance report is on:

- `performance.fps` — fps, frame-time percentiles, over-budget count,
  `npcs_active`, `focused`;
- `performance.report` — frame/cycle/swap/sleep/overlay ms, server tick rate,
  published generation, `scopes[]` (`name`, `self_ms`, `incl_ms`), `focused`;
- `client.frame.gate` — frame acceptance window, `work_ms`, `sleep_ms`,
  `actual_ms`, `profile`, `focused`.

`perf_report 2` is on by default for every visible agent/test run; the harness
delivers it through the agent command queue (`perf_report 2`).

## Focus is part of the measurement

An unfocused or occluded window may stop being composed, so `Swap` can return
without presenting. A frame rate measured unfocused is **not** comparable with
the same scene focused.

- Every perf record carries `focused` (1 = this process owns the foreground
  window).
- `client.window.focus` is emitted on every focus change, with the new state.
- A focused/unfocused A/B at the same camera is the only accepted way to claim
  a focus effect.
- `measurement_class` for a gate record is `focused`, `unfocused` or
  `occluded`; acceptance runs are `focused`.

## Automatic finding

`devscripts/perf-watch.py <run-id | journal | --latest>` reads a client journal
and reports:

- frame distribution split by focus state,
- the costliest frame scopes across the run, ranked by self time,
- focus-change count and the worst seconds,
- one verdict line naming the failing budget and the top scope.

`--issue` appends the report to the performance issue. The script is read-only:
it never launches, stops or edits a run.

## Acceptance

- A run's journal alone answers: how fast, in what focus state, which scopes
  dominated, what the server tick rate was, for which build and generation.
- `perf-watch.py` reproduces that answer without reading source or asking an
  agent.
- A claim about a focus effect is backed by a focused/unfocused pair from the
  same camera in the same build.
