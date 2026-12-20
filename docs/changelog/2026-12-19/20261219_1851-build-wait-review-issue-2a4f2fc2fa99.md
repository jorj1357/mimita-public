# Build-wait review: issue-2a4f2fc2fa99

## Date

2026-12-19 (local; 2026-12-19 UTC)

## Agent

`build-wait-reviewer`

## Session

- Wake: `wake-6c283e81c703` (queued 2026-12-16T01:20:09.061Z, first
  launched codex 2026-12-19T10:16:13.240Z pid 6380, second launched codex
  18:11:23.776Z pid 25140, final launched opencode 18:37:05.877Z pid 3352,
  attempts=2, defer_seconds=321414), session
  `ses_d70681af4ffeND3vXmiYneaNMr`, coordination session
  `session-a4a0a38a03ff`.
- Work: bounded read-only review of `issue-2a4f2fc2fa99` (`game-dll-build` at
  `game_build`, elapsed `60.853s` vs a `60.0s` budget, wait_id
  `game-dll-build:2026-12-16T01:19:07.173Z`). Appended review 1246
  (`confirmed-true-positive-wait; identity-stale-reason-readable;
  wake-queued-once-late-three-launch; dev-loop-journal-pruned;
  gap-12ed63-appended`).

## Summary

No source or config edits, no build or test started, no fix or closure claimed.
The wait was a real 60 s budget trigger during whole-game DLL attempt
`game-dll-20261216T011907735022Z-661c00` (request
`build-request-cd5a4b514487`, agent `creative-c02-agent3`, issue
`issue-0e45626f7eda`, expected_seconds 120) that started
2026-12-16T01:19:07.735Z with progress rows reporting sources=761, jobs=2,
cpu=69.23, ram_mb=3193.6; it published generation 1305 at
2026-12-16T01:20:53.311Z, 45.285 s after the trigger, under its own approved
budget.

- Wait record: issue created 2026-12-16T01:20:08.162Z (0.136 s after trigger
  01:20:08.026Z); readiness ready=true score=10 missing=[]. Docs search
  returned only this issue for the wait_id. Fields present: wait_id, kind,
  stage, elapsed_seconds=60.853, budget_seconds=60.0, started_utc,
  source_generation=233, request_ids. Paths: `devscripts/dev-loop.py`,
  `devscripts/build_friction.py`, `devscripts/agent-wake.py`.
- Record defects/reach: `evidence.reason` is readable (`[GAME BUILD]
  revision=df5599b5b55e... sources=761 jobs=2 priority=below_normal
  cache=build\game\objects\efd78c1734aaf4da seeded=0 policy=auto cpu=69.23
  ram_mb=3193.6`) and matches `.dev/dev-loop-console.log:1528822`; the
  raw-truncated-reason defect (`issue-6e08d89b55e3`) did not reproduce.
  `evidence.build_id` `2026-12-15T15:49:16.422206Z` is the runtime EXE
  `artifact_id` (console line 1523340), not the in-flight DLL attempt;
  `evidence.generation` 1304 is the previously published DLL while worker
  progress rows carry generation 1305, source_generation 233, revision
  `df5599b5b55e5bf9211e3e18415f5acc626e4e30ea8ca26bc407cb7ae217e02d` and
  attempt `game-dll-20261216T011907735022Z-661c00` (console lines
  1528584/1529634). Same identity defect as `issue-9a4503f6ed68`
  (occurrence appended, review 1243). Post-build verification
  `.dev/post-build-verification/game-dll-20261216T011907735022Z-661c00.json`
  passed at 01:21:14.438Z (gen 1305, rocketgpu). Original postmortem
  `.dev/build-timings/game-dll-20261216T011907735022Z-661c00.*` is pruned;
  changelog `20261216_0025` records postmortem total 105.386 s, compiled=3,
  skipped=759, compile 66.673 s (luau-script-host.cpp 65.46 s,
  replay-capture.cpp 61.72 s), link 4.757 s.
