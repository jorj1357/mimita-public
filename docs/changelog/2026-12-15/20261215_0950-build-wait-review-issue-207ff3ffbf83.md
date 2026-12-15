# Build-wait review: issue-207ff3ffbf83

## Date

2026-12-15

## Agent

`build-wait-reviewer`

## Session

- Wake: `wake-f0d5243378eb` (queued 2026-12-15T06:20:41.801Z, request recorded
  session `ses_d86edd61bffeFrag03483EoD4a`; work session
  `work-6445d76118c2`; launched 2026-12-15T09:39:23.000Z).
- Work: bounded read-only review of `issue-207ff3ffbf83` (`exe-build` at
  `compiling`, elapsed `60.214s` vs a `60.0s` budget, wait_id
  `exe-build:74:2026-12-15T06:19:37.865Z`). Appended review 1207
  (`confirmed-with-open-defects`).

## Summary

No source or config edits, no build or test started, no fix or closure claimed.
The wait was a real 60 s budget trigger during a healthy, progressing EXE build
attempt `exe-build-20261215T011937-fb9a4616` that succeeded and published
artifact `2026-12-15T06:21:01.501011Z` (source generation 74, build_id
`2026-12-15T06:21:01.501011Z:b850c77642a9a9996aefff1cfbeb49056aa608a254bf196113e63bcab8a2b5d3`)
23.422 s after the trigger, not a stalled builder.

- Wait record: issue created 06:20:38.962Z (trigger `started_utc` 06:19:37.865Z
  + elapsed 60.214 s = 06:20:38.079Z, +0.883 s); `coord.issue.opened`
  06:20:38.986Z; readiness ready=true score=10 missing=[]; reproduction,
  expected_behavior, acceptance, paths, and proof_expectation present.
  wait_id/kind/stage/reason/elapsed/budget/started_utc/generation 74/
  source_generation 74/request_ids [] present; paths
  `devscripts/dev-loop.py`, `devscripts/build_friction.py`,
  `devscripts/agent-wake.py`.
- Dedup: exactly one issue exists for this wait_id (searched `docs/issues`;
  only `issue-207ff3ffbf83`). Sibling wait issues are separate wait_ids. Only
  one wake references this issue: `wake-f0d5243378eb` (request file
  `.dev/agent-wake/requests/wake-f0d5243378eb.json` created 06:20:41.797Z;
  `wake.queued` 06:20:41.801Z, +2.839 s after issue creation).
- Build identity partial: `evidence.build_id` `2026-12-15T03:40:54.990869Z`
  matches the prior published EXE artifact in
  `.dev/builds/2026-12-15T03-40-54.990869Z/build-identity.json`
  (`2026-12-15T03:40:54.990869Z:bce1664e3573545f32a2f6b96f10b797d9c6902062ff38e8ba81b0ab567865a3`)
  and `logs/2026-12-15/20261215_044935/run.json`, not the in-flight attempt.
  The in-flight attempt id is absent from evidence; no run_id applies (build
  wait); `request_ids []` matches artifact identity (`issue-9a4503f6ed68`).
- Wait journal events present (defect did not recur): both
  `dev-loop.wait.reviewer-wake` (06:20:43.637Z, queued true, adapter codex,
  launch_error empty) and `dev-loop.wait.over_budget` (06:20:43.640Z, created
  true) are at `logs/2026-12-15/20261215_044935/dev-loop/events.jsonl` lines
  301-302. Positive contrast to the earlier missing-event occurrences on
  `issue-6e2d7b91e7d9`; journal half of proof_expectation present.
- Reason field readable but counter 0/0: `"compiling 0/0 [CXX]
  src\network\server.cpp"` is structured progress detail from
  `dev-loop._record_build_progress`, not the raw 240-char game-build worker
  tail (raw-truncation producer did not recur). The exe-build 0/0 counter
  variant recurred: `build.py` `progress_current`/`_record_worker_sample` write
  `write_progress("compiling", ...)` without `compiled`/`total`, overwriting
  `build/progress.json`, and dev-loop defaults missing counts to 0
  (`issue-6e08d89b55e3`). Occurrence appended there.
- Waited-on attempt: started 06:19:37.865Z (resource capture 06:19:37.960Z),
  completed 06:21:01.837Z, total 83.8798 s (worker timing: setup 0.019 s,
  build_script 79.897 s, post_build_processing 3.878 s,
  artifact_validation 0.067 s, artifact_publish 0.33 s, source_identity
  publish 3.423 s). Artifact published 06:21:01.501011Z, source_generation 74,
  build_mode debug, revision e208ac17758529ac471c8e1fa29256206b90975d dirty,
  worktree_sha256
  33a450ac8dba222f91a49cd6dbd6d231139fa1b39c98ce3fd20360a4bda278e6,
  source_changed_during_build false, request_ids [].
- Flat 60 s budget policy: trigger 06:20:38.079Z was 23.422 s before publish
  (wait start to publish 83.636 s). Nearby control events: coordination log
  records `build-request-2b7e41c55e0c` (issue-a892256f441c)
  expected_seconds=360 approved `auto:peers_idle` 06:19:27.222Z; dev-loop
  control accepted agent-build 06:19:36.008Z and launch 06:19:37.445Z; EXE
  attempt began 06:19:37.865Z. No build note was attached to this EXE attempt.
  Policy/identity defect tracked on `issue-9a4503f6ed68`; occurrence appended
  there.
