# issue-18452729c0e8: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (pass)

### 2026-12-03T22:27:03.706Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Verdict: pass for this issue's acceptance. The over-budget game-DLL wait was detected, recorded exactly once, and woke exactly one reviewer. No source edit was made.

Verified facts
- Wait: game-dll-build:2026-12-03T22:07:07.427Z, stage game_build, elapsed 60.029s, budget 60.0s, build_id 2026-12-03T21:14:40.778409Z, generation 1007 at detection, source_generation 1, request_ids ['build-request-b8540092d64c']. Issue evidence is complete for the named fields; reproduction, expected behavior, acceptance, paths, and proof expectation are present (readiness ready=true, missing=[]).
- Dev-loop journal logs/2026-12-03/20261203_220224/dev-loop/events.jsonl has exactly one dev-loop.wait.reviewer-wake (line 46, 22:08:09.313Z) and exactly one dev-loop.wait.over_budget (line 47, 22:08:09.314Z) for this wait_id/issue. No duplicate pair exists for this wait_id. Journal run_id is 20261203_220224.
- Wake exactly-once: .dev/agent-wake/events.jsonl has one wake.queued for wake-3185c3903d52 at 22:08:08.087Z; .dev/agent-wake/requests/wake-3185c3903d52.json is the only request bound to issue-18452729c0e8.
- The wait was genuine build time, not a hang. Build attempt game-dll-20261203T220707575424Z-de96d1 (generation 1008) was still compiling at the 60s mark: changed_source_preflight 267091.765ms and src/vehicles/vehicle-system.cpp compiled in 266.597s (build-timings .jsonl). It was superseded by attempt game-dll-20261203T221635256014Z-e623a2 (generation 1009); published generation remained 1007.

Findings and limitations (not grounds to fail this occurrence)
1. The issue evidence carries build_id but no explicit run_id. The dev-loop run that recorded the wait is 20261203_220224; consumers should source it from the journal, not assume the evidence is a complete run identity.
2. Reviewer wake delivery was delayed: queued 22:08:08.087Z, codex claimed/launched 22:08:09, wake.retry to opencode 22:17:38.443Z, first successful opencode claim/launch 22:22:46.9 (~14.6 min after queue). This is change-to-evidence latency, same theme as issue-84c584957e65, not a failure of exactly-once.
3. The dev-loop.wait.reviewer-wake launch_result is contaminated by another queued wake (issue-a5ce736b9b06 / wake-ff6ad65e4f19) because agent-wake.py run --once drains multiple queued wakes and build_friction.wake_reviewer captures the combined stdout. The wait_id/issue/wake.queued fields are correct; only the human-readable launch_result is misleading. This is a diagnostic-quality defect, not an exactly-once defect, and is not duplicated in this review.
4. Noise risk remains real: this is a separate issue per distinct wait_id for the same kind/stage. This occurrence is not a duplicate of issue-2bc00fc90db5 (2026-11-22 wait) or issue-f969930dce43 (2026-12-03T22:16:35 wait); do not open another duplicate for the same systemic theme already tracked under issue-136d4553ff92 / issue-e044a931c54b.

Confidence: high. Evidence is the exact dev-loop journal, wake queue record, build-timing journal, and the issue record itself.
