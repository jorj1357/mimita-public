# Build-wait review: issue-066cfe750bc5

## Date

2026-12-15

## Agent

`build-wait-reviewer`

## Session

- Wake: `wake-54ce97735055` (queued 2026-12-14T23:59:33.589Z, first codex
  launch 2026-12-15T08:31:02.601Z, effective opencode launch
  2026-12-15T08:42:11.120Z, attempts=2, defer_seconds=31354), session
  `ses_d872233ccffeKVX6Dp12odYqqt`, work session `work-3c0ef032ca9d`.
- Work: bounded read-only review of `issue-066cfe750bc5`
  (`game-dll-build` at `game_build`, elapsed `60.239s` vs a `60.0s` budget,
  wait_id `game-dll-build:2026-12-14T23:58:32.600Z`).

## Summary

No source or config edits, no build or test started, no fix or closure claimed.
The wait was a real 60 s budget trigger during a successful 74.948 s whole-game
DLL build attempt (generation 1262 published), not a stalled builder. The build
finished 45.052 s under its own 120 s approved note estimate.

- Waited-on attempt `game-dll-20261214T235832834316Z-9cfbd3` (request
  `build-request-9afc14e38c84`, requested 23:58:19.164Z, auto-approved
  `auto:peers_idle` 23:58:19.516Z, note by Agent Atlas `c083558bf50e`
  expected 120.0 s, generation 1262, source_generation 21, revision
  `b3b84e42d7305c242f0529dd380b1d5d59b62163898a858d4e90ea272b5a62ca`)
  started 2026-12-14T23:58:32.841Z and completed 23:59:47.782Z, total
  `74.948s`, worker `68.934s`, success true, DLL
  `build\game\generation-1262\game-g1262.dll`.
- At the 23:59:32.600Z trigger the build was in compile (phase elapsed
  21.874-69.237 s); 3 of 4 compiled TUs had finished
  (`multiplayer-physical-entities.cpp` 8.572 s,
  `vehicle-system.cpp` 24.734 s, identity provider 0.467 s), and
  `rocketsim-backend.cpp` started at about 23:59:28.94Z with queue_wait
  33.317 s, completing 23:59:35.715Z (6.767 s). Link and publish completed
  at elapsed 73.605 s and 74.448 s; build published about 15.2 s after
  trigger. Postmortem class `under`, overrun -45.052 s; compile 47.362 s,
  toolchain_setup 14.549 s, object_cache_scan 1.345 s, link 4.369 s.
- Resource sidecar: 76 samples over 74.943 s, errors=[]; mean host CPU
  63.358%, peak 96.569%, minimum available memory 1,890,111,488 B
  (~1802.6 MiB); unavailable `matched_prebuild_resource_baseline`,
  `host_commit_charge_and_limit`,
  `journal_aligned_live_mode_workload_and_frame_tick_metrics`; runtime
  alignment `unavailable`. Association only, not causation; missing samples
  are unknown, not zero.
- Acceptance: wait_id/stage/reason/elapsed/request id/source_generation and
  evidence present; readiness ready score 10 missing []; exactly one issue for
  this wait_id (coord DB issues query, 1 match); exactly one reviewer wake
  queued (`wake-54ce97735055`, `wake.queued` 23:59:33.589Z, one request file).
  Build/run identity is partial: `evidence.build_id` is the prior runtime EXE
  artifact id `2026-12-14T02:38:11.339880Z` from
  `logs/2026-12-14/20261214_192338/run.json`, not the in-flight DLL attempt;
  `evidence.generation` is the previous 1261, while the attempt published
  1262; `related_build`/`related_run` are empty. A machine consumer cannot
  join the wait to its attempt from the issue record.
- Dev-loop wait journal event missing: no retained
  `logs/**/dev-loop/events.jsonl` contains this wait_id or issue id (115
  event files scanned). `logs/2026-12-14` contains 1 run dir
  (`20261214_192338`) with no `dev-loop/` journal;
  `.dev/dev-loop-console.log` has 678 `unable to record launch evidence`
  lines and lines 701377-701378 show the agent-build request followed by the
  generation 1262 publish. Positive control:
  `logs/2026-12-15/20261215_073410/dev-loop/events.jsonl` records
  `dev-loop.wait.over_budget` for
  `game-dll-build:2026-12-15T07:39:21.059Z` / `issue-6477930842b8`, so later
  runs do journal wait events. Proof components: issue record pass, wake
  record pass, dev-loop wait event missing.
- Reviewer wake dispatch: 138 `wake.deferred` from 23:59:34.524Z to
  08:41:53.294Z (80 `batch_build_pending`, 34 `game_dll_building`, 17
  `wake_quota`, 7 `batch_build_active`); 287 `wake.daemon.error` on the
  request `.json.tmp` from 00:05:32.515Z to 08:42:12.013Z (WinError 5 151,
  WinError 32 70, Errno 13 63, WinError 2 3); first codex launches
  08:31:02.601Z pid 34688 and 08:31:02.661Z pid 31968 after duplicate
  override/claim rows and a `wake.failed` permission error; retry to opencode
  08:31:52.025Z; effective opencode launch 08:42:11.120Z pid 28096; three
  `wake.launched` events for one wake. Queue-to-first-launch 30,689.0 s;
  queue-to-effective-launch 31,357.531 s. Exactly-once queue held;
  one-launch and the <=5 min dispatch target failed.
