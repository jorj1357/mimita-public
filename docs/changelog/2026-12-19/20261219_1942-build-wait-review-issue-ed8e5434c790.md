# Build-wait review: issue-ed8e5434c790

## Date

2026-12-19 (local; 2026-12-19 UTC)

## Agent

`build-wait-reviewer`

## Session

- Wake: `wake-e268e7ba4692` (request created 2026-12-16T01:59:39.108Z;
  queued 01:59:39.117Z; attempts=2; defer_seconds=322268; first launched codex
  2026-12-19T19:03:58.012Z pid 28024; retried to opencode 19:07:24.658Z; final
  launched opencode 2026-12-19T19:30:51.924Z pid 20580; session
  `ses_d7036e154ffeov4GB8yvwpx6ds`; session opened 19:30:54.506Z;
  coordination session `session-81a4dcacf554`; work session
  `work-05ba16bff5e2`).
- Work: bounded read-only review of `issue-ed8e5434c790` (`game-dll-build` at
  `game_build`, elapsed `60.577s` vs a `60.0s` budget, wait_id
  `game-dll-build:2026-12-16T01:58:36.670Z`). Appended review 1268
  (`confirmed-true-positive-wait; reason-raw-truncated;
  identity-stale-generation-mismatch; budget-flat-60-vs-expected-120;
  wake-queued-once-late-two-launch; dev-loop-journal-pruned;
  gap-333cce-appended`).

## Summary

