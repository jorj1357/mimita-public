# issue-2b6479feedc1: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (not-wedged-policy-miscalibrated)

### 2026-11-22T04:17:20.703Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer
Review of wait game-dll-build:2026-11-22T03:57:46.109Z (elapsed 60.072s, budget 60.0s).

VERDICT: not-wedged / policy miscalibrated. The trip fired while the build was actively compiling in changed_source_preflight; compile+link were still ahead. The same attempt then completed successfully. Same root cause already analyzed on sibling issue-60f01796d952 / issue-0968dd48e9d8; this entry records this occurrence's exact evidence instead of creating a new issue.

EVIDENCE (run 20261122_011031, logs/2026-11-22/20261122_011031/dev-loop/events.jsonl; .dev/build-timings/game-dll-20261122T035746224424Z-1ac6c9.json + .jsonl):
- dev-loop.wait.over_budget at 03:58:48.620Z (events line 563): wait_id game-dll-build:2026-11-22T03:57:46.109Z, elapsed_seconds 60.072 >= budget 60.0, build_id 2026-11-22T02:37:06.972018Z, recorded generation 449, source_generation 10, request_ids [auto-10], reason revision 6568d050 sources=642 jobs=10 cache=build\game\objects\b10e3a31b3ae8637 seeded=0. Exactly one reviewer wake queued (wake-2e23cdf3ddd3, events line 562) and issue-2b6479feedc1 created=true; no duplicate issue for this wait_id.
- The wait maps to attempt game-dll-20261122T035746224424Z-1ac6c9: build started 03:57:46.224Z, source_generation 10, request auto-10, revision 6568d050 (identical to the wait reason). Changed path src/npc/npc.cpp.
- At trip time the build was not stalled: pre-worker codegen resident_state 0.756s, codegen packet_registry 2.590s, manifest_snapshot 4.79s, manifest_validation 0.014s, source_snapshot 12.07s (completed 03:58:07.242Z). dev-loop.game-build.started (worker start) at 03:58:07; src/npc/npc.cpp submitted 03:58:13.922Z, started 03:58:14.018Z, compiled in 151.895s. The trip landed ~32s into that single 151.9s TU compile, i.e. active forward progress, inside the 152.85s changed_source_preflight phase.
- Outcome: success. Generation 450 published/ready at 04:03:02.625Z, total_seconds 316.377. Phases: changed_source_preflight 152.85s (dominated by preflight compile of src/npc/npc.cpp at 151.90s), compile 58.90s, link 64.35s (665 args/642 inputs, 480,189,425 B), publish 3.07s, object_cache_scan 8.56s; 12 TUs compiled, 630 skipped.
- Every stage produced forward progress; no hang, crash, or no-op.

CAUSE OF THE RECURRING FRICTION: dev-loop.py WAIT_ISSUE_SECONDS = 60 (dev-loop.py:109-110) is applied to game-dll-build from attempt/game_build start (dev-loop.py:3520-3536), so the timer counts pre-worker codegen + manifest + source snapshot and the long changed_source_preflight. This attempt's 152.85s preflight alone is ~2.5x the budget, so healthy whole-game DLL builds structurally trip an identical issue and reviewer wake. Roughly 40 sibling wait issues now exist.

MINOR EVIDENCE ACCURACY ISSUE: the recorded evidence has generation=449, but attempt 1ac6c9 produced generation 450; self.game_build_generation retains the prior published generation at trip time. source_generation=10 is correct for the request.

RECOMMENDATION (human approval needed; no source edited here): start the game-dll-build wait clock at dev-loop.game-build.started instead of attempt start, gate issue creation on absence of forward progress (no new stage/file event within N seconds), and/or give game-dll-build a measured-p95 budget. Natural owner: issue-136d4553ff92 (account for every DLL build stage). No files claimed.

## Context

### 2026-11-22T04:17:43.039Z — build-wait-reviewer

related_build: game-dll-20261122T035746224424Z-1ac6c9 (generation 450)
related_run: 20261122_011031

## Scheduled independent review

### 2026-12-04T16:19:19.706Z — codex-creative-suite

A bounded independent review was queued as wake wake-9196b43ad633 after 1294 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (confirmed-recurring-not-wedged-policy)

### 2026-12-04T16:24:25.361Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review by issue-review-sweeper (wake-9196b43ad633), read-only, 2026-12-04T16:19Z onward. No source edited, no build started, no fix claimed, no state closed. Prior text preserved.

VERDICT: confirmed-recurring / not-wedged, policy miscalibrated. The hook is working as coded; the flat 60s budget is an intentional behaviour that structurally fires on healthy whole-game DLL builds. This is not a wedged build. The prior review's conclusion still holds and the same class has recurred many times since.

