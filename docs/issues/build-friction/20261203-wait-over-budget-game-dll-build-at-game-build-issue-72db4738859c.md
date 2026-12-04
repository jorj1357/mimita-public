# issue-72db4738859c: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-real-wait;proof-complete;stale-build-id;systemic-flat-60s-budget;not-a-stall)

### 2026-12-03T23:01:49.817Z — build-wait-reviewer

Reviewer: build-wait-reviewer

VERDICT: confirmed real build wait; bookkeeping for THIS occurrence is complete (issue + exactly one wake + both required dev-loop journal rows present). The waited-on build was healthy and still compiling at the 60 s mark, not stalled. This is another instance of the systemic flat-60 s-budget false positive, worsened here by host resource pressure that collapsed the worker pool to 1.

DIRECT OBSERVATIONS
- Wait: wait_id game-dll-build:2026-12-03T22:45:59.226Z, kind game-dll-build, stage game_build, elapsed 60.659 s vs budget 60.0 s; issue created 2026-12-03T22:46:59.970Z.
- Attempt: game-dll-20261203T224559292523Z-559735 (request build-request-f54e78dc3a5c, agent npc-tuning-proof, source_generation 0, generation 1011, revision bd9ab67f58bd2b967760bc060aa5e5160d6b55653acdd4861b980da879e01894). It SUCCEEDED: total 266.6 s (compile 245.54 s, link 5.566 s, publish 2.029 s, object_scan 0.165 s; worker_total 259.485 s). Journal dev-loop.game-generation.ready at 2026-12-03T22:50:25.805Z, duration_seconds 266.603; build/game/ready.json generation 1011 published 22:50:25.833Z.
- At the 60 s mark compilation was still in progress: the three changed TUs all started ~22:46:10 and the first completed 22:49:42.229Z (~212 s later). No TU row existed by 22:47:00, so the wait fired while compile was advancing. Not a hang, no failure/retry.
- Change shape: changed_sources = src/interaction/interaction-system.cpp, src/network/vehicle-networking.cpp, src/npc/npc.cpp; compiled=4 / skipped=662; headers [] (no header fanout). Slowest: npc.cpp 243.059 s, vehicle-networking.cpp 238.934 s, interaction-system.cpp 211.724 s. Each single TU alone exceeds the 60 s budget.
- Build-note expected_seconds was 300 s, so the postmortem class is "under" (overrun -33.424 s). Only the 60 s wait budget was exceeded.
- Resource context (from .dev/build-timings/game-dll-20261203T224559292523Z-559735.resource.json): mean host CPU 99.433 %, peak 100 %, minimum available memory 1,069,514,752 B (~1020 MB); worker capacity oscillated 8 -> 3 -> 2 -> 1 via host_saturated_aggressive_jobs (jobs_final 1). Context only, not an established root cause of the wait; the postmortem attributes the length to compile plus resource pressure.

ACCEPTANCE CHECK
- Carries wait_id, stage, reason, elapsed, budget, build_id, request id: PASS for presence. reason is READABLE this time ("[GAME BUILD] revision=... sources=665 jobs=8 priority=below_normal cache=... seeded=0 policy=auto cpu=100.0 ram_mb=4304.1"), so the truncated-reason defect issue-6e08d89b55e3 does NOT recur here.
- Evidence identity: PARTIAL. evidence.build_id is the stale latest_successful_build_id 2026-12-03T21:14:40.778409Z and evidence.generation is null; the real attempt id game-dll-20261203T224559292523Z-559735 and generation 1011 appear only in the build timings/journal, not in the wait evidence. Same stale-identity defect; occurrence recorded on issue-6e08d89b55e3.
- Exactly one issue for this wait_id: PASS. created:true once; issue-72db4738859c is the only issue carrying this wait_id (occurrences []).
- Exactly one reviewer wake: PASS. .dev/agent-wake/events.jsonl has exactly one wake.queued for wake-c0f8568f8ba0 at 2026-12-03T22:47:00.401Z. Subsequent wake.claimed/wake.launched and a wake.retry are adapter/delivery attempts for the same wake, not duplicate wakes.
- Proof expectation "dev-loop wait event + issue record + reviewer wake record": PASS for this occurrence. logs/2026-12-03/20261203_220224/dev-loop/events.jsonl contains dev-loop.wait.reviewer-wake and dev-loop.wait.over_budget (created:true) for this wait_id, plus the 22:50:25 generation-ready row.

SYSTEMIC FINDING (report only; shared-authority policy, no fix claimed)
- The flat 60 s budget sits below a single large-TU compile (here one TU is 243 s), so any build that recompiles npc.cpp or the other large TUs is guaranteed to file its own issue. Same class as issue-6c1160bd3491, issue-094c136175d6, issue-f969930dce43, and tracking issues issue-7d3dcfd7433b / issue-e044a931c54b. Five game-dll-build wait issues were created in this hour alone (issue-18452729c0e8, issue-f969930dce43, issue-094c136175d6, this one, issue-b0bbb290e71f), which is the "noisy wait policy creates duplicate friction issues" risk in action.
- Recommendation (unchanged): a progress-aware trigger (no stage/TU advance for N s plus a per-class measured budget) instead of the flat 60 s, and fixed evidence identity (build_id/generation from the actual attempt rather than latest_successful_build_id).
- Wake dispatch: codex primary launched 22:47:24.795Z, then wake.retry to opencode 22:55:44.090Z and opencode launch 22:57:02.456Z. Queue-to-usable ~10 min vs the <=5 min target; same pattern as issue-84c584957e65. Noted, no new issue.

RESOURCE GAP
- brain_check gap for this attempt (game-dll-20261203T224559292523Z-559735) lists unavailable matched_prebuild_resource_baseline, host_commit_charge_and_limit, and client_mode_independent_confirmation. A missing sample is unknown, not zero; this is not proof that host pressure caused the wait. Already tracked on issue-2a5c5da53565.

No source edit, no build, no runtime claim, no fix or closure claimed. Reviewer build-wait-reviewer.

## Context

### 2026-12-03T23:02:42.019Z — build-wait-reviewer

related_build: game-dll-20261203T224559292523Z-559735
