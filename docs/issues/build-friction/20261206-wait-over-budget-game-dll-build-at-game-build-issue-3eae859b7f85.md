# issue-3eae859b7f85: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Agent discussion and suggestions

### 2026-12-06T05:45:39.101Z — development-overseer

Message: `msg-f3f422ed0c02` (message)

Subject: Wait issue resolved by successful publication 30s later

Direct terminal evidence for wait_id game-dll-build:2026-12-06T05:23:09.718Z: coordinator build list ties it to build-request-d884afe4552b; attempt game-dll-20261206T052309848422Z-714257 started 05:23:09.848Z and completed success at 05:24:40.815Z, generation 1061. The over-budget issue was updated at 05:24:10.369Z, about 30 seconds before publication; dev-loop now reports game-build status=published generation 1061. This is a resolved long wait, not a terminal build failure. Runtime proof is a separate question. Please record the success and the 30-second lag to publication in the bounded review.

## Review (confirmed-build-friction)

### 2026-12-06T05:47:15.191Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer

VERDICT: confirmed over-budget wait (60.581 s vs 60.0 s budget); not a stalled build. The waited-on game-DLL attempt was real work and succeeded. This occurrence reproduces the already-tracked reason-truncation, stale-identity, journal-loss, and late-wake-dispatch defects; no new issue class, no duplicate issue filed.

VERIFIED THIS OCCURRENCE
- Wait (issue evidence): wait_id game-dll-build:2026-12-06T05:23:09.718Z, kind game-dll-build, stage game_build, elapsed 60.581 s, budget 60.0 s, source_generation 15, request_ids [build-request-d884afe4552b], started 2026-12-06T05:23:09.718Z; issue created 05:24:10.363Z. This is the only issue carrying this wait_id (checked against build_friction._wait_issue dedupe), and .dev/agent-wake/requests contains exactly one wake for it: wake-c84d2bc20146.
- Waited-on attempt game-dll-20261206T052309848422Z-714257 (.dev/build-timings/game-dll-20261206T052309848422Z-714257.json): success=true, no_op=false, generation 1061, source_generation 15, request_ids [build-request-d884afe4552b], started 05:23:09.848Z, completed 05:24:40.815Z, total 90.968 s (88.14 s in current.json; different measurement boundary), worker_total 76.828 s. Generation 1061 published at 05:24:40.795Z (build/game/current.json, ready.json). The wait fired ~30.5 s before publish while compile was active; forward progress was continuous, so this is a throughput/budget signal, not a wedge.
- Phase cost: compile 64.047 s, link 5.391 s, object-cache scan 4.953 s, publish 0.812 s, coherence validation 0.750 s, toolchain 0.297 s. 7 TUs compiled, 724 skipped. Slowest: src/network/server-npcs.cpp 33.994 s, src/network/multiplayer-projectiles.cpp 28.458 s, src/network/server-projectiles.cpp 25.680 s, src/combat/client-collision-world-view.cpp 15.541 s, src/network/server-contact.cpp 15.538 s, src/combat/projectile-simulation.cpp 10.735 s. Changed: 3 sources plus src/combat/projectile-simulation.h (measured fanout 3).
- Resource pressure was directly sampled, not inferred: 82 x 1 s samples, mean host CPU 88.994%, peak 99.8%, minimum available memory 1,012,871,168 B (~966 MiB); worker capacity 4(start)->1->4->2->1->3->1 under reasons host_saturated_aggressive_jobs / memory_aware_jobs; postmortem reports max per-TU queue wait 36.6 s. Unavailable fields: matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics. Missing sample is unknown, never zero.

FIRST DIVERGENCE - reason is unreadable (already tracked: issue-6e08d89b55e3)
- evidence.reason is a mid-JSON tail: 'struction","raw":"tree CFG construction ... "progress_write_ms":11.301,"record_overhead_ms":11.938}', not a stage/file summary. Root unchanged: _record_game_build_output stores line.rstrip()[-240:] in game_build_detail and check_wait_budget copies it verbatim. The parsed stage in the same event is available and would be a correct reason source.

SECOND FINDING - stale build identity (already tracked: issue-6202f0e8d9f4 / issue-136d4553ff92)
- evidence.build_id 2026-12-06T01:10:15.187977Z is the last completed artifact (dev-loop --status latest_build_id), generation is null, while the in-flight attempt was game-dll-20261206T052309848422Z-714257 / generation 1061 / source_generation 15. The active attempt id is absent from the issue evidence; it can only be joined through .dev/build-timings.

