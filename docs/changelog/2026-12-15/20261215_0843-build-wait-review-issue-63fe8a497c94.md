# Build-wait review: issue-63fe8a497c94

## Date

2026-12-15

## Agent

`build-wait-reviewer`

## Session

- Wake: `wake-938f62b4778d` (queued 2026-12-14T23:26:39.321Z, first codex
  launch 2026-12-15T08:23:07.834Z, effective opencode launch
  2026-12-15T08:29:12.294Z, attempts=2, defer_seconds=32550), session
  `ses_d872e1644ffezsJAiWmzQTLYMe`, work session `work-987c32d287e2`.
- Work: bounded read-only review of `issue-63fe8a497c94`
  (`game-dll-build` at `game_build`, elapsed `60.14s` vs a `60.0s` budget,
  wait_id `game-dll-build:2026-12-14T23:25:37.858Z`).

## Summary

No source or config edits, no build or test started, no fix or closure claimed.
The wait was a real 60 s budget trigger during a successful 128.5 s whole-game
DLL build attempt (generation 1260 published), not a stalled builder. The build
itself exceeded its own 60 s note estimate by 68.5 s.

- Waited-on attempt `game-dll-20261214T232538880166Z-663bb8` (request
  `build-request-d29ef1ab3b91`, requested 23:25:25.507Z, auto-approved
  `auto:peers_idle` 23:25:26.191Z, note by Agent Chronos `52ed236648f6`
  expected 60.0 s, generation 1260, source_generation 116, revision
  `db4eb5e8bc8de39eb4a4a2f32c1bc4c876c3f64587481a74e15d39e9c0dbc4c6`)
  started 2026-12-14T23:25:38.880Z and completed 23:27:47.353Z, total
  `128.5s`, success true, DLL `build\game\generation-1260\game-g1260.dll`.
- At the 23:26:38Z trigger the build was in link (compile ended about
  23:26:12Z; postmortem compile 33.608 s, link 37.726 s, publish 6.363 s,
  validation 2.235 s, queue wait max 0.0 s, 2 TUs compiled / 745 skipped).
  Slowest TU `src/rl_lab/rl_lab_runtime_ui.cpp` 31.764 s. Postmortem class
  `over-2x`, overrun +68.5 s against the 60 s note estimate.
- Resource sidecar: 124 samples over 128.493 s; mean host CPU 98.759%, peak
  100.0%, minimum available memory 1,141,723,136 B (~1088.8 MiB); unavailable
  `matched_prebuild_resource_baseline`, `host_commit_charge_and_limit`,
  `client_mode_independent_confirmation`; client mode unverified. Association
  only, not causation; missing samples are unknown, not zero.
- Acceptance: wait_id/stage/reason/elapsed/request id/source_generation and
  evidence present; readiness ready score 10 missing []; exactly one issue for
  this wait_id (coord DB issues query, 1 match); exactly one reviewer wake
  queued (`wake-938f62b4778d`, `wake.queued` 23:26:39.321Z, one request file).
  Build/run identity is partial: `evidence.build_id` is the prior runtime EXE
  artifact id `2026-12-14T02:38:11.339880Z` from
  `logs/2026-12-14/20261214_192338/run.json`, not the in-flight DLL attempt;
  `evidence.generation` is the previous 1259, while the attempt published
  1260; `related_build`/`related_run` are empty. A machine consumer cannot
  join the wait to its attempt from the issue record.
- Dev-loop wait journal event missing: no retained
  `logs/**/dev-loop/events.jsonl` contains this wait_id or issue id.
  `logs/2026-12-14` contains 1 run dir (`20261214_192338`), 0 with a
  `dev-loop/` journal; `.dev/dev-loop-console.log` has no wait-issue error for
  this timestamp. Positive control: `logs/2026-12-15/20261215_034100/dev-loop/events.jsonl`
  records `dev-loop.wait.over_budget` for
  `game-dll-build:2026-12-15T03:44:19.986Z` / `issue-d26c5dd08d8e`, so later
  runs do journal wait events. Proof components: issue record pass, wake
  record pass, dev-loop wait event missing.
- Reviewer wake dispatch: 142 `wake.deferred` from 23:26:40.730Z to
  08:25:41.944Z (84 `batch_build_pending`, 37 `game_dll_building`, 14
  `wake_quota`, 7 `batch_build_active`); 124 `wake.daemon.error` on the request
  `.json.tmp` from 23:31:53.662Z to 08:29:07.673Z (WinError 5/32, Errno 13);
  first codex launch 08:23:07.834Z pid 10644 failed model/MCP checks; retry to
  opencode 08:23:53.980Z; effective opencode launch 08:29:12.294Z pid 35268;
  two `wake.launched` events for one wake. Queue-to-first-launch 32,188.5 s;
  queue-to-effective-launch 32,553.0 s. Exactly-once queue held; one-launch
  and the <=5 min dispatch target failed.
