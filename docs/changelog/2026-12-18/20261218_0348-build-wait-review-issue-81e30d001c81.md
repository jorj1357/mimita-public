# Build-wait review: issue-81e30d001c81

## Date

2026-12-17 (local; 2026-12-18 UTC)

## Agent

`build-wait-reviewer`

## Session

- Wake: `wake-81b0811ebd8d` (queued 2026-12-15T16:56:33.083Z, codex
  override/launch 2026-12-18T01:48:14.895Z codex pid 31036 failed models-cache
  decode `unknown variant max`, retried to opencode 01:49:17.458Z; duplicate
  opencode adapter/claim/launch pairs 03:33:58.592Z-.721Z pid 28732 and
  03:33:59.287Z pid 10332, attempts=2, defer_seconds=211038), session
  `ses_d78c94a12ffeCQHNWHYakM35CL`, coordination session
  `session-638e6240926a`.
- Work: bounded read-only review of `issue-81e30d001c81` (`game-dll-build` at
  `game_build`, elapsed `60.408s` vs a `60.0s` budget, wait_id
  `game-dll-build:2026-12-15T16:55:32.179Z`). Appended review 1230
  (`confirmed-with-open-defects`). A duplicate concurrent OpenCode session
  (`ses_d78c9491bffeZgF1Gz3xKPRkLL`, launched by the same wake 10332 at
  03:33:59.287Z) also delivered the prompt and appended review 1229
  (`confirmed-delayed-duplicate-wake`) at 03:46:32.662Z plus duplicate
  occurrence entries on `issue-84c584957e65` and `issue-07fe45ff3966`.

## Summary

No source or config edits, no build or test started, no fix or closure claimed.
The wait was a real 60 s flat budget trigger during whole-game DLL attempt
`game-dll-20261215T165532580118Z-0af3da` (request
`build-request-2dd6e9636936`, `rl-presentation-config`, issue
`issue-76c1a6c2ff82`) that started 2026-12-15T16:55:32.179Z and **succeeded**:
generation 1292 published at 16:56:36.548Z (3.961 s after the trigger;
building-to-finished 64.32 s vs expected `expected_seconds` 120 s), post-build
hot-reload verification passed (duration 4.382 s, per duplicate-session review
1229 / `.dev/post-build-verification/`). Not a stalled builder.

- Wait record: issue created 2026-12-15T16:56:32.674Z (+0.087 s after trigger
  16:56:32.587Z; `coord.issue.opened` seq 61327). Readiness ready=true score=10
  missing=[]. rg over `docs/issues` for this wait_id hits only
  `issue-81e30d001c81`; exactly one build-friction issue and one wake.queued
  (`wake-81b0811ebd8d`, 16:56:33.086Z, request file created_utc 16:56:33.083Z,
  +0.499 s after trigger) exist for this wait occurrence.
- Evidence defects (recurring, appended to existing owners): `evidence.reason` is
  a 240-char raw mid-JSON tail beginning `009.184,"build_attempt_id":...`
  (byte-equal to console status detail lines 1176746/1176760/1176774; owner
  `issue-6e08d89b55e3`). `evidence.build_id` `2026-12-15T15:49:16.422206Z` and
  `evidence.generation` 1291 are the previously published/active artifact, not
  the in-flight attempt `game-dll-20261215T165532580118Z-0af3da` (generation
  1292, revision `4b97cf12...`, source_generation 98); the attempt id appears
  only inside the truncated reason (owner `issue-9a4503f6ed68`, flat 60 s budget
  on a 120 s expected request).
- Wait journal: `logs/2026-12-15` contains only `20261215_154124/run.json`; no
  `dev-loop/events.jsonl` survives, so
  `dev-loop.wait.over_budget`/`dev-loop.wait.reviewer-wake` could not be
  verified directly (unknown whether pruned or never written). Indirect
  corroboration only: issue opened +0.087 s and wake queued +0.499 s after
  trigger. No recurrence entry claimed for `issue-6e2d7b91e7d9`.