- Wait journal: `logs/2026-12-16` does not exist (retained run logs start
  2026-12-17); 0 hits for the wait_id/issue id in retained journals. Unknown
  whether wait records were never written or pruned; no recurrence entry
  claimed on `issue-6e2d7b91e7d9`.
- Wake dispatch: one `wake.queued` at 2026-12-16T01:20:09.061Z (1.035 s after
  trigger). 700 `wake.deferred` rows 2026-12-16T01:20:10.405Z to
  2026-12-19T18:35:04.396Z: 513
  `build_in_progress:batch_build_pending`, 171
  `build_in_progress:game_dll_building`, 12 `wake_quota`, 3
  `build_in_progress:batch_build_active`, 1
  `build_in_progress:game_dll_progress_active`; one `wake.deferred.override`
  2026-12-19T10:16:12.569Z (`defer_override:resource_pressure:ram:2534mb`).
  253 `wake.daemon.error` rows 2026-12-16T20:15:19.929Z to
  2026-12-19T18:35:00.590Z on `requests/wake-6c283e81c703.json(.tmp)` across
  PIDs 9492, 28288, 27708, 2424, 12440, 28604, 7620 (Errno 13=150,
  WinError 32=84, WinError 5=15, WinError 2=4). Three `wake.launched` events:
  codex 2026-12-19T10:16:13.240Z pid 6380 (log shows models-cache `unknown
  variant max` and unknown model `gpt-6-luna`), codex 18:11:23.776Z pid 25140
  (retry to opencode 18:12:22.809Z), final opencode 18:37:05.877Z pid 3352
  (session/opened 18:37:08.536Z/18:37:09.320Z). Queue-to-first-launch
  291364.179 s (~80 h 56 m 4 s); queue-to-final-launch 321416.816 s
  (~89 h 17 m 0 s); wait-start-to-final-launch 321478.704 s (~89 h 17 m 59 s);
  first-to-final 30052.637 s (~8 h 20 m 53 s). Exactly-once queue held;
  launch-once and <=5 min dispatch targets failed. Occurrence appended to
  `issue-84c584957e65` (review 1244); root-cause evidence appended to
  `issue-07fe45ff3966` (suggestion + issue-linked message
  `msg-f3605bc201d9`).
- Evidence-gap check: `brain_check.build_resource_gaps` exposed three keys:
  `build-resource-sampling:game-dll-20261219T183500666958Z-12ed63`,
  `:game-dll-20261219T182328095605Z-9870e5`,
  `:game-dll-20261219T181223913482Z-1207d9`. The latter two were already
  appended once in sibling review 1237 on `issue-b9edd402e658` and were not
  duplicated. New key `12ed63` (attempt
  `game-dll-20261219T183500666958Z-12ed63`, success, generation 1397, total
  121.906 s, worker 114.704 s) was appended once as evidence-gap review 1245
  on `issue-b9edd402e658` with sidecar observations (113 samples over
  121.89 s, mean/peak host CPU 73.805%/89.9%, minimum available memory
  2,401,013,760 B; status captured, errors=[], unavailable
  matched_prebuild_resource_baseline, host_commit_charge_and_limit,
  journal_aligned_live_mode_workload_and_frame_tick_metrics; runtime
  alignment unavailable) plus message `msg-b23d452edcd8`. Missing samples
  remain unknown, not zero; no host-pressure cause inferred.
- User context: 1 linked message (`ctx-03c7a1fc0338`) is this wake prompt
  itself; no user requirement is being asked to repeat.

## Decision record

- Problem: over-budget wait `game-dll-build:2026-12-16T01:19:07.173Z`
  produced `issue-2a4f2fc2fa99`; review had to determine whether the wait was
  real and whether record/wake/journal/gap evidence satisfied acceptance.
- Options considered: (a) implement identity, budget, dispatch, queue, or
  sampling fixes in this activation, (b) append a read-only review plus
  occurrence/evidence entries to existing owner issues. Option (a) was
  rejected because the wake task is review-only, each defect already has an
  owning issue, and shared edits require separate claim/build rules; option
  (b) was chosen and executed.
