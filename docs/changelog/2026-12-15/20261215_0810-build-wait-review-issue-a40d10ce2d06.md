# Build-wait review: issue-a40d10ce2d06

## Date

2026-12-15

## Agent

`build-wait-reviewer`

## Session

- Wake: `wake-eab6d5662a4c` (queued 2026-12-14T22:48:58.009Z, launched
  2026-12-15T07:47:29.383Z, attempts=2, defer_seconds=32257), session
  `ses_d875445daffeNmBH6Cf0DWzh22`, work session `work-039115283c70`
- Work: bounded read-only review of `issue-a40d10ce2d06` (`game-dll-build` at
  `game_build`, elapsed `60.263s` vs a `60.0s` budget,
  wait_id `game-dll-build:2026-12-14T22:47:57.026Z`)

## Summary

No source or config edits, no build or test started, no fix or closure claimed.
The wait was a real budget trigger during a failed 139.887 s whole-game DLL
build attempt (compile failed in 104.077 s), not a stalled builder.

- Waited-on attempt `game-dll-20261214T224757326619Z-a58d12` (request
  `build-request-b584261403a0`, agent Atlas note `746ebcba21a8`, generation
  1252, source_generation 88, revision `fe94824306de...`, code_hash
  `b9ce7e9585fe...`) started 2026-12-14T22:47:57.326Z and completed
  22:50:17.213Z, total `139.887s`, FAILED in phase `compile`
  (`compile failed: 1 file(s) in 104.077s`). First compile error:
  `src/vehicles/vehicle-render.cpp:498:56: cannot call member function
  'float PhysicalEntitySystem::renderAlpha() const' without object`.
  Approved note expected `180.0s` (budget class under, overrun `-40.113s`).
- At the 60.263 s trigger (~22:48:57.289Z) the build was in compile, ~79 s
  before failure. Phase durations: compile 104.109 s, toolchain_setup
  25.494 s, object_cache_scan 2.346 s; worker compile 104.077 s for 6
  compiled TUs and 736 skipped; slowest TUs `vehicle-commands.cpp` 48.918 s,
  `rl_lab_selftest.cpp` 13.856 s, `rl_lab_project.cpp` 13.653 s,
  `rocketsim-backend.cpp` 11.907 s, `vehicle-render.cpp` 7.619 s (failed);
  max per-TU queue wait ~95.1 s.
- Resource sidecar captured: 138 samples at 1 s; mean host CPU 88.164%, peak
  100.0%, minimum available memory 1,723,154,432 B (~1643 MiB); unavailable
  `matched_prebuild_resource_baseline`, `host_commit_charge_and_limit`,
  `journal_aligned_live_mode_workload_and_frame_tick_metrics`. Association
  only, not causation.
- Acceptance: wait_id/stage/reason/elapsed/request ids/evidence present;
  readiness ready score 10 missing []; exactly one issue for this wait_id;
  exactly one reviewer wake queued (`wake-eab6d5662a4c`, one request file).
  Open defects recurred and were appended to existing owners (no duplicate
  wait issue created):
  - `issue-6e08d89b55e3`: `evidence.reason` is a 240-char mid-JSON tail
    (`hase":"CSE","raw":"CSE ...`) byte-equal to
    `line.rstrip()[-240:]` of `.dev/build-timings/game-dll-20261214T224757326619Z-a58d12.jsonl`
    line 897 (`translation_unit.completed`, `src/vehicles/rocketsim-backend.cpp`).
  - `issue-9a4503f6ed68`: `evidence.build_id` is the runtime EXE artifact id
    `2026-12-14T02:38:11.339880Z` (matches `logs/2026-12-14/20261214_192338/run.json`),
    not the DLL attempt id; no structured `build_attempt_id` field and no
    `run_id`; generation 1252 is the last published generation (the failed
    attempt also reports generation 1252). Flat 60 s budget fired on an
    attempt whose approved note expected 180 s but which ended at 139.887 s.
    502 open issues share the wait title; the next occurrence at 22:51:07Z
    created separate `issue-3015611ee20d` (different wait_id).
  - `issue-6e2d7b91e7d9`: no `dev-loop.wait.over_budget` or
    `dev-loop.wait.reviewer-wake` event for this wait_id in retained journals
    (scanned `logs/`: 0 hits; `logs/2026-12-14` has only run dir
    `20261214_192338` with `run.json` and `server-01/`, no `dev-loop/`;
    `.dev/dev-loop-console.log` has 363 unable-to-record lines for
    `...20261214_192338\dev-loop`). Issue creation is verified by
    `coord.issue.opened` 2026-12-14T22:48:57.408Z in
    `.dev/agent-coord/events.jsonl`.
  - `issue-84c584957e65`: wake dispatch 32,311.374 s (~8 h 58 m 31.4 s) late
    and launched twice (codex pid 7692 at 07:46:38.278Z, then opencode pid
    28428 at 07:47:29.383Z after `wake.retry` 07:47:27.466Z). 149
    `wake.deferred` (91 batch_build_pending, 46 game_dll_building, 9
    wake_quota, 3 batch_build_active) and 441 `wake.daemon.error` on the
    request temp file from 6 daemon PIDs (WinError 5: 192, Errno 13: 132,
    WinError 32: 115, WinError 2: 2).