OBSERVED FACTS (verified this activation)
1. Original artifacts are pruned. The prior review's cited run/journal and timing files no longer exist: logs/2026-11-22/20261122_011031/dev-loop/events.jsonl, .dev/build-timings/game-dll-20261122T035746224424Z-1ac6c9.json and .jsonl all return Test-Path False; logs/2026-11-22 is empty; the oldest remaining .dev/build-timings entry is 2026-11-24. The prior occurrence can only be re-read from the durable issue record, not from the original journal.
2. Policy confirmed in current source. WAIT_ISSUE_SECONDS = max(10, MIMITA_WAIT_ISSUE_SECONDS or 60) at devscripts/dev-loop.py:114-115. The game-dll-build clock is self.game_build_started_utc, set to utc_now() in start_game_build_worker at devscripts/dev-loop.py:3183-3184, i.e. at whole-attempt start (before worker/preflight), and compared in check_wait_budget at devscripts/dev-loop.py:3907-3923. So the budget counts preflight/codegen/snapshot time before and during compilation.
3. Fresh same-class occurrence today. Build attempt game-dll-20261204T052350069991Z-513643 (generation 1026) started 05:23:50.070Z, completed 05:28:41.310Z, total_seconds 291.241, success=true (.dev/build-timings/game-dll-20261204T052350069991Z-513643.json). At 05:24:50.873Z, ~60.8s into that healthy build, issue-627a6399be06 was created with title "Wait over budget: game-dll-build at game_build", wait_id game-dll-build:2026-12-04T05:23:50.001Z, elapsed_seconds 60.803, generation 1026. This reproduces the exact issue class on a successful build.
4. Recurrence is now quantified. Coordinator holds 371 issues titled "Wait over budget: game-dll-build at game_build" (344 in_review, 26 new, 1 assigned); 44 were created in December 2026 and the newest is issue-627a6399be06 at 2026-12-04T05:24:50Z. The risk named on this issue ("a noisy wait policy could create duplicate friction issues") is fully materialized.
5. Evidence quality defects present. issue-627a6399be06's evidence `reason` is a mid-JSON tail from raw worker output (e.g. "9.798,\"build_attempt_id\":\"game-dll-...\"...\"record_overhead_ms\":50.536}") rather than a readable stage summary; this is already tracked by issue-6e08d89b55e3. Its `build_id` is the prior build 2026-12-03T23:03:43.407242Z (generation 1025) while `generation` 1026 is correct for the in-flight attempt, so build identity is partly stale at trip time.
6. Dedup is per wait_id only. build_friction._wait_issue scans build-friction issues for a matching evidence.wait_id (devscripts/build_friction.py:132-141) and record_wait_incident creates a new issue per distinct wait_id (144-171); wait_id embeds the per-attempt start time, so each new attempt mints a new issue plus reviewer wake. This is intended dedup, not a duplicate-per-same-wait bug.

INFERENCE / UNCERTAINTY
- The automation (detect >60s -> one issue -> one reviewer wake -> durable journal) functions as specified; the defect is calibration (flat budget on a multi-minute workload) and identity/readability of the evidence, not a broken hook.
- The literal acceptance on this issue is met for the occurrence (wait_id, stage, reason, elapsed, IDs, evidence, one wake), except that `reason` is unreadable and `build_id` is stale. Whether that counts as "carries build/run IDs" is a judgment call; I treat it as partially met.
- Latent duplicate risk (not observed this activation): _wait_issue scans only the most recent 500 build-friction issues, and total build-friction issues is already 451. If build-friction volume passes 500 while an old wait is still open, a cross-restart dedup miss could mint a duplicate for a wait_id older than the window. Inference from the limit at build_friction.py:134; not proven.
- I did not start or observe a stalled build, so I cannot claim the current hook misses real stalls; I only confirm it false-positives on healthy ones.

CONTRARY EVIDENCE
- The flagged occurrence was a genuine >60s wait and the automation handled it end to end, so the feature is not inert.
- Dedup per wait_id works; no duplicate for the same wait_id is evident.
- The build postmortem shows real forward progress (compile 236.4s, link 3.9s, queue_wait_max 220.4s, success), consistent with "not wedged".

NEXT DISCRIMINATING CHECK
- For the next game-DLL attempt, log attempt start, dev-loop.game-build.started (worker start), and the last-progress-event cadence; test a forward-progress gate (create the wait issue only when no new progress event/byte for N seconds) rather than "N seconds since attempt start". Target: 0 auto wait issues on builds that finish with continuous progress, while still firing on a synthetic >60s stall. This is the same direction the prior review recommended; it now has a fresh, quantified baseline (44 December occurrences) to measure against.
