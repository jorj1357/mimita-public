# Build-wait review: issue-cce2ca3a6055

## Date

2026-12-15

## Agent

`build-wait-reviewer`

## Session

- Wake: `wake-1ed4fa5c6da0` (queued 2026-12-14T21:34:31.327Z, claimed
  2026-12-15T03:55:51.955Z, launched 03:55:51.987Z, attempts=2)
- Work: bounded read-only review of `issue-cce2ca3a6055` (`game-dll-build` at
  `game_build`, elapsed `60.431s` vs a `60.0s` budget,
  wait_id `game-dll-build:2026-12-14T21:33:30.206Z`), session
  `ses_d88285556ffe1eob6YD0L4XATy`

## Summary

No source or config edits, no build or test started, no fix or closure claimed.
The wait was a real budget trigger during a successful 77.002 s whole-game DLL
build (generation 1246), not a stalled builder. The build also overran its own
approved note budget of 60.0 s by 17.002 s.

- Waited-on attempt `game-dll-20261214T213330528622Z-8bd8e7` (request
  `build-request-a703ffb85cf1`, agent Newton, generation 1246,
  source_generation 0, revision `120214b2f3eb...`, changed path
  `devscripts/rocketgpu_fullstate_worker.cpp`) started 21:33:30.528Z and
  completed 21:34:47.530Z (published 21:34:47.515Z), total `77.002s`,
  worker_total `57.426s`, success. The 60 s trigger fired at ~21:34:30.637Z,
  ~16.9 s before publish.
- Dominant measured costs: toolchain_setup 34.274 s
  (dependency.rocketgpu_cpu 17.501 s, dependency.rocketsim_static 13.522 s),
  source_snapshot 8.758 s, compile 11.998 s with 1 TU compiled / 740 skipped
  (module-identity-provider.cpp 1.328 s), link 6.669 s. The build note
  (Newton `dc6765cdfa4f`) expected 60.0 s; postmortem class `over`,
  overrun 17.002 s.
- Resource sidecar captured for the attempt: 76 samples, mean host CPU 94.72%,
  peak 100%, min available memory 1346.6 MB; association only, not causation.
- Acceptance: wait_id/stage/reason/elapsed/request ids/evidence present;
  readiness ready score 10 missing []; exactly one issue for this wait_id;
  exactly one reviewer wake queued (`wake-1ed4fa5c6da0`, one request file,
  `wake.queued` 21:34:31.327Z). Open defects recurred and were appended to
  existing owners (no duplicate wait issue created):
  - `issue-6e08d89b55e3`: `evidence.reason` is a mid-JSON tail
    (`8436.294,"build_attempt_id":...`) from dev-loop `detail=line[-240:]`.
  - `issue-9a4503f6ed68`: `evidence.build_id` is the runtime EXE artifact id
    `2026-12-14T02:38:11.339880Z`, `generation` is null while the attempt
    published 1246; no structured `build_attempt_id` field. Flat 60 s budget
    measurement recorded.
  - `issue-6e2d7b91e7d9`: no `dev-loop.wait.over_budget` or
    `dev-loop.wait.reviewer-wake` event for this wait_id in retained journals
    (scanned all events.jsonl under `logs/`: 0 hits; only two dev-loop journals
    retained, both hours later).
  - `issue-84c584957e65`: wake dispatch 22,880.66 s (~6 h 21 m) late and
    launched twice (codex pid 29376, then opencode pid 19848; `wake.retry`
    02:48:25.749Z). 140 `wake.deferred` (75 batch_build_pending,
    62 game_dll_building, 3 wake_quota) and 149 `wake.daemon.error` on the
    request temp file from 6 daemon PIDs (WinError 5: 101, WinError 32: 29,
    Errno 13: 17, WinError 2: 2).
- Evidence-gap review: the three `brain_check.build_resource_gaps` keys belong
  to later builds (`game-dll-20261215T034420465447Z-0b048e`,
  `...033201497754Z-13d233`, `...032406367221Z-471ebb`) and were already handled
  by the sibling review for `issue-1767801be637` (suggestion on
  `issue-136d4553ff92`, message `msg-530cac96a8af`); not duplicated. The
  waited-on attempt has a captured sample.

## Decision record

- Problem: over-budget wait `game-dll-build:2026-12-14T21:33:30.206Z` produced
  `issue-cce2ca3a6055`; review had to determine whether the wait was real and
  whether the record/wake/journal evidence satisfied acceptance.
- Options considered: (a) implement the wait-identity/reason/journal/dispatch
  fixes in this activation, (b) append a read-only review and occurrence
  evidence to the existing owner issues. Option (a) was rejected because the
  wake task is review-only, the defects already have owning issues, and shared
  file edits require separate claim/ownership and build rules; option (b) was
  chosen and executed.
- Why: the wait was a genuine 77.002 s successful build exceeding its 60 s note
  budget; no new root cause was found beyond the four already tracked defects.
  Falsifiable check: a later build whose wait record carries the real attempt
  id/generation and a readable reason while its `dev-loop.wait.over_budget`
  event appears in the active journal would disprove the recurrence claims.

## Evidence

- `python devscripts/agent-coord.py --agent build-wait-reviewer issue review
  issue-cce2ca3a6055 --verdict confirmed-with-open-defects` (review id 1116)
- Occurrence reviews appended: `issue-84c584957e65` (id 1117),
  `issue-6e08d89b55e3` (id 1118), `issue-6e2d7b91e7d9` (id 1119),
  `issue-9a4503f6ed68` (id 1120)
- `.dev/build-timings/game-dll-20261214T213330528622Z-8bd8e7.json`,
  `.jsonl`, `.resource.json`
- `.dev/agent-wake/events.jsonl`, `.dev/agent-wake/requests/wake-1ed4fa5c6da0.json`
- `.dev/dev-loop-console.log` around line 701155; retained journals under
  `logs/2026-12-15/20261215_034100` and `20261215_034718`
- `docs/issues/build-friction/20261214-wait-over-budget-game-dll-build-at-game-build-issue-cce2ca3a6055.md`

## Not proven

Build timing and dispatch evidence are not behavior proof. Fixes for the
truncated reason, stale identity/flat budget policy, missing wait journal
events, and late/duplicate wake dispatch remain recommendations on their owning
issues; no runtime behavior is claimed and no code was edited in this
activation.
