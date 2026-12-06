# issue-bc702cf64511: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed)

### 2026-12-06T20:20:07.018Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer (wake-fcdcd959085c), 2026-12-06T20:18Z. Scope: this issue only.

OBSERVED (direct)
1. The wait is real and exactly recorded. logs/2026-12-06/20261206_190303/dev-loop/events.jsonl line 948: `dev-loop.wait.over_budget` at 19:56:54.655Z, wait_id `game-dll-build:2026-12-06T19:55:32.847Z`, kind game-dll-build, stage game_build, elapsed 61.034s, budget 60.0s, request_ids `[build-request-64239d8b1bd4]`, source_generation 7, build_id `2026-12-06T19:03:00.569282Z`, generation null, created=true. Issue created 19:56:34.063Z.
2. Exactly one reviewer wake is recorded for this wait_id: `dev-loop.wait.reviewer-wake` at 19:56:54.654Z (line 947). No other over_budget/reviewer-wake event in the journal matches this wait_id.
3. No duplicate issue: `_wait_issue` (devscripts/build_friction.py:132) dedupes by evidence.wait_id in the durable store, and the dev-loop skips a wait_id already in `reported_wait_ids`. No other docs/issues file contains this wait_id.
4. Issue context is complete: `issue readiness` = ready, missing [], score 10. wait_id, stage, reason, elapsed, build_id, request_ids and evidence JSON are present. generation is null because nothing had published at 61s; no run_id is part of the wait schema.
5. Terminal outcome of the waited-on build (not in the issue record, which stops at the 61s snapshot): attempt `game-dll-20261206T195533094784Z-498771` (request build-request-64239d8b1bd4, revision c25152eba10e) ran 613.0s (postmortem: compile 578.151s, link 6.437s, object_scan 21.686s, queue_wait_max 518.609s; 73 compiled / 658 cache-skipped of 730 sources) and failed at link at 20:05:45Z:
   `ld.lld: error: undefined symbol: MimitaTelemetry::npcTelemetryConfig()` referenced by src/network/server-npcs.cpp:2464
   `ld.lld: error: undefined symbol: MimitaTelemetry::journalEventTypeStats()` referenced by src/network/server-npcs.cpp:2732
   `collect2.exe: error: ld returned 1 exit status`
   The build note expected 180s; the attempt was over-2x (+433s).
6. Wake delivery was delayed: wake-fcdcd959085c created 19:56:35.022Z, first claimed/launched with adapter `codex` at 19:56:54.5Z, retried 20:03:58.502Z ("previous adapter process exited; trying fallback"), then claimed/launched with adapter `opencode` at 20:11:24.0Z (request record attempts=2). This review started 14m49s after the wait was recorded; the codex attempt delivered no review.

INFERENCE / UNCERTAINTY
- The 60s budget fired at ~10% of the attempt's 613s and below even its 180s expected time. With WAIT_ISSUE_SECONDS fixed at 60 (dev-loop.py:116), essentially every whole-game build will create one issue and one wake. This matches the spec (docs/specs/dev-loop/change-to-evidence-latency.md:122-127: one issue + one wake per wait occurrence, wait_id as dedupe key), but the default budget value is an open question (docs/specs/dev-loop/agent-build-queue.md:363).
- Scale: 440 "Wait over budget" issue docs exist; 12 are today's game-dll-build waits. Each queues a wake, and wake capacity is evidently a shared bottleneck (this one took ~15 min through a failed attempt).
- I did not verify what the codex adapter did before exiting; only that it exited without delivering a review.
- The link failure is a separate defect (resident MimitaTelemetry accessors referenced from server-npcs.cpp but not linked); it is not caused by the wait policy. issue-209f91471708 references the same build request.

CONTRARY EVIDENCE
- If the 60s budget is deliberately a "look at every long build" probe, this wait record is working as designed and the issue is informational. If game_build waits are expected under 60s, the 613s attempt (518s max queue wait) points at contention, not the budget.

NEXT DISCRIMINATING CHECK
- Compare the .dev/build-timings distribution of game_build durations (queue_wait vs compile) against 60s; if most builds are minutes, propose a stage-specific budget or explicit exemption rather than one wake per build. Separately, find why the codex adapter exited so the opencode fallback starts immediately.

PROOF STATE
- proof_expectation ("Dev-loop wait event plus the issue record and reviewer wake record") is met by items 1-2. No runtime/gameplay proof claimed. Issue left open; no source edited; no build started.
