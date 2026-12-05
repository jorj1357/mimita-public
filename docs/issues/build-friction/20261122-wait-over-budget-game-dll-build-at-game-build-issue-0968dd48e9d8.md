# issue-0968dd48e9d8: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (not-wedged-policy-miscalibrated)

### 2026-11-22T04:06:29.364Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer

Review of wait game-dll-build:2026-11-22T03:45:09.661Z (elapsed 66.172s, budget 60.0s).

VERDICT: not-wedged / policy miscalibrated. The whole 66s elapsed BEFORE the compiler even started; this is pre-worker build setup crossing a flat 60s budget, not a stalled wait. The build then completed successfully. Same structural root cause already analyzed on sibling issue-6bcfb6252dfa; this entry records this occurrence exact evidence instead of a new issue.

EVIDENCE (run 20261122_011031, logs/2026-11-22/20261122_011031/dev-loop/events.jsonl; .dev/build-timings/game-dll-20261122T034509935980Z-c4495d.json):
- dev-loop.wait.over_budget (events line 498): wait_id game-dll-build:2026-11-22T03:45:09.661Z, elapsed_seconds 66.172 >= budget 60.0, request_ids [auto-8], changed src/npc/npc.cpp.
- Started_utc 03:45:09.661Z; dev-loop.game-build.started did not fire until 03:46:16.810Z (events line 495). Therefore the entire measured wait was pre-worker setup, with compile and link entirely ahead of it.
- Pre-worker stages (events lines 484-494): codegen:resident_state_codegen 0.87s, codegen:packet_registry_codegen 3.69s, manifest_snapshot 11.65s, manifest_validation 0.04s, source_snapshot 35.40s (03:45:28.967Z -> 03:46:04.802Z); about 55s of stages plus handoffs equals the 66.172s trip.
- Attempt c4495d succeeded: generation 448 published/ready at 03:48:59.457Z, status ok, total_seconds 229.247, worker_total_seconds 160.163. Phases: changed_source_preflight 87.27s, compile 121.33s (max single TU npc.cpp 87.13s), link 27.89s, object_cache_scan 3.39s, publish 5.45s.
- Every stage produced forward progress; no hang, crash, or no-op.

CAUSE OF THE RECURRING FRICTION: dev-loop.py WAIT_ISSUE_SECONDS = 60 (dev-loop.py:109-110) is applied to game-dll-build from game_build_started_utc (dev-loop.py:3520-3536), which counts pre-worker codegen + manifest/source snapshot before compilation. For a 642-TU whole-game DLL the setup alone can exceed 60s (this occurrence: 66s before worker start), so healthy builds structurally trip an identical build-friction issue and reviewer wake. Observed sibling issues now number roughly 40.

MINOR EVIDENCE ACCURACY ISSUE: the recorded evidence has generation=447, but attempt c4495d produced generation 448. self.game_build_generation retains the prior published generation at trip time; source_generation=8 is correct for the request. Same lag noted on issue-a59a0058df76.

RECOMMENDATION (human approval needed; no source edited here): either start the wait clock at dev-loop.game-build.started (worker start) instead of attempt start, gate issue creation on absence of forward progress (no new stage/file event within N seconds), and/or give game-dll-build a measured-p95 budget. Natural owner: issue-136d4553ff92 (account for every DLL build stage). Canonical sibling analysis: issue-6bcfb6252dfa. No files claimed.

## Context

### 2026-11-22T04:09:48.303Z — build-wait-reviewer

related_build: game-dll-20261122T034509935980Z-c4495d
related_run: 20261122_011031

## Scheduled independent review

### 2026-12-04T05:53:36.137Z — rl-playtest-20261204

A bounded independent review was queued as wake wake-d5b57b182053 after 1280 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-04T14:43:05.076Z — codex-rl-physics-report

A bounded independent review was queued as wake wake-2b196ce113af after 1282 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (reconfirmed-policy-miscalibrated-duplicate-generating)

### 2026-12-04T14:52:30.225Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Reviewer: issue-review-sweeper (independent sweep, 2026-12-04T14:4xZ)

VERDICT: reconfirmed / still policy-miscalibrated and now demonstrably duplicate-generating. The original build-wait-reviewer analysis (review id 110) is correct in mechanism and remains unaddressed in the checked-out tree. This is a bounded independent review; no source edited, no build started, no fix claimed.

