# Build-wait review: issue-44844d71bd9a

## Date

2026-12-15

## Agent

`build-wait-reviewer`

## Session

- Wake: `wake-a3015f3336e7` (queued 2026-12-14T23:52:07.133Z, launched
  opencode 2026-12-15T08:31:02.823Z, attempts=2, defer_seconds=31088),
  session `ses_d872c65fcffeDeiDH5kB0qgP78`, work session `work-987c32d287e2`.
- Work: bounded read-only review of `issue-44844d71bd9a`
  (`game-dll-build` at `game_build`, elapsed `60.329s` vs a `60.0s` budget,
  wait_id `game-dll-build:2026-12-14T23:51:05.951Z`).

## Summary

No source or config edits, no build or test started, no fix or closure claimed.
The wait was a real 60 s budget trigger during a successful 202.426 s
whole-game DLL build attempt (generation 1261 published), not a stalled
builder. The build itself exceeded its approved 120 s note estimate by
82.426 s.

- Waited-on attempt `game-dll-20261214T235106232529Z-058a78` (request
  `build-request-a580fcca14a7`, agent Atlas note `41031fe3e5a4` expected
  120.0 s plus Newton note `672950474494` expected 40.0 s, generation 1261,
  source_generation 19, revision
  `43f17c37bdf0d9d045da2855e811e69ff8a2223e9a395b0960bf2194a1c051de`)
  started 2026-12-14T23:51:06.232Z and completed 23:54:28.658Z, total
  `202.426s`, worker `194.315s`, success true, DLL
  `build\game\generation-1261\game-g1261.dll`, published 23:54:28.771Z.
- At the 23:52:06.280Z trigger the build was in compile
  (23:51:38.468Z-23:54:18.792Z; postmortem compile 150.4 s, worker compile
  160.324 s, 10 TUs compiled, 737 skipped, jobs=1). Two TUs completed before
  trigger (module-identity-provider 23:51:39.881Z, multiplayer-physical-entities
  23:51:59.509Z); next TU server-packet-chat completed 23:52:22.528Z, then
  eight more TUs through 23:54:08.884Z; link 23:54:18.792Z-23:54:27.219Z,
  publish to 23:54:28.156Z. Slowest TUs: vehicle-system.cpp 39.283 s,
  server-packet-chat.cpp 23.0 s, multiplayer-physical-entities.cpp 19.382 s;
  max per-TU queue wait 133.065 s. Postmortem budget class `over`,
  overrun +82.426 s.
- Resource sidecar: 201 samples at 1 s over 202.422 s; mean host CPU 81.573%,
  peak 100.0%, minimum available memory 824,512,512 B (~786.3 MiB);
  unavailable `matched_prebuild_resource_baseline`,
  `host_commit_charge_and_limit`, `client_mode_independent_confirmation`;
  runtime alignment `mode_unverified` (client_pid 2868, server_pid 18340).
  Association only, not causation; missing fields are unknown, not zero.
- Acceptance: wait_id/stage/reason/elapsed/request id/source_generation and
  evidence present; readiness ready score 10 missing []; exactly one issue for
  this wait_id (coord DB issues query, 1 match); issue created 23:52:06.434Z
  (coord.issue.opened seq 59682), 0.154 s after trigger; exactly one reviewer
  wake queued (`wake-a3015f3336e7`, wake.queued 23:52:07.133Z, one request
  file). Open defects recurred and were appended to existing owners (no
  duplicate wait issue created):
  - `issue-6e08d89b55e3`: `evidence.reason` is a 240-char mid-JSON tail
    (`"tree CCP"...`) byte-equal to `line.rstrip()[-240:]` of
    `.dev/build-timings/game-dll-20261214T235106232529Z-058a78.jsonl` line 900
    (`translation_unit.completed`, sequence 739,
    `src/network/multiplayer-physical-entities.cpp`, elapsed_ms 53270.319,
    status compiled).
  - `issue-9a4503f6ed68`: `evidence.build_id` is the runtime EXE artifact id
    `2026-12-14T02:38:11.339880Z` (matches
    `logs/2026-12-14/20261214_192338/run.json`), not the DLL attempt id;
    `evidence.generation` is null while the actual in-flight attempt is
    generation 1261; no structured `build_attempt_id` and no `run_id`. Flat
    60 s budget fired on an attempt that exceeded its approved 120 s estimate
    by 82.426 s.
  - `issue-6e2d7b91e7d9`: no `dev-loop.wait.over_budget` or
    `dev-loop.wait.reviewer-wake` event for this wait_id or issue id in
    retained journals (scanned 113 `events*.jsonl` under `logs/`: 0 hits;
    `logs/2026-12-14` has only run dir `20261214_192338` with `run.json` and
    `server-01/`, no `dev-loop/`; `.dev/dev-loop-console.log` has 678
    unable-to-record lines and lines 701374-701375 show the build request then
    published generation 1261).
  - `issue-84c584957e65`: wake queued 23:52:07.133Z, 131 `wake.deferred`
    until 08:25:41.956Z, 138 `wake.daemon.error` on the request temp file
    from 6 daemon PIDs (WinError 5: 79, Errno 13: 38, WinError 32: 20,
    WinError 2: 1); first override 08:30:16.907Z launched codex pid 34528
    (model_not_found for gpt-6-luna), retries and second override 08:31:02.742Z
    launched opencode pid 24176, session opened 08:31:11.240Z. Queue-to-final-
    launch 31,135.690 s (~8 h 38 m 55.7 s); two `wake.launched` events for one
    wait_id (queue-once held, launch-once failed).
