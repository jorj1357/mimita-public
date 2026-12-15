# Build-wait review: issue-a62a7ec8e306

## Date

2026-12-15

## Agent

`build-wait-reviewer`

## Session

- Wake: `wake-ec1f08d7a4c1` (queued 2026-12-15T03:12:13.866Z, request recorded
  session `ses_d871859baffe13bNZaxdheRh2p`; work session `work-d1ea8af4173c`).
- Work: bounded read-only review of `issue-a62a7ec8e306` (`game-dll-build` at
  `game_build`, elapsed `60.879s` vs a `60.0s` budget, wait_id
  `game-dll-build:2026-12-15T03:11:11.580Z`).
- Concurrent-session confirmation: review 1179 was written by concurrent OpenCode
  session `ses_d871859c6ffeJH5nuJt1YgO6sq`; this session
  `ses_d871859baffe13bNZaxdheRh2p` independently reproduced the same build, wake,
  journal and issue evidence and agrees with verdict `confirmed-with-open-defects`.
  Both sessions appear in
  `.dev/agent-wake/logs/2026-12-15T03-12-13.860Z-build-wait-reviewer.log`
  (started 08:57:22.962Z and 08:57:49.861Z) while only one wake.session/opened
  exists for `wake-ec1f08d7a4c1`. This session appended no duplicate review or
  occurrences; it appended one clarification suggestion to
  `issue-a62a7ec8e306` correcting `coord.issue.opened` seq from 60093 to 60099.

## Summary

No source or config edits, no build or test started, no fix or closure claimed.
The wait was a real 60 s budget trigger during a 698.289 s whole-game DLL build
that failed in compile (47 TUs compiled, 1 failed, 45 cancelled; no generation
published). The builder was progressing, not stalled; a single-worker queue
waited 671.786 s before reaching the doomed TU and reporting the compile error.

- Waited-on attempt `game-dll-20261215T031111916764Z-c22993` (request
  `build-request-1fd7813a27ca`, agent presentation, issue `issue-30da01e20757`,
  kind integration, expected_seconds 600, why "Fix presentation compile error
  and verify approved presentation implementation", approved `auto:peers_idle`
  03:11:05.325Z, queued 03:11:11.578Z, building 03:11:11.654Z) started
  03:11:11.916Z and completed 03:22:50.205Z, total `698.289s`, worker `693.808s`,
  success false, failed_phase compile, worker_error "compile failed: 1 file(s)
  in 681.916s", no publish. Revision
  `8f78335fefee128d73a1b05afab35b1f1c435c2c1a987dc6c07372188ef9d746`,
  source_generation 11. Actual duration exceeded the request's 600 s
  expected_seconds by 98.289 s.
- At the estimated 03:12:12.459Z trigger the build was in compile (phase elapsed
  15.982 s to 697.976 s): compiled before trigger were module identity provider
  (03:11:29.539Z, 1.392 s), `src/audio/audio-map.cpp` (03:11:40.461Z, 10.682 s)
  and `src/engine/engine-tick-ui-overlays.cpp` (03:12:03.305Z, 22.826 s,
  queue_wait 10.686 s); 44 more TUs completed through
  `src/network/server-npcs.cpp` (03:22:41.560Z). Genuine progress, not stalled.
- First failure divergence: `src/network/server-packet-chat.cpp` was submitted
  03:11:29.768Z, waited 671.786 s, started 03:22:41.554Z, and failed 03:22:49.421Z
  after 7.859 s: line 816 no matching function for call to
  `to_string(const std::string&)` in `applyTrainingAction`
  (`std::to_string(nearest->id)`). Current source line 816 no longer has that
  call; observation only, no fix claimed. 45 TUs cancelled; `build.failed`
  elapsed 698,189 ms.
- Cache/worker: compiled 47, failed 1, cancelled 45, skipped 656; jobs=1
  (`memory_aware_jobs`, then `host_saturated_aggressive_jobs`); slowest compiles
  `server-gamemode.cpp` 33.65 s, `engine-tick-ui.cpp` 33.37 s,
  `map-config.cpp` 31.8 s, `luau-script-host.cpp` 27.954 s,
  `map-editor.cpp` 25.184 s; max queue_wait 671.786 s on the failed TU.
  changed_paths `[src/audio/audio-map.h]`; 92 cache invalidation records.
