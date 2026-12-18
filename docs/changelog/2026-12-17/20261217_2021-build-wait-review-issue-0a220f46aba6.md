# Build-wait review: issue-0a220f46aba6

## Date

2026-12-17 (local; 2026-12-18 UTC)

## Agent

`build-wait-reviewer`

## Session

- Wake: `wake-2f985804b202` (queued 2026-12-15T16:02:46.087Z, first
  launched 2026-12-16T14:30:36.903Z codex pid 31068, retried to opencode
  14:31:48.080Z, final launched 2026-12-18T01:03:05.496Z pid 27396,
  attempts=2, defer_seconds=205216), session
  `ses_d79536be9ffexuZIoZPsfY4WZl`, coordination session
  `session-5ce84f8d88e8`.
- Work: bounded read-only review of `issue-0a220f46aba6` (`game-dll-build` at
  `game_build`, elapsed `60.867s` vs a `60.0s` budget, wait_id
  `game-dll-build:2026-12-15T16:01:44.354Z`). Appended review 1225
  (`confirmed-with-open-defects`).

## Summary

No source or config edits, no build or test started, no fix or closure claimed.
The wait was a real 60 s budget trigger during a healthy whole-game DLL build
attempt `game-dll-20261215T160144808698Z-3c4fa7` that was progressing at the
trigger and later failed compile at `src/vehicles/vehicle-render.cpp:408`, not
a stalled builder.

- Wait record: issue created 2026-12-15T16:02:45.397Z (+0.176 s after trigger
  16:02:45.221Z); readiness ready=true score=10 missing=[]; wait_id/kind/stage/
  reason/elapsed/budget/started_utc/build_id/generation/source_generation/
  request_ids present. Exactly one issue reports this wait_id
  (`issue-0a220f46aba6`); the next wait issue `issue-46f20b7c7d71` opened
  16:17:46.792Z for a different wait_id. Exactly one wake was queued:
  `wake-2f985804b202` at 16:02:46.087Z (+0.866 s after trigger).
- Wait journal: `logs/2026-12-15/20261215_154921/dev-loop/events.jsonl` is no
  longer present (pruned; `logs/2026-12-15` contains only
  `20261215_154124/run.json`), so the two `dev-loop.wait.*` events could not be
  verified directly. Indirect corroboration only: issue opened 0.176 s and wake
  queued 0.866 s after trigger. Recurrence of `issue-6e2d7b91e7d9` unknown; no
  recurrence entry appended.
- Wake dispatch: 417 `wake.deferred` (268
  `build_in_progress:batch_build_pending`, 147
  `build_in_progress:game_dll_building`, 2 `wake_quota`)
  16:02:47.177Z-2026-12-18T00:57:53.983Z; 204 `wake.daemon.error` events
  2026-12-15T22:42:15.056Z-2026-12-18T01:02:26.434Z on
  `requests/wake-2f985804b202.json.tmp/.json` across 3 daemon PIDs
  (28288:102, 27708:98, 15696:4): Errno 13=104, WinError 32=82, WinError 5=14.
  First override 2026-12-16T14:30:36.789Z (ram:749mb, age 80870.7 s) -> codex
  claim/launch 14:30:36.814Z/.903Z pid 31068; `wake.retry` 14:31:48.080Z to
  opencode. Final override 2026-12-18T01:03:05.414Z (ram:2454mb, age
  205219.3 s) -> opencode adapter/claim/launch 01:03:05.453Z/.458Z/.496Z pid
  27396 -> session opened 01:03:12.404Z. Queue-to-first-launch 80870.816 s
  (~22 h 27 m 50.8 s); queue-to-final-launch 205219.409 s (~57 h 0 m 19.4 s);
  wait-start-to-final-launch 205281.142 s (~57 h 1 m 21.1 s). Queue-once held;
  single-launch and prompt dispatch targets failed.
