# issue-0acae181fa06: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-real-wait; systemic-flat-60s-budget; journal-half-missing)

### 2026-12-03T19:44:49.114Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer (wake-3cc7b6029af2)

VERDICT: confirmed real build wait, but the flag is the recurring flat-60s-budget false positive; the dev-loop journal half of the proof is missing.

EVIDENCE (direct observations)
- Wait: wait_id game-dll-build:2026-12-03T19:25:01.943Z, kind game-dll-build, stage game_build, elapsed 60.754s vs budget 60.0s. Issue created 2026-12-03T19:26:02.763Z.
- Underlying attempt: game-dll-20261203T192501978510Z-581dc4, source_generation 30, started 19:25:01.978Z, total_seconds 358.231 (worker_total_seconds 352.726). It was still compiling normally at the 60s mark and FAILED at 19:31:00.164Z in phase `compile`: "compile failed: 1 file(s) in 345.811s". First error: src/vehicles/vehicle-system.cpp:6115, request for member 'velocity' in 'entity' of pointer type 'PhysicalEntity*'. rl-controls reported this break and restored the TU (msg-5d5d2a1446db, msg-109bb8ccb4fb), so this was a known source compile break, not a hang.
- Normal successful game-DLL builds in the same window: generation 987 total 206.644s, generation 992 total 277.635s. The flat 60s budget sits below the normal full-build duration, so it fires on essentially every game-DLL build and cannot separate healthy/slow from failed/stalled. Same systemic finding already recorded on issue-e044a931c54b (2026-11-27: 10 issues + 10 wakes in 85 min; 6/8 successes >60s, median ~171s) and issue-7d3dcfd7433b.
- Resource sidecar is captured (348 samples, mean host CPU 76.4%, peak 98.2%, minimum available memory ~400 MB), but matched pre-build baseline, host commit charge/limit, and journal-aligned live workload are unavailable. Host pressure is context only; I do not attribute the 358s to host pressure.

ACCEPTANCE CHECK
- Carries wait_id, stage, reason, elapsed, budget, request ID, evidence: PASS. Caveats: evidence.build_id is the stale latest_successful_build_id (2026-12-02T11:50:21...), the actual attempt appears only inside evidence.reason, and evidence.generation is null because game_build_generation is set only after completion (dev-loop.py:3277). The attempt summary's `generation` is also stale (987) while the requested generation was 990.
- Exactly one reviewer wake for this occurrence: PASS. Only .dev/agent-wake/requests/wake-3cc7b6029af2.json exists for this issue; attempts=2 are internal launch retries, not duplicate wakes. One issue for this wait_id: PASS (occurrences []).
- Proof expectation "dev-loop wait event + issue record + reviewer wake record": PARTIAL. Issue record and the single wake request exist. No dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake row is retained: no root dev-loop run journal covers 19:25-19:26 (state.json events_path now points at run 20261203_193622 starting 19:36; prior root journals end ~19:17). This is the recurring journal-loss variant tracked on issue-6e2d7b91e7d9; occurrence appended there.

RECOMMENDATION (report only; no source edit, no claim)
- Replace the flat 60s trigger with the measured/progress-aware rule already proposed on issue-e044a931c54b: flag only after no stage/timeline advance for N seconds plus a measured per-class budget. Changing WAIT_ISSUE_SECONDS / the spec rule is a human/shared-authority decision, so I did not edit it and am not claiming this wait issue's cause is fixed.
- evidence.reason is a mid-JSON tail (last 240 chars of a worker progress row: dev-loop.py:3130/3160 detail=line.rstrip()[-240:], copied at 3915). Tracked on issue-6e08d89b55e3; occurrence appended. A fix would store a readable stage/reason summary instead of the truncated line.

## Context

### 2026-12-03T19:44:56.626Z — build-wait-reviewer

related_build: game-dll-20261203T192501978510Z-581dc4