- Open defects recurred and were appended to existing owners (no duplicate
  wait issue created):
  - `issue-6e2d7b91e7d9`: missing `dev-loop.wait.over_budget` and
    `dev-loop.wait.reviewer-wake` rows for this occurrence.
  - `issue-84c584957e65`: late/duplicate reviewer wake, request-file lock
    errors, and the build-first hold on a pending Mode 3 batch.
  - `issue-6e08d89b55e3`: raw-truncated `reason` field (240-char tail of
    `.dev/build-timings/game-dll-20261214T235832834316Z-9cfbd3.jsonl` line
    900).
  - `issue-9a4503f6ed68`: stale `build_id`/`generation`, empty
    `related_build`/`related_run`, and the flat 60 s budget firing on an
    ordinary incremental build whose approved estimate was 120 s.
- Evidence-gap review: the three `brain_check.build_resource_gaps` keys at
  review time belong to other attempts
  (`...T073921341220Z-a5333d`, `...T064734226571Z-ecaec0`,
  `...T064350555223Z-35b008`) and were already recorded on
  `issue-b9edd402e658`; not duplicated. This attempt's resource sidecar has
  three unavailable fields, stated above as unknown rather than zero.
- User context: 1 linked user message (`ctx-0a5be7d1b23d`), the wake prompt
  itself. No separate user requirement was repeated in this activation.

## Decision record

- Problem: over-budget wait `game-dll-build:2026-12-14T23:58:32.600Z`
  produced `issue-066cfe750bc5`; review had to determine whether the wait was
  real and whether the record/wake/journal evidence satisfied acceptance.
- Options considered: (a) implement the wait-identity/journal/dispatch fixes
  in this activation, (b) append a read-only review and occurrence evidence to
  the existing owner issues and leave policy decisions to their owners.
  Option (a) was rejected because the wake task is review-only, each defect
  already has an owning issue, and shared file edits require separate
  claim/ownership and build-approval rules; option (b) was chosen and
  executed.
- Why: the wait was a genuine 60 s trigger during a successful build that
  finished under its own 120 s approved estimate; no new root cause was found
  beyond the already tracked journal, reason, identity/budget-policy, and
  dispatch defects. Falsifiable check: a later wait whose record carries the
  real in-flight attempt id, whose `dev-loop.wait.over_budget` event appears in
  the active journal, whose `reason` is readable, and whose reviewer wake
  launches once promptly would disprove these recurrence claims.

## Evidence

- `python devscripts/agent-coord.py issue review issue-066cfe750bc5
  --verdict confirmed-with-open-defects`
- Occurrence evidence appended: `issue-84c584957e65`,
  `issue-6e08d89b55e3`, `issue-6e2d7b91e7d9`, `issue-9a4503f6ed68`
- `.dev/build-timings/game-dll-20261214T235832834316Z-9cfbd3.json`, `.jsonl`,
  `.resource.json`, `.resource.jsonl`
- `.dev/agent-wake/events.jsonl`,
  `.dev/agent-wake/requests/wake-54ce97735055.json`
- `.dev/dev-loop-console.log`; `logs/2026-12-14/20261214_192338/run.json`;
  `logs/2026-12-15/20261215_073410/dev-loop/events.jsonl` (positive control)
- `docs/issues/build-friction/20261214-wait-over-budget-game-dll-build-at-game-build-issue-066cfe750bc5.md`

## Changed files and reverse steps

- `docs/issues/build-friction/20261214-wait-over-budget-game-dll-build-at-game-build-issue-066cfe750bc5.md`: appended one review section; reverse by deleting the appended review.
- `docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md`: appended one occurrence; reverse by deleting the appended entry.
- `docs/issues/tech-debt/20261122-wait-issue-reason-field-stores-raw-truncated-wor-issue-6e08d89b55e3.md`: appended one occurrence; reverse by deleting the appended entry.
- `docs/issues/bug/20261122-root-dev-loop-drops-runtime-journal-events-wait--issue-6e2d7b91e7d9.md`: appended one occurrence; reverse by deleting the appended entry.
- `docs/issues/improvement/20261120-automatic-over-budget-wait-issues-and-proof-firs-issue-9a4503f6ed68.md`: appended one occurrence; reverse by deleting the appended entry.
- `docs/changelog/2026-12-15/20261215_0852-build-wait-review-issue-066cfe750bc5.md`: this changelog; reverse by deleting this file.

## Not proven

Build timing and dispatch evidence are not behavior proof. Fixes for the stale
wait identity, raw-truncated reason, missing wait journal events, flat 60 s
budget policy, and late/duplicate wake dispatch remain recommendations on their
owning issues; no runtime behavior is claimed and no code was edited in this
activation.