- Waited-on attempt: request `build-request-b7685c529cd4`
  (`rl-presentation-config`, issue `issue-76c1a6c2ff82`, why "Retry RL
  presentation batch after Vec3 compile fix", expected_seconds 180) requested
  16:01:04.988Z, 2 peer asks, auto-approved `auto:no_response` 16:01:39.036Z,
  queued 16:01:44.352Z, building 16:01:44.426Z, failed 16:09:42.087Z with
  `compile failed: 1 file(s) in 456.718s`; building-to-finished 477.662 s
  (~2.65x expected). Attempt `game-dll-20261215T160144808698Z-3c4fa7`,
  generation 1285 (worker progress 1287), revision `8082c537...`, failed at
  `src/vehicles/vehicle-render.cpp:408`. `.dev/build-timings/game-dll-20261215T160144808698Z-3c4fa7.*`
  are pruned; secondary postmortem record on `issue-76c1a6c2ff82`: total
  477.2 s, compile 456.7 s, slowest `vehicle-system.cpp` 54.4 s, max per-TU
  queue wait 398.5 s, host CPU mean 84.2%/peak 100%. Resource sample unknown.
- Open defects recurred and were appended to their existing owners (no
  duplicate wait issue created):
  - `issue-6e08d89b55e3`: `evidence.reason` is a 240-char raw mid-JSON tail
    (`rand scan","raw":"tree operand scan ... record_overhead_ms":5.709}`),
    matching the console status detail lines 1137994-1138344.
  - `issue-9a4503f6ed68`: `evidence.build_id` `2026-12-15T15:49:16.422206Z`
    is the published EXE artifact id, not the in-flight DLL attempt; no
    structured `build_attempt_id`; flat 60 s budget fired on a 180 s request.
  - `issue-84c584957e65`: late/multi-launch wake dispatch (~22.5 h to first
    launch, ~57 h to final launch, two launches, 204 daemon errors).
  - `issue-77aebc00bf8d`: no recurrence (`why_missing=false`).
- Evidence-gap review: `brain_check.build_resource_gaps` listed three new keys
  (`build-resource-sampling:game-dll-20261218T003611611234Z-7469bc`,
  `...T002543757989Z-8b772f`, `...T002255781660Z-61bbed`), none present in
  `docs/issues`. One combined evidence-backed suggestion was appended to
  `issue-136d4553ff92` and an issue-linked message sent to
  `daily-review-20261216`. All three sidecars are captured with errors=[] and
  unavailable `matched_prebuild_resource_baseline`,
  `host_commit_charge_and_limit`,
  `journal_aligned_live_mode_workload_and_frame_tick_metrics`; missing samples
  are unknown, not zero; no host-pressure cause is inferred.
- User context: 1 linked message (`ctx-a89d92485124`) is this wake prompt
  itself; no user requirement is being asked to repeat.

## Decision record

- Problem: over-budget wait `game-dll-build:2026-12-15T16:01:44.354Z`
  produced `issue-0a220f46aba6`; review had to determine whether the wait was
  real and whether record/wake/journal evidence satisfied acceptance.
- Options considered: (a) implement wait-identity, reason, budget, dispatch, or
  journal-retention fixes in this activation, (b) append a read-only review and
  occurrence evidence to the existing owner issues. Option (a) was rejected
  because the wake task is review-only, each defect already has an owning
  issue, and shared edits require separate claim/build rules; option (b) was
  chosen and executed.
- Why: the wait was a genuine 60 s trigger during a progressing 477.662 s DLL
  attempt; the single issue and single queued wake exist; the waited-on failure
  is a compile error, not a stall; repeated defects are already tracked. The
  dev-loop journal and build-timings pruning limited direct verification and
  is recorded as unknown rather than inferred. Falsifiable check: a later wait
  whose evidence carries the in-flight attempt id and a readable reason, whose
  budget derives from the approved note, whose reviewer wake launches once
  promptly (<=5 min), and whose wait journal survives for review, would
  disprove these recurrence/retention findings.
- Durable design decisions belong in the owning specs/issues; this review added
  only append-only evidence entries and did not change shared policy.

## Evidence

- `python devscripts/agent-coord.py issue review issue-0a220f46aba6 --verdict
  confirmed-with-open-defects --agent build-wait-reviewer` (review 1225).
- Occurrence evidence appended via `issue suggest` to
  `issue-6e08d89b55e3`, `issue-9a4503f6ed68`, `issue-84c584957e65`; gap
  suggestion to `issue-136d4553ff92`; message to `daily-review-20261216`.
- `.dev/agent-coord/events.jsonl` seq 61207-61232, 61225, 66032-66040
- `.dev/agent-wake/events.jsonl`, `.dev/agent-wake/requests/wake-2f985804b202.json`
- `.dev/dev-loop-console.log` lines 1137485-1137504, 1137518, 1137532, 1137728,
  1137994-1138344, 1143006, 1143016, 1143021
- `docs/handoffs/build-request-failure-forensics.jsonl` line 796 /
  `.csv` line 797
- `docs/issues/capability/20261207-rocket-league-end-to-end-implementation-backlog-issue-76c1a6c2ff82.md`
  entry 2026-12-15T16:12:53.295Z
- `.dev/build-timings/game-dll-20261218T003611611234Z-7469bc.{json,resource.json}`,
  `game-dll-20261218T002543757989Z-8b772f.{json,resource.json}`,
  `game-dll-20261218T002255781660Z-61bbed.{json,resource.json}`

## Changed files and reverse steps

- `docs/issues/build-friction/20261215-wait-over-budget-game-dll-build-at-game-build-issue-0a220f46aba6.md`:
  appended one review (1225); reverse by deleting the appended review.
- `docs/issues/tech-debt/20261122-wait-issue-reason-field-stores-raw-truncated-wor-issue-6e08d89b55e3.md`:
  appended one occurrence; reverse by deleting the appended entry.
- `docs/issues/improvement/20261120-automatic-over-budget-wait-issues-and-proof-firs-issue-9a4503f6ed68.md`:
  appended one occurrence; reverse by deleting the appended entry.
- `docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md`:
  appended one occurrence; reverse by deleting the appended entry.
- `docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md`:
  appended one gap evidence suggestion and one message entry; reverse by
  deleting the appended entries.
- `docs/changelog/2026-12-17/20261217_2021-build-wait-review-issue-0a220f46aba6.md`:
  this changelog; reverse by deleting this file.

## Not proven

Build timing and dispatch evidence are not behavior proof. Fixes for the
truncated reason, stale wait identity/flat 60 s budget policy, late/multiple
launch wake dispatch, missing resource telemetry, and pruned wait journals
remain recommendations on their owning issues; no runtime behavior is claimed
and no code was edited in this activation.