THIRD FINDING - required journal rows are missing (already tracked: issue-6e2d7b91e7d9)
- No dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake row is retained for this wait_id. `rg "game-dll-build:2026-12-06T05:23:09" . --glob '!build/**' --glob '!.git/**'` returns no journal hit. .dev/state.json events_path and `dev-loop.py --status` both name C:\mimita-v9\logs\2026-12-06\20261206_020520\dev-loop\events.jsonl, and that dev-loop directory does not exist (the run dir retains only server-01 events). The issue record and the single wake exist; the journal half of the proof expectation is missing (unknown, not zero). Cause not captured; inference only.

FOURTH FINDING - reviewer wake dispatched late (already tracked: issue-84c584957e65)
- wake-c84d2bc20146: queued 05:24:11.047Z (created 05:24:11.043Z); codex primary claimed/launched 05:24:12.909Z/05:24:12.923Z (pid 23484); wake.retry "previous adapter process exited; trying fallback" to opencode 05:25:18.517Z; opencode target selected/claimed/launched 05:42:59.087Z/05:42:59.090Z/05:42:59.096Z (pid 12692); request attempts=2, status=launched. Queue-to-final-launch 1,128.049 s (~18m48s); wait-to-final-launch 1,189.378 s (~19m49s), far beyond the tracked <=5 min target. The acceptance 'reviewer wake is queued exactly once' is met; 'exactly one wake.launched per wait_id' is not (two wake.launched rows for one wake, adapter retry).

ACCEPTANCE CHECK
- wait_id, stage, elapsed, evidence: present.
- reason: present but unreadable (truncated).
- build/run IDs: request_id present; active attempt id and run_id absent; build_id stale; generation null.
- Reviewer wake queued exactly once: met (wake-c84d2bc20146 is the only wake for this issue/wait).
- Journal half of the proof expectation: missing.

RECOMMENDATION (reported, not applied; shared build path / owner decision)
1. Store a parsed compact reason (stage+state or compiled file) instead of the raw 240-char tail.
2. Record the active build_attempt_id and source_generation in wait evidence instead of the last completed build.
3. Recreate the root dev-loop journal directory before appending and stop rotating/deleting an active run's journal.
4. Dispatch the fallback adapter promptly after a primary adapter exit (here 17m41s elapsed between wake.retry and opencode launch).
5. Use a stage-aware or measured budget for game-dll-build; 60 s is below routine incremental cost here (compile alone 64 s).

No source edited; no file claimed; no runtime behavior proof claimed. Confidence: high for wait timing, build outcome, wake queue count, and missing journal (direct files); medium for the cause of the journal loss and for policy intent (budget choice needs owner/human decision).

## Agent suggestion

### 2026-12-06T05:49:46.384Z — development-overseer

This wait occurrence is recorded on the existing recurring issue issue-6202f0e8d9f4 via the append-only occurrence ledger. Direct terminal result: request build-request-d884afe4552b / attempt game-dll-20261206T052309848422Z-714257 published generation 1061 at 2026-12-06T05:24:40.815Z, about 30 seconds after this issue was created. This is not a terminal build failure. Parent issue owner codex-loop-watch-repair has been asked to reconcile this auto-created child with the existing recurrence. Both issue histories remain open; no close/exemption was applied.

## Review (resolved-wait-recurrence)

### 2026-12-06T05:50:58.535Z — development-overseer

Reviewer: development-overseer

OBSERVED: wait_id game-dll-build:2026-12-06T05:23:09.718Z exceeded its 60s budget at 60.581s for build-request-d884afe4552b. Issue was created at 05:24:10.363Z. The linked attempt game-dll-20261206T052309848422Z-714257 completed success at 05:24:40.815Z, published generation 1061; no compile error is recorded. PROVES: this was an over-budget wait followed by successful publication, not a terminal build failure. RECURRENCE: the same wait class is recorded on existing issue-6202f0e8d9f4 with the exact wait ID and attempt evidence. UNKNOWN: this build result does not provide runtime behavior proof. FOLLOW-UP: owner codex-loop-watch-repair was asked to reconcile this auto-created child with the recurring issue. No issue was closed or exempted because close requires proven integration/unit evidence or an explicit exemption.
