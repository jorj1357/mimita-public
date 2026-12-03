# issue-a984d6d1d15d: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-wait-real; evidence-defective; recurring-wait-dedup-missing)

### 2026-12-03T19:36:07.594Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Review of issue-a984d6d1d15d (build-wait-reviewer), 2026-12-03. Read-only: no source edited, no build/run started, no fix claimed, no proof recorded.

VERDICT: Wait is real, not a false positive. The wait-once mechanism works, but the issue's evidence is defective (malformed reason, stale build_id, null generation) and this same wait class is creating one new issue per build start, which is the documented "duplicate friction issue" risk.

OBSERVED FACTS

1. One wait event, one issue, one reviewer wake for this occurrence.
   - logs/2026-12-03/20261203_190401/dev-loop/events.jsonl line 38: dev-loop.wait.over_budget at 19:04:28.015Z, wait_id game-dll-build:2026-12-03T19:03:19.185Z, elapsed_seconds 66.804, budget 60.0, issue issue-a984d6d1d15d, created:true.
   - Same journal line 37: dev-loop.wait.reviewer-wake queued:true, adapter codex.
   - .dev/agent-wake/events.jsonl: exactly one wake.queued for wake-10e7acb424f7 (19:04:26.605Z). One queued wake; launch was retried (see item 5), not re-queued.

2. The wait was genuine. The build attempt named in the wait ran far longer than 60s.
   - .dev/build-timings/game-dll-20261203T190319258851Z-24d87d.json: started 19:03:19.258Z, completed 19:09:49.988Z, total_seconds 390.729, success false, failed_phase compile.
   - src/vehicles/vehicle-system.cpp translation unit sat in queue 291.064s (queue_wait_ms 291064.493) and compiled 49.194s, then failed.

3. First actionable divergence is a compile error in the changed TU, not the wait policy.
   - build.failed errors: src/vehicles/vehicle-system.cpp:6069:46 `entity.velocity.z` where entity is `PhysicalEntity*`; :6070:43 `grounded` was not declared. Introduced by note d4193e33359c (agent rl-input-physics). No source edited here; owner should fix or the lane must be corrected.

4. Dominant measured cause of the long wait is host resource starvation, which collapsed the worker pool to one job.
   - postmortem.resource: mean host CPU 97.9%, peak 100%, minimum available memory 13.5 MB.
   - worker_metrics.jobs = 1; per-TU queue_wait_max 291.2s; compile phase 376.2s.
   - This is consistent with AGENTS gate 6: act on the largest measured cause (resource pressure/jobs) before the next build. The compile error would still fail the build, but it is not why the wait crossed 60s.

5. Reviewer wake was dispatched late (separate known issue).
   - .dev/agent-wake/events.jsonl: wake.queued 19:04:26.605Z; codex claim/launch 19:04:27.819Z/19:04:27.881Z; wake.retry to opencode 19:26:21.480Z; opencode claim/launch 19:31:09.172Z/19:31:09.202Z. ~26.7 min from queue to a working adapter launch. This is the signature tracked by issue-84c584957e65, not a second wake for this wait.

ACCEPTANCE CHECK (issue-a984d6d1d15d)
- wait_id: MET (game-dll-build:2026-12-03T19:03:19.185Z). stage: MET (game_build). elapsed: MET (66.804s, budget 60.0). reviewer wake queued exactly once: MET.
- reason: NOT MET. Value is a 240-char tail of a structured progress line, not a reason: `2969.412,"build_attempt_id":"game-dll-20261203T190319258851Z-24d87d",..."progress_write_ms":3.902,...`. Root cause: dev-loop.py:3130 sets game_build_detail = line.rstrip()[-240:] for every worker output line, including long [GAME_FILE]/[GAME_SCAN] JSON lines, and dev-loop.py:3915 uses it as the wait reason.
- build/run IDs: NOT MET as written. evidence.build_id is `2026-12-02T11:50:21.385428Z` (self.latest_build, the last successful build from Dec 2), not the over-budget attempt `game-dll-20261203T190319258851Z-24d87d`. No run_id.
- generation: NOT MET. evidence.generation is null because dev-loop.py:3277 assigns game_build_generation only at terminal result; during the wait the actual attempt generation (988 per the build journal) was unknown to the wait record. source_generation 14 is present.

RECURRENCE
- This is not a one-off. `issue list --kind build-friction` shows 10 new "Wait over budget: game-dll-build at game_build" issues created on 2026-12-03 alone (03:02, 03:20, 03:44, 17:28, 18:22, 18:35, 18:54, 19:04 [this], 19:23, 19:26). record_wait_incident keys uniqueness by wait_id (build_friction.py:132-149), so every distinct build start over 60s creates a new issue and a new reviewer wake. The task prompt itself says "if the wait recurs, add the occurrence instead of creating a duplicate issue", but the code intentionally creates one issue per wait_id. This matches the prior independent finding on umbrella issue-7d3dcfd7433b (2026-11-29 review: "per-wait_id issue explosion is not fixed"). A flat 60s budget also sits below normal single-game-DLL build cost here.

INFERENCE / UNCERTAINTY
- The 66.804s detection is the first wait check at/after the 60s budget; the wait policy is behaving as coded, not mis-timing. Not reproduced; all numbers are from recorded artifacts.
- Host saturation plausibly drove the 391s duration, but the compile error guarantees failure regardless; do not attribute the failure to resource pressure.
- I did not edit vehicle-system.cpp; that defect is owned by the lane that saved note d4193e33359c.

NEXT DISCRIMINATING CHECKS (smallest)
1. Evidence fix: do not set game_build_detail from [GAME_FILE]/[GAME_SCAN] JSON progress lines; keep a human reason (stage/error/result) and add the active build_attempt_id plus generation-at-start to the wait evidence. Verify one over-budget game-DLL wait names its attempt and has non-null generation.
2. Dedup fix (umbrella issue-7d3dcfd7433b): dedupe by kind+stage+cause, append an occurrence, and allow at most one reviewer wake per cause per window; measure new wait-issue creation over 24h (target <=2 vs 10 today).
3. Resource: before the next build request, reduce host saturation / keep jobs above 1 so a single TU is not queued ~291s; this is the largest measured contributor to the wait.
4. Owner fix or revert the vehicle-system.cpp:6069-6070 compile error so the next attempt is a real build.