- Resource sidecar
  `.dev/build-timings/exe-build-20261215T011937-fb9a4616.resource.json`:
  status captured, 80 samples @1 s over 83.877 s, errors=[], mean host CPU
  98.427%, peak 100.0%, minimum available memory 1,086,754,816 B (~1.01 GiB);
  runtime_alignment unavailable/unverified (reason
  fresh_server_and_client_journal_evidence_not_matched); unavailable fields
  matched_prebuild_resource_baseline, host_commit_charge_and_limit,
  journal_aligned_live_mode_workload_and_frame_tick_metrics. Association only,
  not causation; missing samples are unknown, not zero.
- Reviewer wake dispatch: 48 `wake.deferred` 06:20:43.524Z to 09:32:59.065Z
  (18 batch_build_pending, 8 game_dll_building, 6 batch_build_active,
  16 wake_quota); 167 `wake.daemon.error` events on request `.tmp`/`.json`
  across six daemon PIDs (WinError 5 81, Errno 13 52, WinError 32 34). Three
  overrides (09:32:08.300Z pid 29412 ram:1844mb; 09:32:08.316Z pid 26100
  ram:1843mb; 09:39:22.954Z pid 18392 ram:1532mb). Three codex claims
  09:32:08.312/.326/.334Z and three codex launches
  09:32:08.371/.372/.444Z (pids 31064, 33576, 3596); `wake.retry` to opencode
  09:32:57.176Z pid 5052; final opencode launch 09:39:23.000Z pid 34320; one
  session opened 09:39:24.242Z (`ses_d86edd61bffeFrag03483EoD4a`,
  attempts=1). Queue-to-first-launch 11,486.570 s (~3 h 11 m 26.6 s);
  queue-to-final-launch 11,921.199 s (~3 h 18 m 41.2 s);
  wait-start-to-final-launch 11,985.135 s (~3 h 19 m 45.1 s); first-to-final
  launch 434.629 s. Four `wake.launched` events for one wait_id; queue-once
  held, exactly-one-launch and <=5 min target failed
  (`issue-84c584957e65`). Occurrence appended there.
- `brain_check.build_resource_gaps` listed three gap_keys (a5333d, ecaec0,
  35b008); all already documented on `issue-b9edd402e658` (and
  `issue-136d4553ff92`), checked and not duplicated. Waited EXE sidecar has the
  same unavailable-field pattern; no new gap_key duplicated.
- User context: 1 linked message (`ctx-e7edcc811c31`) is this wake prompt
  itself; no user requirement is being asked to repeat.

## Decision record

- Problem: over-budget wait `exe-build:74:2026-12-15T06:19:37.865Z` produced
  `issue-207ff3ffbf83`; review had to determine whether the wait was real and
  whether record/wake/journal evidence satisfied acceptance.
- Options considered: (a) implement wait-identity, reason, journal, or dispatch
  fixes in this activation, (b) append a read-only review and occurrence
  evidence to existing owner issues and leave policy decisions to their owners.
  Option (a) was rejected because the wake task is review-only, each defect
  already has an owning issue, and shared edits need separate claim/build rules;
  option (b) was chosen and executed.
- Why: the wait was a genuine 60 s trigger during a healthy 83.88 s EXE build
  that published generation 74 23.4 s after the trigger; wait journal events
  now exist; no new root cause was found beyond the already tracked
  identity/budget-policy, reason-counter, and late/multiple-launch dispatch
  defects. Falsifiable check: a later wait whose issue evidence carries the
  real in-flight attempt id and nonzero progress counts, and whose reviewer
  wake launches once promptly, would disprove these recurrence claims.

## Evidence

- `python devscripts/agent-coord.py issue review issue-207ff3ffbf83 --verdict
  confirmed-with-open-defects` (review 1207).
- Occurrence evidence appended to `issue-9a4503f6ed68`,
  `issue-84c584957e65`, `issue-6e08d89b55e3`; non-recurrence evidence appended
  to `issue-6e2d7b91e7d9`.
- `.dev/build-timings/exe-build-20261215T011937-fb9a4616.resource.json`,
  `.resource.jsonl`
- `.dev/builds/2026-12-15T06-21-01.501011Z/build-identity.json` and
  `.dev/builds/2026-12-15T03-40-54.990869Z/build-identity.json`
- `logs/2026-12-15/20261215_044935/dev-loop/events.jsonl` (lines 299-306);
  `logs/2026-12-15/20261215_044935/run.json`
- `.dev/agent-wake/events.jsonl`,
  `.dev/agent-wake/requests/wake-f0d5243378eb.json`
- Coordination log `coord.build.requested` for
  `build-request-2b7e41c55e0c`

## Changed files and reverse steps

- `docs/issues/build-friction/20261215-wait-over-budget-exe-build-at-compiling-issue-207ff3ffbf83.md`: appended one review (1207); reverse by deleting the appended review.
- `docs/issues/improvement/20261120-automatic-over-budget-wait-issues-and-proof-firs-issue-9a4503f6ed68.md`: appended one occurrence; reverse by deleting the appended entry.
- `docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md`: appended one occurrence; reverse by deleting the appended entry.
- `docs/issues/tech-debt/20261122-wait-issue-reason-field-stores-raw-truncated-wor-issue-6e08d89b55e3.md`: appended one occurrence; reverse by deleting the appended entry.
- `docs/issues/bug/20261122-root-dev-loop-drops-runtime-journal-events-wait--issue-6e2d7b91e7d9.md`: appended one non-recurrence evidence review; reverse by deleting the appended entry.
- `docs/changelog/2026-12-15/20261215_0950-build-wait-review-issue-207ff3ffbf83.md`: this changelog; reverse by deleting this file.

## Not proven

Build timing and dispatch evidence are not behavior proof. Fixes for the stale
wait identity, 0/0 wait reason counter, flat 60 s budget policy, and
late/multiple-launch wake dispatch remain recommendations on their owning
issues; no runtime behavior is claimed and no code was edited in this
activation.
