# Build-wait review: issue-7dea71487ef6

## Date

2026-12-20 (local; 2026-12-20 UTC)

## Agent

`build-wait-reviewer`

## Session

- Wake: `wake-18017c0b710d` (request created 2026-12-16T03:42:26.786Z;
  queued 03:42:26.796Z; attempts=2; defer_seconds=363677; first launched codex
  2026-12-19T21:18:23.593Z pid 5784; retried to opencode 21:19:11.922Z;
  final launched opencode 2026-12-20T08:43:49.513Z pid 34700; session
  `ses_d6d60dff8ffe8f75aZmobtqO0t`; session opened 08:44:03.754Z;
  coordination session `session-ef94c4855582`).
- Work: bounded read-only review of `issue-7dea71487ef6` (`game-dll-build` at
  `game_build`, elapsed `60.105s` vs a `60.0s` budget, wait_id
  `game-dll-build:2026-12-16T03:41:23.249Z`). Appended review 1296.

## Summary

No source or config edits, no build or test started, no fix or closure claimed.
The wait was a real 60 s budget trigger during progressing whole-game DLL
attempt `game-dll-20261216T034125296849Z-81ef36` (request
`build-request-0a08c12fd963`, kind integration, issue `issue-e861af9f7a13`,
agent `vehicle-ai-impl`, expected_seconds 300, why "Task 2 roster commands and
adapter verification with current tree queue-reader diagnostics"). Coord
lifecycle: requested 2026-12-16T03:39:14.241Z, approved 03:39:15.026Z
(`auto:peers_idle`), queued 03:41:19.074Z (`dev_loop_queue`) then 03:41:19.236Z
(`resource_pressure`), building 03:41:23.665Z, published generation 1315
03:51:26.970Z (coord.build.finished 03:51:26.972Z; issue attempt 1267 result
pass). Console line 1613857 published `build\game\generation-1315\game-g1315.dll`.
Wait-start-to-publish 603.721s; trigger-to-publish 543.616s;
request-created-to-finished 732.731s vs expected_seconds=300.

- Wait record: issue created 2026-12-16T03:42:24.110Z (`coord.issue.opened`
  03:42:24.132Z seq 63058); trigger ~03:42:23.354Z; issue 0.756s after trigger;
  wake queued 03:42:26.796Z (3.442s after trigger, 2.686s after issue).
  Readiness ready=true score=10 missing=[]; fields present: wait_id, kind,
  stage, reason ("building whole-game revision 28ec862eb57d"), elapsed_seconds,
  budget_seconds, started_utc, build_id, generation (null), source_generation 4,
  request_ids `[build-request-0a08c12fd963]`, paths
  `[devscripts/dev-loop.py, devscripts/build_friction.py, devscripts/agent-wake.py]`.
  brain.db query for this wait_id returned only `issue-7dea71487ef6`; 0 reviews
  before this activation. Reason is readable, so raw-truncated reason issue
  `issue-6e08d89b55e3` was not reproduced.
- Build identity: `evidence.build_id` `2026-12-15T15:49:16.422206Z` is the
  runtime EXE artifact id (console lines 1613720/1613734/1613849 RUNTIME BUILD
  match; `.dev/builds/2026-12-15T15-49-16.422206Z`), not the in-flight DLL
  attempt. `evidence.generation` is null (gen 1314 was previously published
  03:32:05, console line 1613685). In-flight attempt
  `game-dll-20261216T034125296849Z-81ef36`, target/published generation 1315 and
  source_generation 4 appear only in
  `.dev/post-build-verification/game-dll-20261216T034125296849Z-81ef36.json`,
  console lines 1613857/1613864, coord build rows at 03:51:26.970/.972Z and
  issue `issue-aa030847fd26`, not in structured wait fields (`related_build` /
  `related_run` empty; no run id applies to a build wait). Cause per code:
  `devscripts/dev-loop.py` `check_wait_budget` sets
  `build_id=self.latest_build`, `generation=self.game_build_generation`,
  `source_generation=self.game_build_source_generation`. Occurrence appended to
  `issue-9a4503f6ed68` (review 1297).
- Flat 60 s budget: fired at 60.105s while request `expected_seconds=300`
  (60s = 20% of expected, 12% of actual 603.721s). Build published successfully
  (not a hang). Compile/link breakdown and build summary unavailable:
  `.dev/build-timings/` has no 81ef36 summary/resource sidecar (earliest
  retained game-dll is `game-dll-20261216T190300768350Z-46bacd`); unknown, not
  zero. Same occurrence has readable reason so `issue-6e08d89b55e3` not
  reproduced.
- Post-build verification: `.dev/post-build-verification/game-dll-20261216T034125296849Z-81ef36.json`
  completed 2026-12-16T03:51:37.902Z, generation 1315, passed=false, duration
  10.604s, mode `normal_launch`, failure_stage `client_reconciliation`,
  failure_detail `MiMITA process(es) still alive after cleanup: [3696]`,
  client_pid 0/server_pid 29340 (missing client journal/window). Existing
  `issue-aa030847fd26` already lists this attempt among `build_attempts`; no
  duplicate issue created.
- Wake dispatch: one request `.dev/agent-wake/requests/wake-18017c0b710d.json`
  (created 03:42:26.786Z; attempts=2; defer_seconds=363677; claimed
  2026-12-20T08:43:48.461Z; launched 08:43:49.431Z; child_pid 34700;
  follower_pid 25452; session `ses_d6d60dff8ffe8f75aZmobtqO0t`); one
  `wake.queued` 03:42:26.796Z. 815 `wake.deferred` rows 03:44:11.370Z to
  2026-12-20T08:39:55.459Z: 594 `build_in_progress:batch_build_pending`, 194
  `build_in_progress:game_dll_building`, 20 `wake_quota`, 5
  `build_in_progress:batch_build_active`, 2
  `build_in_progress:game_dll_progress_active`; three `wake.deferred.override`
  rows (2026-12-19T21:18:23.521Z ram:983mb, 2026-12-20T00:18:41.853Z
  ram:2665mb, 2026-12-20T08:43:48.297Z ram:2500mb). 2227 `wake.daemon.error`
  rows 2026-12-17T20:33:02.960Z to 2026-12-20T08:43:31.157Z on
  `wake-18017c0b710d.json.tmp/.json`: 900 Errno 13 Permission denied, 869
  WinError 32 in use, 396 WinError 5 access denied, 62 WinError 2 not found.
  First dispatch `wake.claimed(codex)` 2026-12-19T21:18:23.536Z ->
  `wake.launched(codex)` 21:18:23.593Z pid 5784; two `wake.retry(opencode)`
  rows 21:19:11.922Z/21:19:11.927Z; second override `wake.adapter(opencode)`
  2026-12-20T00:18:41.869Z had no following claim/launch row recorded. Final
  dispatch `wake.adapter(opencode)` 08:43:48.441Z -> claimed 08:43:48.493Z ->
  launched 08:43:49.513Z pid 34700 -> session 08:43:57.407Z -> session.opened
  08:44:03.754Z. Queue-to-first-launch 322556.797s (~3d 17h 35m 56.8s);
  queue-to-final-launch 363682.717s (~4d 5h 1m 22.7s); wait-start-to-final
  363746.264s (~4d 5h 2m 26.3s); first-to-final 41125.920s (~11h 25m 25.9s).
  Queue-once held; launch-once and <=5 min dispatch failed (two `wake.launched`
  events for one queued wake). Occurrences appended to `issue-84c584957e65`
  (review 1298) and `issue-07fe45ff3966` (review 1299).
- Journal/proof gap: no `dev-loop.wait.over_budget` or
  `dev-loop.wait.reviewer-wake` row retained for this wait_id; `logs/2026-12-16`
  absent (retained `logs/12-16-2026` holds only `Server_log_201631.txt`; other
  retained dates 2026-12-18/19/20). Retained `logs/**/events.jsonl` scan finds
  no hits for issue/wait/attempt/request ids. `.dev/build-timings/` has no
  81ef36 summary or resource sidecar; build timing and resource sample are
  unknown, never zero. Pruning/retention is inference, not an observed dropped
  write.
- Evidence-gap check: `brain_check.build_resource_gaps` listed three 2026-12-20
  gap_keys unrelated to this 2026-12-16 wait:
  `build-resource-sampling:game-dll-20261220T083250054052Z-ba2288` (captured,
  376 samples, 421.484s, mean/peak CPU 91.247%/98.5%, min available memory
  1,208,180,736 B ~1.13 GiB),
  `:game-dll-20261220T072834156317Z-66e7ea` (captured, 3106 samples, 3604.453s,
  mean/peak 93.533%/99.5%, min available 492,691,456 B ~0.46 GiB),
  `:game-dll-20261220T072215155734Z-635107` (captured, 24 samples, 26.734s,
  mean/peak 94.43%/98.5%, min available 2,038,808,576 B ~1.90 GiB). All three
  absent from brain.db at check time; appended once each to
  `issue-b9edd402e658` (reviews 1300-1302) with issue-linked message
  `msg-b970a3e389b5` (`all`, kind evidence-gap). Concurrent wake reviewer
  activation `wake-967e4863cf91` (issue-cd1f5aba6ed4) appended the same three
  gap_keys at 08:58:28-29Z (reviews 1293-1295, message `msg-3e89160d395b`)
  between our brain.db check and our append; duplicate append occurred due to
  concurrent activations and is noted, not hidden. Missing fields unknown, not
  zero; no host-pressure cause inferred.

## Decision record

- Problem: over-budget wait `game-dll-build:2026-12-16T03:41:23.249Z` produced
  `issue-7dea71487ef6`; review had to determine whether the wait was real and
  whether record/wake/journal evidence satisfied acceptance.
- Options considered: (a) implement identity, budget, dispatch, post-build
  verification, or retention fixes in this activation; (b) append a read-only
  review plus occurrence/evidence entries to the existing owner issues. Option
  (a) was rejected because the wake task is review-only, each defect already has
  an owning issue, and shared edits require separate claim/build/lease rules;
  option (b) was chosen and executed. No shared policy was changed.
- Why this option: the wait was a genuine 60 s trigger during a progressing
  whole-game DLL attempt that published generation 1315; the per-wait issue and
  single queued wake exist (queue-once held), while the stale-identity,
  flat-budget, late/two-launch wake dispatch, daemon queue-file races, and
  post-build verification failure classes are already owned. Pruned journal,
  build summary, and resource sample remain unknowns, not inferred.
  Falsifiable check: a later wait whose evidence carries the in-flight attempt
  id and target generation, whose budget matches request `expected_seconds` and
  build duration, whose reviewer wake launches once within <=5 min without
  daemon `.tmp` errors, whose post-build verification passes, and whose
  dev-loop wait journal/resource sidecar survives would disprove these findings.

## Evidence

- `issue review issue-7dea71487ef6 --verdict "confirmed-with-open-defects;
  true-positive-budget-trigger; build-published-generation-1315;
  postbuild-verify-false-fail-on-stale-pid; reason-readable; identity-stale;
  budget-flat-60-vs-expected-300-and-total-604; wake-queued-once-two-launch-late-4d5h;
  dev-loop-wait-journal-pruned-unknown; resource-sample-unavailable;
  gap-keys-appended-on-b9edd402e658"` (review 1296).
- `issue review issue-9a4503f6ed68 --verdict occurrences-appended; ...` (review
  1297); `issue review issue-84c584957e65 --verdict occurrences-appended; ...`
  (review 1298); `issue review issue-07fe45ff3966 --verdict occurrences-appended;
  ...` (review 1299).
- `issue review issue-b9edd402e658 --verdict evidence-gap` (reviews 1300,
  1301, 1302); issue-linked message `msg-b970a3e389b5`.
- `.dev/agent-coord/events.jsonl` request `build-request-0a08c12fd963` and
  issue `issue-7dea71487ef6` lifecycle; `.dev/dev-loop-console.log` lines
  1613837-1613864 (published generation 1315, RUNTIME BUILD lines 1613720 etc);
  `.dev/post-build-verification/game-dll-20261216T034125296849Z-81ef36.json`;
  `.dev/agent-wake/events.jsonl`; `.dev/agent-wake/requests/wake-18017c0b710d.json`;
  `.dev/build-timings/game-dll-20261220T083250054052Z-ba2288.*`,
  `game-dll-20261220T072834156317Z-66e7ea.*`,
  `game-dll-20261220T072215155734Z-635107.*`.

## Changed files and reverse steps

- `docs/issues/build-friction/20261216-wait-over-budget-game-dll-build-at-game-build-issue-7dea71487ef6.md`:
  appended review 1296; reverse by deleting the appended entry.
- `docs/issues/improvement/20261120-automatic-over-budget-wait-issues-and-proof-firs-issue-9a4503f6ed68.md`:
  appended review 1297; reverse by deleting the appended entry.
- `docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md`:
  appended review 1298; reverse by deleting the appended entry.
- `docs/issues/build-friction/20261217-fix-agent-wake-queue-file-races-duplicate-daemon-issue-07fe45ff3966.md`:
  appended review 1299; reverse by deleting the appended entry.
- `docs/issues/capability/20261124-automatically-show-host-resource-use-and-reasons-issue-b9edd402e658.md`:
  appended reviews 1300-1302 and issue-linked message; reverse by deleting the
  appended entries.
- `docs/changelog/2026-12-20/20261220_0900-build-wait-review-issue-7dea71487ef6.md`:
  this changelog; reverse by deleting this file.

## Not proven

Build timing, wake, and queue evidence are not behavior proof. Fixes for stale
wait identity, flat 60 s budget, late/two-launch wake dispatch with codex model
failure, duplicate-daemon queue-file races, post-build verification failure, and
pruned wait journal/build summary/resource evidence remain recommendations on
their owning issues; no source or runtime behavior was changed or proven in
this activation. Unknowns: whether dev-loop wait journal rows were written
before pruning; the 81ef36 build timing summary and resource sample; exact
adapter outcome for the 2026-12-20T00:18:41.869Z opencode adapter selection;
exact launch-journal rows for the failed post-build verification. Coordination
note: the three gap_key reviews on `issue-b9edd402e658` were appended
concurrently with `wake-967e4863cf91` (issue-cd1f5aba6ed4), which appended the
same three gap_keys 72 seconds earlier; both sets remain in the append-only
review log.