- Wake dispatch: one `wake.queued`; 422 `wake.deferred`
  2026-12-15T16:56:33.954Z-2026-12-18T03:30:00.784Z (280
  `build_in_progress:batch_build_pending`, 138
  `build_in_progress:game_dll_building`, 4 `wake_quota`); 136
  `wake.daemon.error` 2026-12-15T22:53:55.007Z-2026-12-18T03:31:28.928Z on
  `requests/wake-81b0811ebd8d.json.tmp/.json` across 4 daemon PIDs
  (27708:67, 28288:62, 15696:5, 9492:2; Errno 13=70, WinError 32=52,
  WinError 5=14). First override 2026-12-18T01:48:14.895Z (ram 2400mb, age
  204701.8 s) -> codex claim/launch 01:48:14.926Z/.960Z pid 31036; models-cache
  `unknown variant max`, retry to opencode 01:49:17.458Z/.467Z. Final deliver:
  duplicate opencode adapter/claim/launch pairs 03:33:58.592Z-.721Z (pids
  28732) and 03:33:59.287Z (pid 10332), two `wake.session.opened`
  03:42:43.269Z/.288Z. Two distinct OpenCode sessions received the identical
  prompt (`ses_d78c94a12ffeCQHNWHYakM35CL` and
  `ses_d78c9491bffeZgF1Gz3xKPRkLL`; contexts `ctx-734b216dc0e9` and
  `ctx-6e1dcec88a08`) and both appended reviews (1229, 1230) plus duplicate
  occurrences on `issue-84c584957e65` and `issue-07fe45ff3966`. Queue-to-first-
  launch 204701.877 s (~56 h 51 m 42 s); queue-to-final-launch 211045.672 s
  (~58 h 37 m 26 s); wait-start-to-final-launch 211106.576 s (~58 h 39 m 27 s).
  Queue-once held; launch-once, prompt-delivery, and <=5 min targets failed
  (owner `issue-84c584957e65`, `issue-07fe45ff3966`).
- Systemic queue state at review: 86 queued requests, 86/86
  wait_reason=`build_in_progress:batch_build_pending`, oldest
  `wake-dc08e9296dd1` created 2026-12-15T17:09:13.368Z; `.dev/state.json`
  batch_pending=true, batch_started_utc=2026-12-15T15:36:54.794Z,
  batch_generation=54, active_batch=null, game_build.status=idle,
  build_status=published_stale. Owner `issue-07fe45ff3966` (unowned, new).
- Evidence-gap review: `brain_check.build_resource_gaps` listed the same three
  keys already appended to `issue-136d4553ff92` at 2026-12-18T01:20:46.927Z
  (wake-2f985804b202): `game-dll-20261218T003611611234Z-7469bc`,
  `...T002543757989Z-8b772f`, `...T002255781660Z-61bbed`; verified present and
  not duplicated. All three captured with errors=[] and unavailable
  matched_prebuild_resource_baseline, host_commit_charge_and_limit,
  journal_aligned_live_mode_workload_and_frame_tick_metrics; missing samples
  are unknown, not zero. Waited-on attempt `0af3da` timing/resource sidecars are
  pruned (no 2026-12-15 build-timings remain), so its resource sample is
  unknown; no host-pressure cause inferred.
- User context: 2 linked messages (`ctx-734b216dc0e9`, `ctx-6e1dcec88a08`) are
  duplicate deliveries of this same wake prompt (same quote_hash
  `b810148f...`), not two distinct user requirements.

## Decision record

- Problem: over-budget wait `game-dll-build:2026-12-15T16:55:32.179Z`
  produced `issue-81e30d001c81`; review had to determine whether the wait was
  real and whether record/wake/journal evidence satisfied acceptance.
