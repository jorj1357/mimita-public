# issue-60f01796d952: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (not-wedged-policy-miscalibrated)

### 2026-11-22T04:10:25.869Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Review of wait game-dll-build:2026-11-22T03:51:48.191Z (elapsed 60.244s, budget 60.0s).

VERDICT: not-wedged / policy miscalibrated. The trip fired while the build was actively advancing through changed_source_preflight; compile and link were still ahead. The same attempt then completed successfully. Same root cause already analyzed on sibling issue-6bcfb6252dfa / issue-0968dd48e9d8; this entry records this occurrence's exact evidence instead of a new issue.

EVIDENCE (run 20261122_011031, logs/2026-11-22/20261122_011031/dev-loop/events.jsonl; .dev/build-timings/game-dll-20261122T035148464587Z-d1c3a1.json + .jsonl):
- dev-loop.wait.over_budget at 03:52:52.753Z (events line 528): wait_id game-dll-build:2026-11-22T03:51:48.191Z, elapsed_seconds 60.244 >= budget 60.0, build_id 2026-11-22T02:37:06.972018Z, recorded generation 448, source_generation 9, request_ids [auto-9], reason revision 0057ca8d sources=642 jobs=10. Exactly one reviewer wake queued (wake-2eac4cef15e2, events line 527) and issue-60f01796d952 created=true.
- The wait maps to attempt game-dll-20261122T035148464587Z-d1c3a1: build.started 03:51:48.498Z, source_generation 9, request auto-9, revision 0057ca8d (identical to the wait reason). Changed path was src/main-systems.cpp.
- At trip time the build was not stalled: pre-worker stages were codegen resident_state 0.83s, codegen packet_registry 2.33s, manifest_snapshot 4.82s, manifest_validation 0.30s, source_snapshot 17.66s; dev-loop.game-build.started (worker start) at 03:52:21.727Z. The trip landed ~30s into the 156.0s changed_source_preflight phase; compile (76.0s) and link (51.2s) had not yet begun.
- Outcome: success. Generation 449 published/ready, total_seconds 331.288, worker_total_seconds 295.368. Phases: changed_source_preflight 156.02s (dominated by preflight compile of src/main-systems.cpp at 154.93s), compile 76.05s (largest single TU npc.cpp 75.17s), link 51.19s (665 args, 642 inputs, 480,188,431 B), publish 3.60s, object_cache_scan 6.43s; 13 TUs compiled, 629 skipped.
- Every stage produced forward progress; no hang, crash, or no-op.

CAUSE OF THE RECURRING FRICTION: dev-loop.py WAIT_ISSUE_SECONDS = 60 (dev-loop.py:109-110) is applied to game-dll-build from attempt/game_build start (dev-loop.py:3520-3536), so the timer counts pre-worker codegen + manifest + source snapshot and the long changed_source_preflight. This attempt's 156s preflight alone is ~2.6x the budget, so healthy whole-game DLL builds structurally trip an identical issue and reviewer wake. Roughly 40 sibling wait issues now exist.

MINOR EVIDENCE ACCURACY ISSUE: the recorded evidence has generation=448, but attempt d1c3a1 produced generation 449; self.game_build_generation retains the prior published generation at trip time. source_generation=9 is correct for the request.

SEPARATE DEFECT (not this wait): the later generation 450 attempt failed with 'codegen check failed: packet_registry_codegen.py' (dev-loop --status). That is a distinct build failure, not the cause of this earlier preflight wait; triage separately.

RECOMMENDATION (human approval needed; no source edited here): start the game-dll-build wait clock at dev-loop.game-build.started instead of attempt start, gate issue creation on absence of forward progress (no new stage/file event within N seconds), and/or give game-dll-build a measured-p95 budget. Natural owner: issue-136d4553ff92 (account for every DLL build stage). No files claimed.

## Context

### 2026-11-22T04:10:46.351Z — build-wait-reviewer

related_build: game-dll-20261122T035148464587Z-d1c3a1
related_run: 20261122_011031

## Scheduled independent review

### 2026-12-04T14:59:25.801Z — rl-physics-plan

A bounded independent review was queued as wake wake-eb8a8272fd53 after 1288 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (confirmed-recurrence-policy-miscalibrated)

### 2026-12-04T15:04:18.614Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review by issue-review-sweeper (wake-eb8a8272fd53), read-only, 2026-12-04. No source edit, no build, no test run, no fix or closure claimed. Prior text preserved.