No source or config edits, no build or test started, no fix or closure claimed.
The wait was a real 60 s budget trigger during progressing whole-game DLL attempt
`game-dll-20261216T015837444320Z-1097d9` (request
`build-request-a40eed613262`, kind integration, issue `issue-7c09f9f8bea1`,
agent `creative-kernel-agent2`, expected_seconds 120, why "Retry C01 selftest
null-safe events.jsonl fields fix after regenerating stale generated
config/hot-reload/packet-ledger.json (stale line numbers from
src/luau/luau-script-host.cpp; codegen now --check clean)"). The request
lifecycle in `.dev/agent-coord/events.jsonl` was requested
2026-12-16T01:58:34.477Z, approved 01:58:34.915Z (`auto:peers_idle`), queued
01:58:36.667Z (`dev_loop_queue`), building 01:58:36.808Z, failed 02:17:58.012Z
("compile failed: 1 file(s) in 1120.005s"), finished 02:17:58.014Z; issue
attempt 1241 result failed. The builder was progressing at trigger (~60.6 s
into the attempt, repeated progress rows via console line 1566887, sources=767,
jobs=1) and died at compile after 1120.005 s (~18 m 40 s), not a hang.

- Wait record: trigger ~2026-12-16T01:59:37.247Z; issue created
  01:59:37.562Z (0.315 s after trigger); `coord.issue.opened` 01:59:37.563Z
  (seq 62555); readiness ready=true score=10 missing=[]. Coordination DB query
  over `.dev/agent-coord/brain.db` `issues.evidence` for wait_id
  `game-dll-build:2026-12-16T01:58:36.670Z` returned only `issue-ed8e5434c790`
  (no duplicate); `occurrences=[]`. Fields present: wait_id, kind, stage,
  elapsed_seconds=60.577, budget_seconds=60.0, started_utc
  2026-12-16T01:58:36.670Z, source_generation=288, generation=1309,
  request_ids [build-request-a40eed613262]. Paths:
  `devscripts/dev-loop.py`, `devscripts/build_friction.py`,
  `devscripts/agent-wake.py`.
- Reason readability: `evidence.reason` is a raw 240-char mid-JSON worker-row
  tail starting at `2.486,"build_attempt_id":"game-dll-20261216T015837444320Z-1097d9",
  "source_generation":288,"generation":1310,"revision":"63441a84987b...",
  "progress_write_ms":27.385,"record_overhead_ms":30.32}` matching console
  line 1555183. Raw-truncated-reason defect `issue-6e08d89b55e3` reproduced;
  occurrence appended (review 1263).
- Build identity: `evidence.build_id` `2026-12-15T15:49:16.422206Z` is the
  runtime EXE artifact id (console lines 1554606/1554610 RUNTIME BUILD
  latest-id `2026-12-15T15:49:16.422206Z:b72fd6d5...`), not the in-flight DLL
  attempt. `evidence.generation` 1309 is the previously published/current
  generation at attempt start (console 1554623/1554637/1555001
  generation=1309), while in-flight worker progress rows carry target
  generation 1310 and source_generation 288 (console 1555183). Attempt id
  appears only in the truncated reason tail and console rows, nowhere in
  structured wait fields; `related_build`/`related_run` empty; no run id
  applies to a build wait. Same identity defect as `issue-9a4503f6ed68`
  (occurrence appended, review 1264). Flat 60 s budget vs request
  `expected_seconds=120` and 1161.342 s wait-start-to-failure (trigger-to-failure
  1100.765 s, compile 1120.005 s) recorded on the same issue.
- Console timeline for attempt `1097d9`: line 1554618 DEV CONTROL
  request=2026-12-16T01:58:36.312Z-703aa58d action=agent-build; 1554623
  starting whole-game build generation=1309; 1554637 manifest_snapshot started
  01:58:37.507Z; 1554651 manifest_snapshot completed (source_count 1397);
  1554665 manifest_validation completed 01:58:39.275Z; 1554679
  reused_snapshot_revision strategy; 1554693 codegen:resident_state_codegen.py
  cache_hit=true; 1555001 `[GAME BUILD] revision=63441a84987b...
  sources=767 jobs=1 priority=below_normal cache=build\game\objects\efd78c1734aaf4da
  seeded=0 policy=auto cpu=84.62 ram_mb=1779.1 generation=1309`; 1555183
  progress row matching evidence reason; 1566915 failure row
  `"compile failed: 1 file(s) in 1120.005s","build_attempt_id":"game-dll-20261216T015837444320Z-1097d9",
  "revision":"63441a84987b...","paths":["src/vehicles/vehicle-script-capabilities.cpp"]`;
  1566939 `[DEV GAME] failed: compile failed: 1 file(s) in 1120.005s`; 1566944
  GAME BUILD phase=failed generation=1309. The failing source per retained
  console detail is `src/vehicles/vehicle-script-capabilities.cpp`; exact
  compiler stderr is not retained. Generation 1310/1311 were never published;
  next surviving post-build-verification record is
  `game-dll-20261216T022715333540Z-849363` passed=true generation 1312.
- Pruned evidence: logs/2026-12-16 does not exist now (logs/ retains
  12-16-2026, 12-17-2026, 12-18-2026, 12-19-2026 and 2026-12-17..2026-12-19;
  retained run logs start 2026-12-17). Console MANIFEST at 01:58 pointed at
  C:\mimita-v9\logs\2026-12-16\20261216_014726\run.json, so the directory
  existed then and was pruned later. `.dev/build-timings/` has no 1097d9 summary
  or resource sidecar (only 20261216 files are
  `game-dll-20261216T190300768350Z-46bacd.*`); `.dev/post-build-verification/`
  has no 1097d9 file (build failed before publish); `build/game/` retains only
  recent generations (1396-1400). The dev-loop.wait.over_budget/reviewer-wake
  events and attempt resource sample are unknown, never zero. Surviving
  evidence: `.dev/agent-coord/events.jsonl` seq 62544-62583,
  `.dev/dev-loop-console.log` lines 1554618-1566944,
  `.dev/agent-wake/events.jsonl`, `.dev/agent-wake/requests/wake-e268e7ba4692.json`,
  and `.dev/agent-wake/logs/2026-12-16T01-59-39.108Z-build-wait-reviewer.log`.
- Queue-once: one request file `.dev/agent-wake/requests/wake-e268e7ba4692.json`
  (created 2026-12-16T01:59:39.108Z, agent build-wait-reviewer, issue
  issue-ed8e5434c790, attempts=2, defer_seconds=322268, deferred_utc
  2026-12-19T19:30:15.224Z, status launched, child_pid 20580, session
  ses_d7036e154ffeov4GB8yvwpx6ds); one `wake.queued` event at 01:59:39.117Z
  (+1.555 s after issue creation, +1.870 s after trigger). Only one request
  file references this issue/wait.
- Wake dispatch: 690 `wake.deferred` rows 2026-12-16T01:59:41.032Z to
  2026-12-19T19:30:15.227Z (505 `build_in_progress:batch_build_pending`, 165
  `build_in_progress:game_dll_building`, 15 `wake_quota`, 4
  `build_in_progress:batch_build_active`, 1
  `build_in_progress:game_dll_progress_active`), plus one
  `wake.deferred.override` 2026-12-19T19:03:57.512Z
  (`defer_override:resource_pressure:cpu:83pct`, age_seconds 320658.4). 153
  `wake.daemon.error` rows 2026-12-17T20:58:29.495Z to
  2026-12-19T19:30:39.140Z on `wake-e268e7ba4692.json.tmp/.json` (87 Errno 13,
  35 WinError 32, 30 WinError 5, 1 WinError 2) across daemon PIDs 28288:30,
  27708:35, 12440:31, 2424:31, 28604:14, 7620:10, 20292:2. First launch:
  `wake.claimed(codex)` 19:03:57.603Z, `wake.launched(codex)` 19:03:58.012Z pid
  28024; wake log records first error 19:04:06.529Z and `codex_models_manager`
  models-cache error at 19:04:48.844Z (unknown variant `max`);
  `wake.retry(opencode)` 19:07:24.658Z (206.646 s after codex launch). Final
  dispatch: `wake.adapter(opencode)` 19:30:51.901Z -> `wake.claimed(opencode)`
  19:30:51.904Z -> `wake.launched(opencode)` 19:30:51.924Z pid 20580 ->
  `wake.session.opened` 19:30:54.506Z session `ses_d7036e154ffeov4GB8yvwpx6ds`.
  Queue-to-first-launch 320658.895 s (~89 h 4 m 19 s); queue-to-final-launch
  322272.807 s (~89 h 31 m 13 s); wait-start-to-final-launch 322335.254 s
  (~89 h 32 m 15 s); first-to-final 1613.912 s (~26 m 54 s). Queue-once held;
  launch-once and bounded dispatch failed (two `wake.launched` events).
  Occurrence appended to `issue-84c584957e65` (review 1265) and
  `issue-07fe45ff3966` (review 1266) plus issue-linked message
  `msg-085b46ec6a27`.
- Evidence-gap check: `brain_check.build_resource_gaps` at activation listed
  `build-resource-sampling:game-dll-20261219T193114304569Z-333cce` (new),
  `:game-dll-20261219T192024986153Z-38d077` (already appended in review 1261),
  and `:game-dll-20261219T190040765083Z-ab1643` (already appended in review
  1255). All three are 2026-12-19 builds, not this 2026-12-16 wait, and do not
  supply evidence for this issue's acceptance. 333cce was verified absent from
  `issue-b9edd402e658` reviews/coordinator events and appended once as
  evidence-gap review 1267 with sidecar stats (attempt success generation
  1400, total 38.593 s, worker 31.203 s, status=captured errors=[], 36 samples
  over 38.578 s, mean/peak host CPU 85.057%/98.8%, min available memory
  3,422,662,656 B ~3.19 GiB, unavailable_fields
  matched_prebuild_resource_baseline/host_commit_charge_and_limit/
  journal_aligned_live_mode_workload_and_frame_tick_metrics, runtime_alignment
  unavailable) plus issue-linked message `msg-991e4327b962`. The waited-on
  2026-12-16 attempt 1097d9 resource sidecar is pruned/unavailable = unknown,
  never zero.

## Decision record

- Problem: over-budget wait `game-dll-build:2026-12-16T01:58:36.670Z`
  produced `issue-ed8e5434c790`; review had to determine whether the wait was
  real and whether record/wake/journal evidence satisfied acceptance.
- Options considered: (a) implement identity, budget, reason-format, dispatch,
  or retention fixes in this activation; (b) append a read-only review plus
  occurrence/evidence entries to the existing owner issues. Option (a) was
  rejected because the wake task is review-only, each defect already has an
  owning issue, and shared edits require separate claim/build/lease rules;
  option (b) was chosen and executed.
- Why this option: the wait was a genuine 60 s trigger during a progressing
  whole-game DLL attempt that failed at compile 1100.765 s after trigger; the
  per-wait issue and single queued wake exist (queue-once held), while recurring
  raw-reason, stale-identity, flat-budget, wake-dispatch, queue/daemon-race, and
  journal-retention gaps are already owned. Pruned journal/postmortem/resource
  sample remain unknowns, not inferred. Falsifiable check: a later wait whose
  evidence.reason is a readable stage summary, whose evidence carries the
  in-flight attempt id and target generation, whose request `expected_seconds`
  matches the wait policy, whose reviewer wake launches once within <=5 minutes
  on the first adapter without daemon `.tmp` errors, and whose dev-loop wait
  journal/resource sidecar survives would disprove these findings.
- Durable design decisions belong in the owning specs/issues; this review added
  only append-only evidence entries and did not change shared policy.

## Evidence

- `agent-coord.py issue review issue-ed8e5434c790 --verdict
  "confirmed-true-positive-wait; reason-raw-truncated;
  identity-stale-generation-mismatch; budget-flat-60-vs-expected-120;
  wake-queued-once-late-two-launch; dev-loop-journal-pruned;
  gap-333cce-appended"` (review 1268).
- `issue review issue-9a4503f6ed68 --verdict occurrences-appended` (review
  1264).
- `issue review issue-6e08d89b55e3 --verdict occurrences-appended` (review
  1263).
- `issue review issue-84c584957e65 --verdict occurrences-appended` (review
  1265).
- `issue review issue-07fe45ff3966 --verdict occurrences-appended` (review
  1266); issue-linked message `msg-085b46ec6a27`.
- `issue review issue-b9edd402e658 --verdict evidence-gap` (review 1267);
  issue-linked message `msg-991e4327b962`.
- `.dev/agent-coord/events.jsonl` seq 62544-62583 request/issue lifecycle for
  `build-request-a40eed613262` and `issue-ed8e5434c790`.
- `.dev/dev-loop-console.log` lines 1554618-1566944 (attempt `1097d9`
  timeline; progress row 1555183; failure row 1566915; failed 1566939/1566944).
- `.dev/agent-wake/events.jsonl`, `.dev/agent-wake/requests/wake-e268e7ba4692.json`,
  `.dev/agent-wake/logs/2026-12-16T01-59-39.108Z-build-wait-reviewer.log`.
- `.dev/build-timings/` listing (no 1097d9; only 20261216 entries are 46bacd),
  `.dev/post-build-verification/` listing (no 1097d9; next success 849363 gen
  1312), `build/game/` generation check, `logs/` retention check.

## Changed files and reverse steps

- `docs/issues/build-friction/20261216-wait-over-budget-game-dll-build-at-game-build-issue-ed8e5434c790.md`:
  appended review 1268; reverse by deleting the appended entry.
- `docs/issues/improvement/20261120-automatic-over-budget-wait-issues-and-proof-firs-issue-9a4503f6ed68.md`:
  appended occurrence review 1264; reverse by deleting the appended entry.
- `docs/issues/tech-debt/20261122-wait-issue-reason-field-stores-raw-truncated-wor-issue-6e08d89b55e3.md`:
  appended occurrence review 1263; reverse by deleting the appended entry.
- `docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md`:
  appended occurrence review 1265; reverse by deleting the appended entry.
- `docs/issues/build-friction/20261217-fix-agent-wake-queue-file-races-duplicate-daemon-issue-07fe45ff3966.md`:
  appended occurrence review 1266 and issue-linked message; reverse by deleting
  the appended entries.
- `docs/issues/capability/20261124-automatically-show-host-resource-use-and-reasons-issue-b9edd402e658.md`:
  appended evidence-gap review 1267 and issue-linked message; reverse by
  deleting the appended entries.
- `docs/changelog/2026-12-19/20261219_1942-build-wait-review-issue-ed8e5434c790.md`:
  this changelog; reverse by deleting this file.

## Not proven

Build timing, wake and queue evidence are not behavior proof. Fixes for the
raw-truncated wait reason, stale wait identity, flat 60 s budget shorter than
request expected_seconds, late/two-launch wake dispatch with codex model
failure, duplicate-daemon queue-file races, stale `batch_pending` admission,
and pruned wait journal/resource evidence remain recommendations on their
owning issues; no source or runtime behavior was changed or proven in this
activation. Unknowns: whether the wait journal rows were written before log
pruning; the attempt resource sample; exact compiler stderr for
`src/vehicles/vehicle-script-capabilities.cpp`.