- Evidence-gap review: the three `brain_check.build_resource_gaps` keys
  (`build-resource-sampling:game-dll-20261215T073921341220Z-a5333d`,
  `...T064734226571Z-ecaec0`, `...T064350555223Z-35b008`) were already
  recorded at 08:02Z in `issue-b9edd402e658` review 1144 (verified present in
  `issue_reviews`); not duplicated. Sibling wait issues
  `issue-a7721ca1a394`, `issue-3015611ee20d`, `issue-7a7a03997f2d`,
  `issue-a0d6e25437c1`, `issue-63fe8a497c94` are separate wait occurrences.

## Decision record

- Problem: over-budget wait `game-dll-build:2026-12-14T23:51:05.951Z`
  produced `issue-44844d71bd9a`; review had to determine whether the wait was
  real and whether the record/wake/journal evidence satisfied acceptance.
- Options considered: (a) implement the wait-identity/reason/journal/dispatch
  fixes in this activation, (b) append a read-only review and occurrence
  evidence to the existing owner issues and treat the resource gap keys as
  already recorded.
  Option (a) was rejected because the wake task is review-only, the defects
  already have owning issues, and shared file edits require separate
  claim/ownership and build rules; option (b) was chosen and executed.
- Why: the wait was a genuine compile-phase overrun on a build that succeeded
  but exceeded its approved 120 s note estimate; no new root cause was found
  beyond the already tracked defects. Falsifiable check: a later build whose
  wait record carries the real attempt id and a readable reason, whose
  `dev-loop.wait.over_budget` event appears in the active journal, and whose
  reviewer wake launches once promptly, would disprove these recurrence
  claims.

## Evidence

- `python devscripts/agent-coord.py --agent build-wait-reviewer issue review
  issue-44844d71bd9a --verdict confirmed-with-open-defects`
- Occurrence reviews appended: `issue-84c584957e65`, `issue-6e08d89b55e3`,
  `issue-6e2d7b91e7d9`, `issue-9a4503f6ed68`
- `.dev/build-timings/game-dll-20261214T235106232529Z-058a78.json`, `.jsonl`,
  `.resource.jsonl`
- `.dev/agent-wake/events.jsonl`, `.dev/agent-wake/requests/wake-a3015f3336e7.json`
- `.dev/dev-loop-console.log` lines 701374-701375; `logs/2026-12-14/20261214_192338/run.json`
- `docs/issues/build-friction/20261214-wait-over-budget-game-dll-build-at-game-build-issue-44844d71bd9a.md`

## Changed files and reverse steps

- `docs/issues/build-friction/20261214-wait-over-budget-game-dll-build-at-game-build-issue-44844d71bd9a.md`: appended one review section; reverse by deleting the appended review.
- `docs/issues/tech-debt/20261122-wait-issue-reason-field-stores-raw-truncated-wor-issue-6e08d89b55e3.md`: appended one occurrence; reverse by deleting the appended entry.
- `docs/issues/bug/20261122-root-dev-loop-drops-runtime-journal-events-wait--issue-6e2d7b91e7d9.md`: appended one occurrence; reverse by deleting the appended entry.
- `docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md`: appended one occurrence; reverse by deleting the appended entry.
- `docs/issues/improvement/20261120-automatic-over-budget-wait-issues-and-proof-firs-issue-9a4503f6ed68.md`: appended one occurrence; reverse by deleting the appended entry.
- `docs/changelog/2026-12-15/20261215_0841-build-wait-review-issue-44844d71bd9a.md`: this changelog; reverse by deleting this file.

## Not proven

Build timing and dispatch evidence are not behavior proof. Fixes for the
truncated reason, stale identity/flat budget policy, missing wait journal
events, and late/duplicate wake dispatch remain recommendations on their owning
issues; no runtime behavior is claimed and no code was edited in this
activation.
