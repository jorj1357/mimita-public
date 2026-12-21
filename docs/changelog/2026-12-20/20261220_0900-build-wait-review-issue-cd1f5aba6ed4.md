# Build-wait review: issue-cd1f5aba6ed4

## Date

2026-12-20 (local; 2026-12-20 UTC)

## Agent

`build-wait-reviewer`

## Session

- Wake: `wake-967e4863cf91` (request created 2026-12-16T04:01:49.767Z;
  queued 04:01:49.772Z; attempts=2; defer_seconds=362514; first launched codex
  2026-12-19T21:18:23.657Z pid 5752; retried to opencode 21:19:13.629Z; final
  launched opencode 2026-12-20T08:43:50.552Z pid 22908; session
  `ses_d6d60dfdfffe6phjZ3fHkH8Q4A`; session opened 08:44:04.365Z;
  coordination session `session-96c8d67ca24a`; work session
  `work-9a91dbbe5053`).
- Work: bounded read-only review of `issue-cd1f5aba6ed4` (`game-dll-build` at
  `game_build`, elapsed `60.487s` vs a `60.0s` budget, wait_id
  `game-dll-build:2026-12-16T04:00:47.454Z`). Appended review 1288.

## Summary

No source or config edits, no build or test started, no fix or closure claimed.
The wait was a real 60 s budget trigger during progressing whole-game DLL attempt
`game-dll-20261216T040047920310Z-4df7ca` (request
`build-request-78a6916f33e2`, kind integration, issue `issue-7fa82d2dcce5`,
session `opencode-creative-platform-agent1`, expected_seconds 300, why "Final
creative proofs combined build: C03 luau_eval creative.* prefix fix
(7c33a45659c4), C05 async off-main verify/inspect (33336e2853e3), C05 checkpoint
sidecar/load + prepare-mutations copy (64edf02bca32/b78a)"). Coord lifecycle:
requested 04:00:37.441Z, approved 04:00:37.921Z (`auto:peers_idle`), queued
04:00:47.450Z, building 04:00:47.550Z, published generation 1316
04:04:41.879Z (finished 04:04:41.881Z). Console lines 1622636/1622641 published
`build\game\generation-1316\game-g1316.dll`. Wait-start-to-publish 234.425 s;
attempt-start-to-publish 233.959 s; trigger-to-publish 173.938 s;
request-created-to-finished 244.440 s vs expected_seconds=300. Trigger fired
60.487 s into an actively progressing whole-game build (`jobs=1 policy=auto
cpu=100.0 ram_mb=1917.5`, console line 1622627 `[GAME BUILD] slow 61.33s
src/luau/luau-runtime.cpp`), not a hang.

- Wait record: issue created 2026-12-16T04:01:48.230Z (`coord.issue.opened`
  04:01:48.231Z); trigger ~04:01:47.941Z; issue 0.289 s after trigger; wake
  queued 04:01:49.772Z. Readiness ready=true score=10 missing=[]. brain.db
  query for this wait_id returned only `issue-cd1f5aba6ed4`; 0 reviews before
  this activation. Reason matches console line 1620404 exactly (`[GAME BUILD]
  revision=b4efa5e7c7f685b59c6da70f1c755c48c11ec8501fc8eb33869344279a4c0d05
  sources=772 jobs=1 priority=below_normal cache=build\game\objects\efd78c1734aaf4da
  seeded=0 policy=auto cpu=100.0 ram_mb=1917.5`); readable, so raw-truncated
  reason issue-6e08d89b55e3 was not reproduced.
- Build identity: `evidence.build_id` `2026-12-15T15:49:16.422206Z` is the
  runtime EXE artifact id (`.dev/builds/2026-12-15T15-49-16.422206Z/build-identity.json`
  artifact_id, source_generation 39; console RUNTIME BUILD match=False at build
  time), not the in-flight DLL attempt. `evidence.generation` 1315 is the
  previously published game DLL; in-flight attempt 4df7ca, target generation
  1316 and source_generation 17 appear only in console progress rows (line
  1622575 carries build_attempt_id, source_generation 17, generation 1316,
  revision b4efa5e7...), not in structured wait fields (no build_attempt_id;
  related_build/related_run empty; no run_id applies to a build wait).
  Cause per code: `devscripts/dev-loop.py` `check_wait_budget` sets
  `build_id=self.latest_build`, `generation=self.game_build_generation`,
  `source_generation=self.game_build_source_generation`. Occurrence appended to
  `issue-9a4503f6ed68` (review 1291).
- Flat 60 s budget: fired at 60.487 s while request `expected_seconds=300`;
  builder was progressing at trigger (jobs=1, policy=auto
  host-saturated-aggressive-jobs, cpu=100.0, ram_mb=1917.5; repeated progress
  rows). True over-budget trigger, not a hang; flat threshold shorter than the
  request's own expected_seconds and normal whole-game build duration.
- Post-build verification: `.dev/post-build-verification/game-dll-20261216T040047920310Z-4df7ca.json`
  passed=false completed 2026-12-16T04:04:53.593Z, mode normal_launch,
  launch_id 2026-12-16T04:04:49.195Z, failure_stage client_reconciliation,
  failure_detail `MiMITA process(es) still alive after cleanup: [3696, 768]`,
  verifier returncode 1, server_pid 29340, client_pid 0, client_journal
  missing, generation 1316 vs server_generation 0. Same cleanup-still-alive
  class as `issue-651bb3982693` mode B (occurrence appended, review 1292).
  Launch journal `logs/2026-12-16/20261216_040449/` is absent/pruned;
  `logs/12-16-2026` retains only `Server_log_201631.txt`.
- Wake dispatch: one request `.dev/agent-wake/requests/wake-967e4863cf91.json`;
  one `wake.queued` 2026-12-16T04:01:49.772Z. 775 `wake.deferred` rows
  2026-12-16T04:02:03.501Z to 2026-12-20T08:39:55.469Z (570
  `build_in_progress:batch_build_pending`, 182
  `build_in_progress:game_dll_building`, 16 `wake_quota`, 5
  `build_in_progress:batch_build_active`, 2
  `build_in_progress:game_dll_progress_active`); two
  `wake.deferred.override` rows (2026-12-19T21:18:23.597Z ram:983mb and
  2026-12-20T08:43:49.943Z ram:2500mb). 619 `wake.daemon.error` rows
  2026-12-17T01:23:23.997Z to 2026-12-20T08:42:26.167Z on
  `wake-967e4863cf91.json.tmp/.json` (269 WinError 5, 222 Errno 13, 113
  WinError 32, 15 WinError 2) across daemon PIDs 8484:1, 27708:23, 28288:12,
  12440:119, 2424:140, 20292:6, 28604:96, 7620:68, 31896:78, 29820:76. First
  launch `wake.launched(codex)` 2026-12-19T21:18:23.657Z pid 5752; wake log
  records codex_models_manager cache `unknown variant max` at 21:18:26.629Z
  and model gpt-6-luna HTTP 400 `model_not_found` / `turn.failed`; one
  `wake.retry(opencode)` 21:19:13.629Z. Final dispatch `wake.adapter(opencode)`
  2026-12-20T08:43:50.180Z -> claimed 08:43:50.280Z -> launched 08:43:50.552Z
  pid 22908 -> session opened 08:44:04.365Z. Queue-to-first-launch
  321393.885 s (~89 h 16 m 33.9 s); queue-to-final-launch 362520.780 s (~100 h
  42 m 0.8 s); wait-start-to-final-launch 362583.098 s (~100 h 43 m 3.1 s);
  first-to-final 41126.895 s (~11 h 25 m 26.9 s). Queue-once held; launch-once
  and <=5 min dispatch failed (two wake.launched events, two adapters for one
  wait_id). Occurrences appended to `issue-84c584957e65` (review 1289) and
  `issue-07fe45ff3966` (review 1290).
- Journal/proof gap: no `dev-loop.wait.over_budget` or
  `dev-loop.wait.reviewer-wake` row retained for this wait_id; `logs/2026-12-16`
  absent (retained `logs/12-16-2026` holds only `Server_log_201631.txt`);
  retained `.dev/**/*.jsonl` scan finds only the wake request (and unrelated
  stale `.dev/c08-board.json`). `.dev/build-timings/` has no 4df7ca summary or
  resource sidecar (only `game-dll-20261216T190300768350Z-46bacd.*` retained
  for that date). Build summary timing and resource sample are unknown, never
  zero; pruning/retention is inference, not an observed dropped write.
- Evidence-gap check: `brain_check.build_resource_gaps` listed three new
  gap_keys unrelated to this 2026-12-16 wait:
  `build-resource-sampling:game-dll-20261220T083250054052Z-ba2288`
  (success=false failed_phase=compile, gen 1410, total 421.5 s, 376 samples,
  mean/peak CPU 91.247%/98.5%, min available memory 1,208,180,736 B ~1.13 GiB),
  `:game-dll-20261220T072834156317Z-66e7ea` (success=false
  failed_phase=attempt_timeout, total 3604.469 s, 3106 samples, mean/peak
  93.533%/99.5%, min available 492,691,456 B ~0.46 GiB), and
  `:game-dll-20261220T072215155734Z-635107` (success=false error "codegen
  check failed: packet_registry_codegen.py", total 26.766 s, 24 samples,
  mean/peak 94.43%/98.5%, min available 2,038,808,576 B ~1.90 GiB). All three
  absent from brain.db/docs before this activation; appended once each as
  evidence-gap reviews on `issue-b9edd402e658` (reviews 1293-1295) with one
  issue-linked message `msg-3e89160d395b` (`all`, kind evidence-gap). Missing
  fields unknown, not zero; no host-pressure cause inferred.

## Decision record

- Problem: over-budget wait `game-dll-build:2026-12-16T04:00:47.454Z` produced
  `issue-cd1f5aba6ed4`; review had to determine whether the wait was real and
  whether record/wake/journal evidence satisfied acceptance.
- Options considered: (a) implement identity, budget, dispatch, post-build
  verification, or retention fixes in this activation; (b) append a read-only
  review plus occurrence/evidence entries to the existing owner issues. Option
  (a) was rejected because the wake task is review-only, each defect already
  has an owning issue, and shared edits require separate claim/build/lease
  rules; option (b) was chosen and executed.
- Why this option: the wait was a genuine 60 s trigger during a progressing
  whole-game DLL attempt that published generation 1316; the per-wait issue
  and single queued wake exist (queue-once held), while the stale-identity,
  flat-budget, late/two-launch wake dispatch, daemon queue-file races, and
  post-build cleanup failure classes are already owned. Pruned journal, build
  summary, and resource sample remain unknowns, not inferred. Falsifiable
  check: a later wait whose evidence carries the in-flight attempt id and
  target generation, whose budget matches request `expected_seconds` and build
  duration, whose reviewer wake launches once within <=5 min without daemon
  `.tmp` errors, whose post-build verification passes, and whose dev-loop wait
  journal/resource sidecar survives would disprove these findings.
- Durable design decisions belong in the owning specs/issues; this review added
  only append-only evidence entries and did not change shared policy.

## Evidence

- `issue review issue-cd1f5aba6ed4 --verdict "confirmed-with-open-defects;
  true-positive-budget-trigger; build-published-generation-1316;
  postbuild-verify-failed-client-reconciliation; reason-readable;
  identity-stale; budget-flat-60-vs-expected-300;
  wake-queued-once-two-launch-late-100h43m; dev-loop-wait-journal-missing;
  resource-samples-unavailable; gap-keys-appended"` (review 1288).
- `issue review issue-84c584957e65 --verdict occurrences-appended` (review
  1289); `issue review issue-07fe45ff3966 --verdict occurrences-appended`
  (review 1290); `issue review issue-9a4503f6ed68 --verdict
  occurrences-appended` (review 1291); `issue review issue-651bb3982693
  --verdict occurrences-appended` (review 1292).
- `issue review issue-b9edd402e658 --verdict evidence-gap` (reviews 1293,
  1294, 1295); issue-linked message `msg-3e89160d395b`.
- `.dev/agent-coord/events.jsonl` request `build-request-78a6916f33e2` and
  issue `issue-cd1f5aba6ed4` lifecycle; `.dev/dev-loop-console.log` lines
  1619935-1631960 (attempt `4df7ca` timeline, progress row 1622575, `[GAME
  BUILD]` 1620404, publish 1622636/1622641).
- `.dev/post-build-verification/game-dll-20261216T040047920310Z-4df7ca.json`,
  `.dev/agent-wake/events.jsonl`,
  `.dev/agent-wake/requests/wake-967e4863cf91.json`,
  `.dev/agent-wake/logs/2026-12-16T04-01-49.767Z-build-wait-reviewer.log`,
  `.dev/build-timings/game-dll-20261220T083250054052Z-ba2288.*`,
  `game-dll-20261220T072834156317Z-66e7ea.*`,
  `game-dll-20261220T072215155734Z-635107.*`.

## Changed files and reverse steps

- `docs/issues/build-friction/20261216-wait-over-budget-game-dll-build-at-game-build-issue-cd1f5aba6ed4.md`:
  appended review 1288; reverse by deleting the appended entry.
- `docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md`:
  appended review 1289; reverse by deleting the appended entry.
- `docs/issues/build-friction/20261217-fix-agent-wake-queue-file-races-duplicate-daemon-issue-07fe45ff3966.md`:
  appended review 1290; reverse by deleting the appended entry.
- `docs/issues/improvement/20261120-automatic-over-budget-wait-issues-and-proof-firs-issue-9a4503f6ed68.md`:
  appended review 1291; reverse by deleting the appended entry.
- `docs/issues/launch-friction/20261120-launch-failure-unknown-at-client-reconciliation-issue-651bb3982693.md`:
  appended review 1292; reverse by deleting the appended entry.
- `docs/issues/capability/20261124-automatically-show-host-resource-use-and-reasons-issue-b9edd402e658.md`:
  appended reviews 1293-1295 and issue-linked message; reverse by deleting the
  appended entries.
- `docs/changelog/2026-12-20/20261220_0900-build-wait-review-issue-cd1f5aba6ed4.md`:
  this changelog; reverse by deleting this file.

## Not proven

Build timing, wake, and queue evidence are not behavior proof. Fixes for stale
wait identity, flat 60 s budget, late/two-launch wake dispatch with codex model
failure, duplicate-daemon queue-file races, post-build cleanup-still-alive
failure, and pruned wait journal/build summary/resource evidence remain
recommendations on their owning issues; no source or runtime behavior was
changed or proven in this activation. Unknowns: whether the dev-loop wait
journal rows were written before pruning; the 4df7ca build timing summary and
resource sample; exact launch-journal rows for the failed post-build
verification.
