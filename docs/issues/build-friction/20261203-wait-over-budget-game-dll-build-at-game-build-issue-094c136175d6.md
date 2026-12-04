# issue-094c136175d6: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-real-wait; proof-complete; evidence-identity-stale; systemic-flat-60s-budget)

### 2026-12-03T22:54:56.304Z — build-wait-reviewer

Reviewer: build-wait-reviewer

VERDICT: confirmed real build wait; the bookkeeping for THIS occurrence is complete (issue + exactly one wake + both required dev-loop journal rows present). The waited-on build was healthy and still compiling at the 60 s mark, not stalled. This is another instance of the systemic flat-60s-budget false positive, here worsened by host resource pressure that repeatedly pinned the worker pool to 1.

DIRECT OBSERVATIONS
- Wait: wait_id game-dll-build:2026-12-03T22:31:51.873Z, kind game-dll-build, stage game_build, elapsed 60.385 s vs budget 60.0 s; issue created 2026-12-03T22:32:52.371Z.
- Attempt: game-dll-20261203T223152013523Z-fff722 (request build-request-7a1ce9708e00, agent rl-input-physics, source_generation 8, generation 1010, revision e09727f3b3e753e7a8cbb2c811e2205ba13a5c2630c5210163b6e12b1da38684). It SUCCEEDED: total 779.183 s (compile 726.792 s, link 14.922 s, object_scan 24.039 s, publish 0.79 s; worker_total 770.83 s). Journal row dev-loop.game-generation.ready 2026-12-03T22:44:51.381Z duration_seconds 779.238; ready.json generation 1010 published 22:44:51.174Z. Build-note budget was 180 s (postmortem class over-2x, overrun 599.183 s).
- At the 60 s mark compilation was still in progress: no TU had emitted a compiled row yet (first at 22:34:21.698Z, ~150 s in), while worker-capacity samples at 22:32:26-22:34:18 showed 95-100% CPU. 25 TUs compiled, 641 skipped; slowest src/vehicles/vehicle-system.cpp 325.064 s, src/network/vehicle-networking.cpp 220.636 s, src/vehicles/vehicle-profile.cpp 200.61 s, src/network/community-match-client.cpp 176.715 s, src/game/server-policy-module.cpp 166.477 s. Invalidated by src/vehicles/vehicle-profile.h (fanout 20) plus 3 changed sources.
- Resource context: mean host CPU 99.7 %, peak 100 %, minimum free memory 133.8 MB (140320768 B); worker capacity oscillated 1..8 via host_saturated_aggressive_jobs (jobs_initial 1, jobs_final 8); queue_wait_max 577.715 s, mean 381.215 s. Context only; the postmortem attributes the length to compile plus resource pressure, not a hang.
- No failure/timeout/retry: failed_phase empty, success true.

ACCEPTANCE CHECK
- Carries wait_id, stage, reason, elapsed, budget, build_id, request id: PASS for presence. reason is readable this time ("[GAME BUILD] revision=... sources=665 jobs=1 priority=below_normal cache=build\\game\\objects\\b10e3a31b3ae8637 seeded=0 policy=auto cpu=99.36 ram_mb=1285.5"), NOT the mid-JSON tail of issue-6e08d89b55e3, so no occurrence is appended there.
- Evidence identity: PARTIAL. evidence.build_id is the stale latest_successful_build_id 2026-12-03T21:14:40.778409Z and evidence.generation is null; the real attempt id (game-dll-20261203T223152013523Z-fff722) and generation 1010 appear only in the build timings/journal, not in the wait evidence. Same identity defect already reported on issue-6c1160bd3491.
- Exactly one issue for this wait_id: PASS. created:true once; issue-094c136175d6 is the only issue carrying this wait_id (occurrences []).
- Exactly one reviewer wake: PASS. .dev/agent-wake/events.jsonl has exactly one wake.queued for wake-af0d60045cc1 at 2026-12-03T22:32:53.382Z; request wake-af0d60045cc1.json attempts=2 are codex->opencode launch retries, not duplicate wakes.
- Proof expectation "dev-loop wait event + issue record + reviewer wake record": PASS for this occurrence. logs/2026-12-03/20261203_220224/dev-loop/events.jsonl contains dev-loop.wait.reviewer-wake at 22:32:55.341Z (wake-af0d60045cc1) and dev-loop.wait.over_budget at 22:32:55.342Z (created:true) for this wait_id, plus the 22:44:51 generation-ready row. The journal-loss defect (issue-6e2d7b91e7d9) does NOT apply here.

SYSTEMIC FINDING (report only; shared-authority policy, no fix claimed)
- The flat 60 s budget sits below normal incremental game-DLL build duration even for a header change, so it fires while compile is advancing. Same class as issue-6c1160bd3491 (122.8 s success), issue-0acae181fa06 (280 s), and the tracking issues issue-7d3dcfd7433b / issue-e044a931c54b.
- This occurrence adds a resource-contention variant: worker capacity repeatedly collapsed to 1 while host CPU held ~100% and free RAM fell to ~134 MB during an active game run, inflating compile to 727 s and queue_wait_max to 577.7 s. Postmortem suggestion: move concurrent builds/tests off the critical path or schedule off-peak.
- Recommendation (unchanged): a progress-aware trigger (no stage/TU advance for N s plus a per-class measured budget) instead of the flat 60 s, and fixed evidence identity (build_id/generation from the actual attempt rather than latest_successful_build_id).

RESOURCE GAP
- brain_check gap_key build-resource-sampling:game-dll-20261203T223152013523Z-fff722 (status captured) is unavailable for matched_prebuild_resource_baseline, host_commit_charge_and_limit, and client_mode_independent_confirmation. Recorded once on issue-2a5c5da53565. A missing sample is unknown, not zero; this is not proof that host pressure caused the wait.

No source edit, no build, no runtime claim, no fix claimed. Reviewer build-wait-reviewer.