- Why this option: the wait was a genuine 60 s trigger during a progressing
  105.6 s successful whole-game DLL attempt (761 sources, jobs=2) that
  published generation 1305 45.285 s later; the per-wait issue and single
  queued wake exist, while identity, flat budget, wake-dispatch, queue/daemon,
  and resource-sampling gaps are already owned. Pruned journal/postmortem are
  recorded as unknowns, not inferred. Falsifiable check: a later wait whose
  evidence carries the in-flight attempt id and target generation, whose
  approved note budget matches the wait policy, whose reviewer wake launches
  once within <=5 minutes without daemon `.tmp` errors, whose wait journal
  survives, and whose resource sidecar carries matched baseline/commit/
  live-mode samples would disprove these findings.
- Durable design decisions belong in the owning specs/issues; this review
  added only append-only evidence entries and did not change shared policy.

## Evidence

- `agent-coord.py issue review issue-2a4f2fc2fa99 --verdict
  "confirmed-true-positive-wait; identity-stale-reason-readable;
  wake-queued-once-late-three-launch; dev-loop-journal-pruned;
  gap-12ed63-appended"` (review 1246).
- `issue review issue-9a4503f6ed68 --verdict occurrences-appended` (review
  1243); `issue review issue-84c584957e65 --verdict occurrences-appended`
  (review 1244).
- `issue suggest` occurrence evidence to `issue-07fe45ff3966`; issue-linked
  message `msg-f3605bc201d9` to all on that issue.
- `issue review issue-b9edd402e658 --verdict evidence-gap` (review 1245);
  issue-linked message `msg-b23d452edcd8` on `issue-b9edd402e658`.
- `.dev/dev-loop-console.log` lines 1523340, 1528584, 1528822, 1529634
  (runtime EXE identity, attempt timeline, trigger-window GAME BUILD line,
  generation 1305 progress).
- `.dev/post-build-verification/game-dll-20261216T011907735022Z-661c00.json`;
  `docs/changelog/2026-12-16/20261216_0025-c02-discoverable-capability-registry.md`;
  `.dev/agent-coord/events.jsonl` request lifecycle for
  `build-request-cd5a4b514487`; `.dev/handoffs/build-request-failure-forensics.jsonl`.
- `.dev/agent-wake/events.jsonl`, `.dev/agent-wake/requests/wake-6c283e81c703.json`,
  `.dev/agent-wake/logs/2026-12-16T01-20-09.057Z-build-wait-reviewer.log`.
- `.dev/build-timings/game-dll-20261219T183500666958Z-12ed63.json` +
  `.resource.json`.

## Changed files and reverse steps

- `docs/issues/build-friction/20261216-wait-over-budget-game-dll-build-at-game-build-issue-2a4f2fc2fa99.md`:
  appended review 1246; reverse by deleting the appended review.
- `docs/issues/improvement/20261120-automatic-over-budget-wait-issues-and-proof-firs-issue-9a4503f6ed68.md`:
  appended occurrence review 1243; reverse by deleting the appended entry.
- `docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md`:
  appended occurrence review 1244; reverse by deleting the appended entry.
- `docs/issues/build-friction/20261217-fix-agent-wake-queue-file-races-duplicate-daemon-issue-07fe45ff3966.md`:
  appended one suggestion and one issue-linked message; reverse by deleting
  the appended entries.
- `docs/issues/capability/20261124-automatically-show-host-resource-use-and-reasons-issue-b9edd402e658.md`:
  appended evidence-gap review 1245 and one issue-linked message; reverse by
  deleting the appended entries.
- `docs/changelog/2026-12-19/20261219_1851-build-wait-review-issue-2a4f2fc2fa99.md`:
  this changelog; reverse by deleting this file.

## Not proven

Build timing, wake and queue evidence are not behavior proof. Fixes for the
stale wait identity, flat 60 s budget, late/three-launch wake dispatch,
duplicate-daemon queue-file races, stale `batch_pending` admission, and
missing resource-sampling fields remain recommendations on their owning
issues; no source or runtime behavior was changed or proven in this
activation. Unknowns: whether wait journal rows were written before log
pruning; exact dispatch sequence cause beyond duplicate-daemon/gate deferral
evidence.