- Postmortem: why_missing=true, why empty, notes [], expected_seconds 0.0,
  derived budget class over-5x (8.0 s, overrun 690.289 s); suggestions flag
  missing `--why`, unmeasured header fanout, compile dominance 681.9 s,
  resource pressure peak host CPU 100.0% / min free 761 MB, and max per-TU queue
  wait 671.8 s. Observed metadata mismatch: attempt/postmortem generation 1268
  and dll `build\game\generation-1268\game-g1268.dll` while TU progress records
  carry generation 1271; no generation published, cause unknown.
- Resource sidecar: 688 samples @1 s over 698.284 s, errors=[]; mean host CPU
  78.618%, peak 100.0%, minimum available memory 797,581,312 B (~760.6 MiB);
  unavailable `matched_prebuild_resource_baseline`,
  `host_commit_charge_and_limit`,
  `journal_aligned_live_mode_workload_and_frame_tick_metrics`;
  runtime_alignment `unavailable` (fresh server/client journal evidence not
  matched). Association only, not causation; missing samples are unknown, not
  zero.
- Acceptance: wait_id/stage/reason/elapsed/request id/source_generation and
  evidence present; readiness ready score 10 missing []; exactly one issue for
  this wait_id (coord DB query, 1 match); exactly one reviewer wake queued
  (`wake-ec1f08d7a4c1`, `wake.queued` 03:12:13.866Z, one request file). Build/run
  identity partial: `evidence.build_id` is the stale runtime EXE artifact id
  `2026-12-14T02:38:11.339880Z` from
  `logs/2026-12-14/20261214_192338/run.json` and
  `logs/2026-12-15/20261215_021708/run.json`, not the DLL attempt;
  `evidence.generation` is null; attempt id absent from evidence
  (`issue-9a4503f6ed68`).
- `evidence.reason` is an unreadable 240-char mid-JSON tail byte-equal to
  line.rstrip()[-240:] of
  `.dev/build-timings/game-dll-20261215T031111916764Z-c22993.jsonl` line 908
  (`translation_unit.completed`, `src/engine/engine-tick-ui-overlays.cpp`,
  03:12:03.305Z), captured ~9.15 s before the trigger (`issue-6e08d89b55e3`).
- Dev-loop wait journal events missing: scanned 116 `events*.jsonl` under
  `logs/`: 0 hits for the wait_id or issue id. Positive control:
  `logs/2026-12-15/20261215_034100/dev-loop/events.jsonl` line 62
  `dev-loop.wait.over_budget` for
  `game-dll-build:2026-12-15T03:44:19.986Z`. `logs/2026-12-15` has 32 run
  directories starting 20261215_011315_lab-human and no 03:11/03:12 dev-loop
  directory (`issue-6e2d7b91e7d9`).
- Reviewer wake dispatch: 87 `wake.deferred` from 03:12:15.426Z to
  08:47:13.821Z (45 batch_build_pending, 19 game_dll_building, 16 wake_quota,
  7 batch_build_active); 185 `wake.daemon.error` across 6 daemon PIDs from
  03:14:09.118Z to 08:52:56.716Z (WinError 5 119, Errno 13 35, WinError 32 30,
  WinError 2 1); 3 overrides (08:46:22.048Z ram:1788mb; 08:52:56.592Z and
  08:52:56.595Z ram:2220mb); 3 `wake.claimed` (codex 08:46:22.088Z, opencode
  08:52:56.611Z and 08:52:56.613Z); 2 `wake.launched` (codex pid 16612
  08:46:22.157Z; opencode pid 34008 08:52:56.717Z); 2 `wake.retry(opencode)`;
  session opened 08:52:59.629Z. Queue-to-first-launch 20,048.282 s (~5 h 34 m
  8 s); queue-to-final-launch 20,442.851 s (~5 h 40 m 43 s). Queue-once held;
  launch-once failed (`issue-84c584957e65`).
- `why_missing=true` recurrence also appended to `issue-77aebc00bf8d`. No
  duplicate wait issue created; sibling wait issues are separate wait_ids.