- Evidence-gap review: the three `brain_check.build_resource_gaps` keys
  (`game-dll-20261215T073921341220Z-a5333d`,
  `...T064734226571Z-ecaec0`, `...T064350555223Z-35b008`) were not recorded in
  `docs/issues`; appended once to `issue-136d4553ff92` with measured sample
  facts and messaged `daily-review-20261214` (issue-linked). Missing fields
  are unknown, not zero; no pressure cause inferred. `a5333d` is also cited
  as P0 build evidence on `issue-4192009048e0`.

## Decision record

- Problem: over-budget wait `game-dll-build:2026-12-14T22:47:57.026Z`
  produced `issue-a40d10ce2d06`; review had to determine whether the wait was
  real and whether the record/wake/journal evidence satisfied acceptance.
- Options considered: (a) implement the wait-identity/reason/journal/dispatch
  fixes in this activation, (b) append a read-only review and occurrence
  evidence to the existing owner issues, and route the new resource-sampling
  gap_keys to the existing build-resource issue.
  Option (a) was rejected because the wake task is review-only, the defects
  already have owning issues, and shared file edits require separate
  claim/ownership and build rules; option (b) was chosen and executed.
- Why: the wait was a genuine compile-phase overrun on an attempt that failed
  on a compile error before its expected 180 s budget; no new root cause was
  found beyond the already tracked defects. Falsifiable check: a later build
  whose wait record carries the real attempt id and a readable reason, whose
  `dev-loop.wait.over_budget` event appears in the active journal, and whose
  reviewer wake launches once promptly, would disprove these recurrence
  claims.

## Evidence

- `python devscripts/agent-coord.py --agent build-wait-reviewer issue review
  issue-a40d10ce2d06 --verdict confirmed-with-open-defects`
- Occurrence reviews appended: `issue-84c584957e65`,
  `issue-6e08d89b55e3`, `issue-6e2d7b91e7d9`, `issue-9a4503f6ed68`
- Gap suggestion and issue-linked message appended to
  `issue-136d4553ff92` for `game-dll-20261215T073921341220Z-a5333d`,
  `...T064734226571Z-ecaec0`, `...T064350555223Z-35b008`
- `.dev/build-timings/game-dll-20261214T224757326619Z-a58d12.json`, `.jsonl`,
  `.resource.json`
- `.dev/agent-wake/events.jsonl`, `.dev/agent-wake/requests/wake-eab6d5662a4c.json`
- `.dev/dev-loop-console.log` lines 701216-701217; `logs/2026-12-14/20261214_192338/run.json`
- `docs/issues/build-friction/20261214-wait-over-budget-game-dll-build-at-game-build-issue-a40d10ce2d06.md`

## Not proven

Build timing and dispatch evidence are not behavior proof. Fixes for the
truncated reason, stale identity/flat budget policy, missing wait journal
events, and late/duplicate wake dispatch remain recommendations on their owning
issues; no runtime behavior is claimed and no code was edited in this
activation.