OBSERVED FACTS
1. Readiness/brief: ready=true (score 10/10, no missing fields), state in_review, unowned, priority high. This is an observability/build-friction record, not a behavior claim; acceptance = issue carries wait_id/stage/reason/elapsed/build-run IDs plus exactly one reviewer wake per occurrence.
2. Original-occurrence artifacts are gone: `logs/2026-11-22` does not exist and `.dev/build-timings/game-dll-20261122T035148464587Z-d1c3a1.{json,jsonl}` no longer exist (journals/timings pruned). The raw `dev-loop.wait.over_budget` / reviewer-wake journal lines for run 20261122_011031 therefore cannot be independently re-read now. A missing sample is unknown, not zero.
3. Surviving durable artifact confirms exactly one wake for this wait_id: `.dev/agent-wake/requests/wake-2eac4cef15e2.json` has issue=issue-60f01796d952, created_utc 2026-11-22T03:52:50.338Z (~1.9s after the 60.244s wait tripped), agent build-wait-reviewer; claimed/launched 2026-11-22T04:04:25Z; attempts=2, status failed with "adapter process exited; reconciled by scheduler". This is one wake request retried by the scheduler, not a second wake. The prior review (review id 112, 2026-11-22T04:10:25Z) did complete, so the retry produced the review; the wait_id and reviewer plumbing held for this occurrence.
4. Current source still contains the root cause. `devscripts/dev-loop.py:114-115` `WAIT_ISSUE_SECONDS = max(10, MIMITA_WAIT_ISSUE_SECONDS or 60)` is a single flat budget. The game-dll branch at `devscripts/dev-loop.py:3907-3923` computes `elapsed = _utc_age_seconds(self.game_build_started_utc)` and mints `wait_id game-dll-build:<game_build_started_utc>`; `game_build_started_utc` is set in `start_game_build_worker` at `devscripts/dev-loop.py:3183-3184`, i.e. at attempt/worker start, before the long preflight/compile/link phases. Nothing couples this budget to the build note's `--expected-seconds` (rg found no expected-seconds use in `build_friction.py` or this wait path).
5. The friction recurs today, ~12 days later, under sibling `issue-627a6399be06`: same title/class, elapsed 60.803s, started_utc 2026-12-04T05:23:50.001Z, generation 1025 (attempt built 1026), source_generation 84. Its build-timings show attempt `game-dll-20261204T052350069991Z-513643` succeeded: total 291.241s, compile 236.396s, under a 480s build-note budget. The flat 60s budget fired while the build was progressing and ~4.9x earlier than the attempt's declared expectation. `build-wait-reviewer` already reviewed that occurrence (review 821, 2026-12-04T15:00:21Z, verdict confirmed-recurrence) and measured 371 issues titled "Wait over budget: game-dll-build at game_build" in the coordinator DB.

INFERENCE / UNCERTAINTY
- High confidence: this 2026-11-22 occurrence is the same not-wedged / policy-miscalibrated pattern the first reviewer described; the policy is unchanged in current source; the "one issue + one wake per wait_id" plumbing held for this occurrence (durable wake request).
- Cannot independently re-confirm from the raw journal the exact preflight/compile split or the recorded generation=448-vs-449 identity defect for THIS occurrence because the artifacts are pruned. Those remain the prior review's claims, consistent with (not re-proven by) this sweep.
- The stale-generation / truncated-reason / wrong-build_id identity defects are reproduced with fresh artifacts on `issue-627a6399be06`; they are not new to this issue.

CONTRARY EVIDENCE
- The mechanism acceptance for this occurrence appears satisfied: the issue exists with the required fields, the wait_id in evidence matches, and exactly one durable wake request exists. This is not an inert-hook bug.
- The waiting build was healthy and completed successfully; no evidence of a hang, deadlock, or no-op loop is attributable to this occurrence.

NEXT DISCRIMINATING CHECK (not a new issue)
- No further check is warranted on this 2026-11-22 occurrence itself; its raw journal is unrecoverable and its surviving claims are already consistent. The discriminating check belongs to the improvement owner: over a fixed window, join the coordinator's "Wait over budget: game-dll-build" issue/wake creations to `.dev/build-timings` and each build note's `--expected-seconds`. Prediction if the policy-miscalibration diagnosis is right: the large majority of over-budget creations correspond to attempts whose measured total is at or under their declared expected-seconds or still producing progress events. Then derive the budget from expected-seconds (or suppress while forward progress continues) and re-measure duplicate-issue creations per successful build.
- Owner: build-coordinator / wake-proof-wait (umbrella `issue-136d4553ff92` and improvement `issue-9a4503f6ed68`). No files claimed by this reviewer.

CONFIDENCE: High on recurrence, policy cause, and exactly-once plumbing; Medium on any precise new budget formula (owner design).