- `brain_check.build_resource_gaps` listed the same three gap_keys already
  recorded on `issue-b9edd402e658`; checked and not duplicated. The waited
  build's resource sidecar has the same unavailable fields, stated as unknown.
- User context: 2 linked messages (`ctx-174928bbd2b1`,
  `ctx-2e392d6da0c8`) are the same wake prompt; no user requirement is being
  asked to repeat.

## Decision record

- Problem: over-budget wait `game-dll-build:2026-12-15T03:11:11.580Z` produced
  `issue-a62a7ec8e306`; review had to determine whether the wait was real and
  whether record/wake/journal evidence satisfied acceptance.
- Options considered: (a) implement wait-identity, reason, journal, or dispatch
  fixes in this activation, (b) append a read-only review and occurrence
  evidence to existing owner issues and leave policy decisions to their owners.
  Option (a) was rejected because the wake task is review-only, each defect
  already has an owning issue, and shared edits need separate claim/build rules;
  option (b) was chosen and executed.
- Why: the wait was a genuine 60 s trigger during a 698.289 s failed build whose
  request expected 600 s; the single-worker queue delayed discovery of the
  failed TU until 03:22:49Z, and no new root cause was found beyond the already
  tracked journal, reason, identity/budget-policy, missing-why, and dispatch
  defects. Falsifiable check: a later wait whose issue evidence carries the real
  in-flight attempt id and generation, whose `dev-loop.wait.over_budget` event
  appears in the active journal, whose `reason` is readable, and whose reviewer
  wake launches once promptly would disprove these recurrence claims.

## Evidence

- `python devscripts/agent-coord.py issue review issue-a62a7ec8e306 --verdict
  confirmed-with-open-defects`
- Occurrence evidence appended to `issue-84c584957e65`,
  `issue-6e08d89b55e3`, `issue-6e2d7b91e7d9`, `issue-9a4503f6ed68`,
  `issue-77aebc00bf8d`.
- `.dev/build-timings/game-dll-20261215T031111916764Z-c22993.json`, `.jsonl`,
  `.resource.json`, `.resource.jsonl`
- `.dev/agent-wake/events.jsonl`,
  `.dev/agent-wake/requests/wake-ec1f08d7a4c1.json`
- `logs/2026-12-14/20261214_192338/run.json`;
  `logs/2026-12-15/20261215_021708/run.json`;
  `logs/2026-12-15/20261215_034100/dev-loop/events.jsonl` (positive control)
- Coordination DB `build_requests` / `build_approvals` / `events` for
  `build-request-1fd7813a27ca`

## Changed files and reverse steps

- `docs/issues/build-friction/20261215-wait-over-budget-game-dll-build-at-game-build-issue-a62a7ec8e306.md`: appended one review and one concurrent-session clarification suggestion; reverse by deleting the appended review and suggestion.
- `docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md`: appended one occurrence; reverse by deleting the appended entry.
- `docs/issues/tech-debt/20261122-wait-issue-reason-field-stores-raw-truncated-wor-issue-6e08d89b55e3.md`: appended one occurrence; reverse by deleting the appended entry.
- `docs/issues/bug/20261122-root-dev-loop-drops-runtime-journal-events-wait--issue-6e2d7b91e7d9.md`: appended one occurrence; reverse by deleting the appended entry.
- `docs/issues/improvement/20261120-automatic-over-budget-wait-issues-and-proof-firs-issue-9a4503f6ed68.md`: appended one occurrence; reverse by deleting the appended entry.
- `docs/issues/build-friction/20261203-game-dll-build-published-without-the-queued-npc--issue-77aebc00bf8d.md`: appended one occurrence; reverse by deleting the appended entry.
- `docs/changelog/2026-12-15/20261215_0900-build-wait-review-issue-a62a7ec8e306.md`: this changelog; reverse by deleting this file.

## Not proven

Build timing and dispatch evidence are not behavior proof. Fixes for the stale
wait identity, raw-truncated reason, missing wait journal events, flat 60 s
budget policy, missing build-note attachment, and late/duplicate wake dispatch
remain recommendations on their owning issues; no runtime behavior is claimed
and no code was edited in this activation.
