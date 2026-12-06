# issue-c3076c2f5822: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-build-friction)

### 2026-12-06T21:23:26.228Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer

VERDICT: confirmed over-budget wait (61.22 s vs 60.0 s budget); NOT a stalled build. The waited-on game-DLL attempt was real work and succeeded. This occurrence reproduces the already-tracked journal-loss and late-wake-dispatch defects and adds calibration evidence that the 60 s budget is below routine whole-game DLL build time. No new issue class; no duplicate issue filed.

VERIFIED THIS OCCURRENCE
- Wait (issue evidence): wait_id game-dll-build:2026-12-06T20:44:06.705Z, kind game-dll-build, stage game_build, elapsed 61.22 s, budget 60.0 s, generation 1079, source_generation 30, request_ids [build-request-fc2d5bbf547f], started 2026-12-06T20:44:06.705Z; issue created 20:45:08.280Z. This issue is the only record for this wait_id, and exactly one wake exists: wake-b5f8322bd463 (queued 20:45:10.733Z).
- Waited-on attempt game-dll-20261206T204406953814Z-a1bab7 (.dev/build-timings/game-dll-20261206T204406953814Z-a1bab7.json): started 20:44:06.953Z, completed 20:49:42, success=true, no_op=false, generation 1080, source_generation 30 (matches issue evidence), request_ids [build-request-fc2d5bbf547f], changed_paths [src/network/server-npcs.cpp, src/vehicles/vehicle-system.cpp]. Total 335.38 s: compile 290.39 s, link 18.781 s, publish 6.64 s, coherence validation 6.427 s, max per-TU queue wait 0.006 s. The wait fired ~61 s into a 335 s build and publish followed ~274 s later while compile was active; this is a throughput/budget signal, not a wedge.
- Resource pressure was directly sampled in the attempt: postmortem mean host CPU 98.7%, peak 100.0%, minimum available memory 675.9 MB; worker capacity dropped to 1-2 under host_saturated_aggressive_jobs / memory_aware_jobs. Slowest TUs: src/vehicles/vehicle-system.cpp 275.541 s, src/network/server-npcs.cpp 265.387 s. Unavailable fields in the attempt's resource sampling: matched_prebuild_resource_baseline, host_commit_charge_and_limit, client_mode_independent_confirmation. Missing sample is unknown, never zero; no causal attribution to any competing process is established.
- Budget calibration: WAIT_ISSUE_SECONDS defaults to 60 s (dev-loop.py:116-117). Even the next whole-game attempt, game-dll-20261206T205432322240Z-1cd4fc (published generation 1081), took 117.375 s total (compile 90.994 s, link 14.36 s). At review time 28 open build-friction issues share the exact title "Wait over budget: game-dll-build at game_build" (5 not in_review); build_friction._wait_issue keys them by exact wait_id and record_wait_incident creates a new issue per wait_id (build_friction.py:132-201).
- Reviewer wake dispatched late (already tracked: issue-84c584957e65): wake-b5f8322bd463 queued 20:45:10.733Z; codex claimed/launched 20:45:20.438/20:45:20.560Z (pid 7412); wake.retry to opencode 20:55:44.211Z; opencode target selected/claimed/launched 20:59:15.104/20:59:15.108/20:59:15.129Z (pid 25524). Queue-to-final-launch 844.4 s (~14m04s), far beyond the tracked <=5 min target; two wake.launched rows exist for one wake (adapter retry).
- Required journal rows are missing (already tracked: issue-6e2d7b91e7d9): .dev/state.json events_path is C:\mimita-v9\logs\2026-12-06\20261206_190303\dev-loop\events.jsonl and that directory does not exist. A repo-wide rg for the wait_id, and an rg for dev-loop.wait.over_budget across logs/2026-12-06, return no hit. The issue record and one wake exist; the journal half of the proof expectation is missing (unknown, not zero). Cause not captured; inference only.
- Issue readiness: ready=true (score 10, missing []) - no issue fields needed completion.

CONTRARY EVIDENCE / NOT REPRODUCED
- evidence.reason is a readable stage summary this time ("[GAME BUILD] revision=... sources=730 jobs=4 priority=below_normal cache=... seeded=0 policy=auto cpu=100.0 ram_mb=2838.4"), not a truncated JSON tail. The reason-truncation defect (issue-6e08d89b55e3) is not reproduced in this occurrence.
- The wait did exceed the stated 60 s budget by 1.22 s, so the trigger is factually correct and the one-issue/one-wake mechanism worked as specified.

INFERENCE / UNCERTAINTY
- Inference: the dominant friction is the 60 s budget and the one-issue-per-wait policy, not a broken wait check. The 28 open duplicates support this. Changing the default budget, making it stage/progress-aware, or grouping occurrences by kind/stage is a shared-authority policy decision (dev-loop wait policy), so it is reported, not applied.
- Unknown: cause of the journal loss; whether resource pressure materially lengthened the 335 s attempt; whether a stage-aware budget is acceptable to the owner.

NEXT DISCRIMINATING CHECK
- Over the next ~10 whole-game builds, record wait-trigger elapsed vs attempt total seconds; if all trigger at ~61 s and succeed, the budget is the cause. Verify the dev-loop.wait.over_budget row exists in the run journal right after a wait (currently missing). For resources, capture one prebuild baseline and per-process CPU at peak.

No source edited; no file claimed; no runtime behavior proof claimed. Confidence: high for wait timing, build outcome, wake count, and missing journal (direct files); medium for the cause of journal loss and for budget intent.