- Options considered: (a) implement wait-identity, reason, budget, dispatch, or
  stale-batch_pending/daemon fixes in this activation, (b) append a read-only
  review and occurrence/evidence entries to the existing owner issues. Option
  (a) was rejected because the wake task is review-only, each defect already has
  an owning issue, and shared edits require separate claim/build rules; option
  (b) was chosen and executed.
- Why this option: the wait was a genuine 60 s trigger during an active
  successful DLL build that published ~4 s after trigger (64.32 s
  building-to-finished vs 120 s expected); the per-wait issue and single queued
  wake exist; the recurring record/dispatch/queue defects are already owned and
  the pruned journal/postmortem are recorded as unknowns, not inferred.
  Falsifiable check: a later wait whose evidence carries the in-flight attempt
  id and a readable reason, whose budget derives from the approved note, whose
  reviewer wake launches once promptly (<=5 min), whose wait journal survives,
  and whose queued wake drains once stale `batch_pending` is cleared, would
  disprove these recurrence/retention findings.
- Durable design decisions belong in the owning specs/issues; this review added
  only append-only evidence entries and did not change shared policy.

## Evidence

- `python devscripts/agent-coord.py issue review issue-81e30d001c81 --verdict
  confirmed-with-open-defects --agent build-wait-reviewer` (review 1230,
  2026-12-18T03:47:08.076Z); duplicate-session review 1229
  (`confirmed-delayed-duplicate-wake`, 03:46:32.662Z).
- `issue suggest` occurrence evidence to `issue-6e08d89b55e3`,
  `issue-9a4503f6ed68`, `issue-84c584957e65`, `issue-07fe45ff3966` (the latter
  two also received duplicate-session occurrences at 03:46:54Z).
- `.dev/agent-coord/events.jsonl` seq 61316-61331, 61327
- `.dev/agent-wake/events.jsonl`, `.dev/agent-wake/requests/wake-81b0811ebd8d.json`,
  `.dev/agent-wake/logs/2026-12-15T16-56-33.083Z-build-wait-reviewer.log`
- `.dev/dev-loop-console.log` lines 1176032, 1176046, 1176060, 1176746,
  1176760, 1176774
- `docs/handoffs/build-request-failure-forensics.jsonl` line 801 / `.csv` line
  802; `.dev/state.json`; `.dev/agent-wake/requests/*.json` census (86 queued)
- `logs/2026-12-15/20261215_154124/run.json` (journal absent)
- `docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md`
  lines 10516-10518 (gap_keys already recorded)

## Changed files and reverse steps

- `docs/issues/build-friction/20261215-wait-over-budget-game-dll-build-at-game-build-issue-81e30d001c81.md`:
  appended one review (1230); reverse by deleting the appended review.
- `docs/issues/tech-debt/20261122-wait-issue-reason-field-stores-raw-truncated-wor-issue-6e08d89b55e3.md`:
  appended one occurrence; reverse by deleting the appended entry.
- `docs/issues/improvement/20261120-automatic-over-budget-wait-issues-and-proof-firs-issue-9a4503f6ed68.md`:
  appended one occurrence; reverse by deleting the appended entry.
- `docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md`:
  appended one occurrence (duplicate-session occurrence also present); reverse by
  deleting this appended entry only.
- `docs/issues/build-friction/20261217-fix-agent-wake-queue-file-races-duplicate-daemon-issue-07fe45ff3966.md`:
  appended one occurrence (duplicate-session occurrence also present); reverse by
  deleting this appended entry only.
- `docs/changelog/2026-12-18/20261218_0348-build-wait-review-issue-81e30d001c81.md`:
  this changelog; reverse by deleting this file.

## Not proven

Build timing, wake and queue evidence are not behavior proof. Fixes for the
truncated reason, stale wait identity/flat 60 s budget, late/multi-launch wake
dispatch, stale `batch_pending` admission, duplicate daemon queue-file races,
and journal/postmortem retention remain recommendations on their owning issues;
no source or runtime behavior was changed or proven in this activation.