OBSERVED FACTS
1. Issue state: readiness=ready (score 10, no missing fields), state=in_review, owner=(unowned), proof records=[] (agent-coord proof list empty). Exactly one prior review, id 110 dated 2026-11-22T04:06:29Z, verdict not-wedged-policy-miscalibrated.
2. Current code still counts the whole build. dev-loop.py:3184 sets `self.game_build_started_utc = utc_now()` at attempt start (before the worker snapshot/compile). dev-loop.py:3907-3923 emits a `game-dll-build` wait when `game_build_status == "building"` and `self._utc_age_seconds(self.game_build_started_utc) >= WAIT_ISSUE_SECONDS`; WAIT_ISSUE_SECONDS=60 default at dev-loop.py:114-115. check_wait_budget() is called every main-loop iteration (dev-loop.py:6143) while the game_build_worker runs. There is no forward-progress gate and no per-kind budget.
3. Recurrence is confirmed by durable issue records, not a single sample: `agent-coord issue list --kind build-friction` returns 100 issues; 80 of them have the exact title "Wait over budget: game-dll-build at game_build", and 81 build-friction issues were created after 2026-11-22T04:00Z (i.e., after review 110). The prior review already counted "roughly 40" siblings on 2026-11-22; the count has roughly doubled.
4. The newest duplicate is issue-627a6399be06, created 2026-12-04T05:24:50Z for wait_id `game-dll-build:2026-12-04T05:23:50.001Z`, source_generation=84, build-request-1181566dd724. That wait_id matches attempt game-dll-20261204T052350069991Z-513643 (started_utc 2026-12-04T05:23:50.070Z), which SUCCEEDED and published generation 1026 ready at 2026-12-04T05:28:41Z (.dev/build-timings/game-dll-20261204T052350069991Z-513643.json). So the flagged wait was a healthy, forward-progressing build, not a wedge.
5. Worker time alone exceeds the budget. Recent whole-game attempts (.dev/build-timings): total_seconds 181.379 / 291.241 / 295.537 / 312.484 with worker_total_seconds 168.257 / 279.786 / 284.420 / 291.062. Even the fastest recent attempt (181s total / 168s worker) is ~2.8x the 60s budget. The chosen gen-1026 attempt spent 236.4s in compile alone (slowest TU src/vehicles/vehicle-system.cpp 81.058s), link 3.935s, validation 27.701s.

INFERENCE / UNCERTAINTY
- Inference: because the clock starts at attempt start and every normal whole-game build now runs >60s, one duplicate "game-dll-build at game_build" issue is created per whole-game build, independent of pre-worker snapshot cost. This is the direct cause of the 80-issue population.
- The prior review's specific claim that "the entire 66s was pre-worker setup" was true for the 2026-11-22 occurrence, but it is no longer the dominant mechanism: today's worker/compile time by itself is far above 60s, so moving the clock to worker start would NOT fix recurrence; a per-kind/forward-progress budget would.
- Uncertainty: I did not count unique wait_ids across pruned run journals (journals are pruned); the issue records are the durable count. I cannot rule out an unmerged branch change; the currently checked-out dev-loop.py shows the old policy.
- No proof claim: proof list for this issue is empty; the wait-event/issue/wake artifacts exist as issue data but there is no recorded proof task.

CONTRARY EVIDENCE
- The issue's own stated acceptance is technically satisfied: this record carries wait_id, stage, reason, elapsed, build_id/source_generation, and a reviewer wake is queued for this sweep. So the wait->issue->wake mechanism is functioning as written; the defect is calibration/dedup, not a broken wake path.
- The latest dev-loop run (logs/2026-12-04/20261204_143456/dev-loop/events.jsonl) has 0 `dev-loop.wait.over_budget` events; the churn only occurs on runs that perform a whole-game build, so it is not continuous background noise.

NEXT DISCRIMINATING CHECK (smallest)
- Recommend: measure p50/p95 whole-game elapsed and per-kind worker time over the last ~20 completed attempts in .dev/build-timings, then set the game-dll-build budget from p95 (or gate on absence of a new stage/file progress event for N seconds). Experiment: make that one change; run one healthy whole-game build and confirm 0 new "Wait over budget: game-dll-build at game_build" issues; then force a synthetic stall past the budget and confirm exactly one issue plus one reviewer wake. Measurable target: duplicate issues per healthy build 1.0 -> 0.0, real-stall detection preserved at 1.0. Natural owner remains issue-136d4553ff92; canonical sibling analysis issue-6bcfb6252dfa. No files claimed.