- Open defects recurred and were appended to existing owners (no duplicate
  wait issue created):
  - `issue-6e2d7b91e7d9`: missing `dev-loop.wait.over_budget` and
    `dev-loop.wait.reviewer-wake` rows for this occurrence.
  - `issue-84c584957e65`: late/duplicate reviewer wake, request-file lock
    errors, codex model/MCP failure.
  - `issue-9a4503f6ed68`: stale `build_id`/`generation`, empty
    `related_build`/`related_run`, and the flat 60 s budget firing on an
    ordinary incremental build that exceeded its own note estimate.
- Evidence-gap review: the three `brain_check.build_resource_gaps` keys at
  review time belong to other attempts
  (`...T073921341220Z-a5333d`, `...T064734226571Z-ecaec0`,
  `...T064350555223Z-35b008`) and were already recorded by the prior
  build-wait review; not duplicated. This attempt's resource sidecar has three
  unavailable fields, stated above as unknown rather than zero.
- User context: 1 linked user message (`ctx-609424e12ea5`), the wake prompt
  itself. No separate user requirement was repeated in this activation.

## Decision record

- Problem: over-budget wait `game-dll-build:2026-12-14T23:25:37.858Z`
  produced `issue-63fe8a497c94`; review had to determine whether the wait was
  real and whether the record/wake/journal evidence satisfied acceptance.
- Options considered: (a) implement the wait-identity/journal/dispatch fixes
  in this activation, (b) append a read-only review and occurrence evidence to
  the existing owner issues and leave policy decisions to their owners.
  Option (a) was rejected because the wake task is review-only, each defect
  already has an owning issue, and shared file edits require separate
  claim/ownership and build-approval rules; option (b) was chosen and
  executed.
- Why: the wait was a genuine 60 s trigger during a successful build that
  exceeded its own 60 s note estimate; no new root cause was found beyond the
  already tracked journal, identity, budget-policy, and dispatch defects.
  Falsifiable check: a later wait whose record carries the real in-flight
  attempt id, whose `dev-loop.wait.over_budget` event appears in the active
  journal, and whose reviewer wake launches once promptly would disprove these
  recurrence claims.

## Evidence

- `python devscripts/agent-coord.py --agent build-wait-reviewer issue review
  issue-63fe8a497c94 --verdict confirmed-no-stall-journal-missing`
- Occurrence evidence appended: `issue-6e2d7b91e7d9`,
  `issue-84c584957e65`, `issue-9a4503f6ed68`
- `.dev/build-timings/game-dll-20261214T232538880166Z-663bb8.json`, `.jsonl`,
  `.resource.json`, `.resource.jsonl`
- `.dev/agent-wake/events.jsonl`, `.dev/agent-wake/requests/wake-938f62b4778d.json`
- `.dev/dev-loop-console.log`; `logs/2026-12-14/20261214_192338/run.json`;
  `logs/2026-12-15/20261215_034100/dev-loop/events.jsonl` (positive control)
- `docs/issues/build-friction/20261214-wait-over-budget-game-dll-build-at-game-build-issue-63fe8a497c94.md`

## Changed files and reverse steps

- `docs/issues/build-friction/20261214-wait-over-budget-game-dll-build-at-game-build-issue-63fe8a497c94.md`: appended one review section; reverse by deleting the appended review.
- `docs/issues/bug/20261122-root-dev-loop-drops-runtime-journal-events-wait--issue-6e2d7b91e7d9.md`: appended one occurrence; reverse by deleting the appended entry.
- `docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md`: appended one occurrence; reverse by deleting the appended entry.
- `docs/issues/improvement/20261120-automatic-over-budget-wait-issues-and-proof-firs-issue-9a4503f6ed68.md`: appended one occurrence; reverse by deleting the appended entry.
- `docs/changelog/2026-12-15/20261215_0843-build-wait-review-issue-63fe8a497c94.md`: this changelog; reverse by deleting this file.

## Not proven

Build timing and dispatch evidence are not behavior proof. Fixes for the stale
wait identity, missing wait journal events, flat 60 s budget policy, and
late/duplicate wake dispatch remain recommendations on their owning issues; no
runtime behavior is claimed and no code was edited in this activation.
