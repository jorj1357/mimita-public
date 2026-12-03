# issue-6c1160bd3491: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-real-wait; systemic-flat-60s-budget; proof-complete)

### 2026-12-03T20:25:23.409Z — build-wait-reviewer

Reviewer: build-wait-reviewer

﻿VERDICT: confirmed real build wait; the bookkeeping for THIS occurrence is complete (issue + exactly one wake + dev-loop journal rows present). The waited-on build was healthy and still compiling at the 60 s mark, not stalled. This is another instance of the systemic flat-60s-budget false positive.

DIRECT OBSERVATIONS
- Wait: wait_id game-dll-build:2026-12-03T19:43:11.070Z, kind game-dll-build, stage game_build, elapsed 60.689 s vs budget 60.0 s; issue created 2026-12-03T19:44:11.838Z.
- Attempt: game-dll-20261203T194311126174Z-4581dc (request build-request-8d6165c8aaf4, agent rl-controls, source_generation 7, generation 993, revision a5e269874798edd2fca280439bff637dbd1409903ef053a5ae87d8c6f43b8ba1). It SUCCEEDED: total 122.837 s (compile 104.91 s, link 6.472 s, object_scan 1.512 s, publish 0.608 s; worker_total 114.766 s; per-TU queue_wait_max 0.009 s). Journal row dev-loop.game-generation.ready 2026-12-03T19:45:14.342Z, duration_seconds 122.865.
- At the 60 s mark (19:44:11) compilation was still in progress. Slowest TUs completed afterward: src/vehicles/vehicle-system.cpp 98.71 s, src/network/vehicle-networking.cpp 90.244 s, src/engine/engine-tick-camera.cpp 89.865 s, src/vehicles/vehicle-commands.cpp 82.968 s, src/input/gamepad-input.cpp 81.372 s. 8 TUs compiled, invalidated by src/input/gamepad-input.h (fanout 6) plus src/input/gamepad-input.cpp.
- Resource context: mean host CPU 70.64 %, peak 94.0 %, minimum free memory 803.2 MB; worker capacity oscillated 9 -> 1 -> 7 -> 5 -> 2 -> 1 -> 7 -> 6 via memory_aware_jobs / host_saturated_aggressive_jobs. Context only; this does not prove causation of the 122.8 s.
- No failure/timeout/hang: failed_phase empty, success true, no retry.

ACCEPTANCE CHECK
- Carries wait_id, stage, elapsed, budget, request id: PASS.
- Evidence quality: PARTIAL. evidence.reason is again a mid-JSON tail ("3843.978,\"build_attempt_id\":\"game-dll-20261203T194311126174Z-4581dc\",..."), not a readable stage summary (recurring defect issue-6e08d89b55e3; occurrence appended there). evidence.build_id is the stale latest_successful_build_id 2026-12-02T11:50:21.385428Z and evidence.generation is null; the real attempt id/generation appear only inside evidence.reason.
- Exactly one issue for this wait_id: PASS (created:true once; occurrences []). Exactly one reviewer wake: PASS (only .dev/agent-wake/requests/wake-136d7069e63c.json; attempts=2 are codex->opencode launch retries, not duplicate wakes).
- Proof expectation "dev-loop wait event + issue record + reviewer wake record": PASS for this occurrence. logs/2026-12-03/20261203_193622_01/dev-loop/events.jsonl contains dev-loop.wait.reviewer-wake at 19:44:12.819Z (wake-136d7069e63c) and dev-loop.wait.over_budget at 19:44:12.820Z (created:true) for this wait_id, plus the 19:45:14 generation-ready row. NOTE: this differs from the 19:25 and 19:34 waits (issue-0acae181fa06 / issue-0d975cbad110), which fell in the 19:17-19:36 inter-run gap; the journal-loss defect (issue-6e2d7b91e7d9) does NOT apply to this occurrence.

SYSTEMIC FINDING (report only; shared-authority policy)
- The flat 60 s budget sits below normal incremental game-DLL build duration for a header change, so it fires while compile is still advancing. Same class already recorded on issue-0acae181fa06 (19:25 wait, gen 992 succeeded at 280 s), issue-e044a931c54b, and issue-7d3dcfd7433b. Per-occurrence bookkeeping is not noisy (one issue and one wake each); the fixed threshold is.
- Recommendation: replace the flat 60 s trigger with the progress-aware rule already proposed on issue-e044a931c54b (flag only after no stage/TU advance for N seconds plus a measured per-class budget). Fix the two evidence defects independently: readable reason instead of line[-240:] (issue-6e08d89b55e3) and evidence.build_id/generation from the actual attempt rather than latest_successful_build_id.

RESOURCE GAP
- brain_check gap_key build-resource-sampling:game-dll-20261203T194311126174Z-4581dc is the waited-on attempt: status captured, total 122.837 s, unavailable matched_prebuild_resource_baseline / host_commit_charge_and_limit / journal_aligned_live_mode_workload_and_frame_tick_metrics. Recorded separately on issue-2a5c5da53565; it is not evidence that host pressure caused this wait.

No source edit, no build, no runtime claim, no fix claimed. Reviewer build-wait-reviewer.
