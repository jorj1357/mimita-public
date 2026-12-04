# issue-70e597f47b88: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (evidence-confirmed-known-gap)

### 2026-12-03T21:56:13.550Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Review of game-dll-build:2026-12-03T21:35:45.221Z (build-wait-reviewer, read-only).

Artifacts inspected
- Issue record + evidence (issue-70e597f47b88).
- Dev-loop runtime journal: logs/2026-12-03/20261203_213519/dev-loop/events.jsonl lines 33-34 (single dev-loop.wait.over_budget + single dev-loop.wait.reviewer-wake for this wait_id, created=true, at 21:36:48Z).
- Agent-wake journal: .dev/agent-wake/events.jsonl lines 5572-5588 (one wake.queued wake-bcf569c7179a, then claimed/launched).
- Build timing + postmortem: .dev/build-timings/game-dll-20261203T213545241967Z-2c7e08.json; published build/game/current.json generation 1005.

Verdict: true-positive wait; reporter-side invariant held; one known evidence-identity gap.

Findings
1. The wait is real, not a stall. Wait elapsed 60.581s vs 60.0s budget; the waited-on attempt game-dll-20261203T213545241967Z-2c7e08 completed successfully as generation 1005 in 142.118s total. It crossed the flat 60s budget simply because a normal debug whole-game DLL build takes longer than 60s.
2. Measured dominant cause is compile + host contention, not the wait hook. compile 123.023s; slowest TUs src/network/server-npcs.cpp 119.431s and src/game/server-policy-module.cpp 101.197s (compile_sum 223.6s over 3 TUs). Worker capacity was throttled 6 -> 2 -> 1 (reason host_saturated_aggressive_jobs); postmortem resource mean host CPU 92.28%, peak 99.87%, min free RAM 1311.4 MB. Note budget was 120s; postmortem class over by 22.118s.
3. Acceptance 'one issue + one reviewer wake exactly once for this wait occurrence' is satisfied at the artifact level: exactly one dev-loop.wait.over_budget, one dev-loop.wait.reviewer-wake, one wake.queued (wake-bcf569c7179a), one issue. The dev-loop reviewer-wake event embeds the correct wake id here (no drain misattribution observed).
4. FIRST DIVERGENCE (evidence gap, known recurring defect): the wait evidence carries the PREVIOUS build identity. evidence.build_id=2026-12-03T21:14:40.778409Z and generation=1004 are the last published build (gen 1004 completed 21:35:10), not the in-flight attempt game-dll-20261203T213545241967Z-2c7e08 (generation 1005, request build-request-89be81d01c04). Cause, code-confirmed: check_wait_budget uses self.latest_build (devscripts/dev-loop.py:3919) and self.game_build_generation (devscripts/dev-loop.py:3920); game_build_generation is only assigned on completion (devscripts/dev-loop.py:3277) and is not set when the build starts (devscripts/dev-loop.py:3183-3188). source_generation=5, request_ids and started_utc are correct; only build_id/generation are stale.
5. Wake delivery latency, not duplication: the codex adapter was launched 21:36:48Z, later recovered as stale by the scheduler (wake.retry 21:50:50Z), and re-launched via opencode 21:50:53Z (~14 min after queue). One request, one queue entry; delivery was slow. Adequate for this issue's 'queued exactly once' acceptance, but the latency is worth watching.
6. Noise context: this is 1 of 354 same-title game-dll-build-at-game_build wait docs. The flat WAIT_ISSUE_SECONDS=60 is below routine DLL cost, so intrinskically long-but-healthy builds each mint an issue. This is the known policy-coalescing decision, not a new defect.

Recommendation / next check
- Report only; no source edit claimed and no duplicate issue created. The identity gap is already tracked on issue-9a4503f6ed68 (occurrences 2026-12-01T04:07, 2026-12-03T20:43, 2026-12-03T21:39). Smallest fix candidate: thread the active game_build attempt id/generation (and a first-class build_attempt_id) into check_wait_budget, or set game_build_generation from the running attempt at start, and stop using self.latest_build as the waited-on build_id.
- Budget/coalescing is a human/owner policy decision (per-kind / mode-aware budget or dedupe by kind+stage+cause) already recorded on issue-9a4503f6ed68; do not change it in a per-issue review.

Confidence: high for the artifacts and the stale-identity cause (code path confirmed); high that the build itself succeeded; medium for the wake-delivery interpretation (adapter-level, known scheduler recovery).
