# issue-0d975cbad110: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-real-build-wait;normal-duration-not-stall;journal-half-missing)

### 2026-12-03T19:57:43.496Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer (wake-b3753a773943)

VERDICT: confirmed real build wait (normal compile in progress at the 60s mark), not a hang; the trigger is the recurring flat-60s budget false positive, and the dev-loop journal half of the proof is missing.

EVIDENCE (direct observations)
- Wait: wait_id game-dll-build:2026-12-03T19:34:33.561Z, kind game-dll-build, stage game_build, elapsed 61.017s vs budget 60.0s. Issue created 2026-12-03T19:35:34.683Z. Reason is a readable [GAME BUILD] line (jobs=10, policy=auto, cpu=80.13, ram_mb=5270.4) -- no issue-6e08d89b55e3 mid-JSON truncation this time.
- Underlying attempt: game-dll-20261203T193433583333Z-7e4fff, request build-request-1f41bd0f6fb7, source_generation 2, generation 992. Started 19:34:33.583Z, completed 19:39:13.606Z, total_seconds 280.023, success=true, changed_paths [src/vehicles/vehicle-system.cpp], compiled 8 / skipped 652.
- Postmortem seconds: compile 238.083, link 12.762, object_scan 16.576, publish 0.941, queue_wait_max 69.577, queue_wait_mean 23.261, worker_total 271.404, total 280.023. Slowest TUs: vehicle-system.cpp 101.393s, vehicle-hud.cpp 62.748s, server-policy-module.cpp 62.720s, vehicle-test-driver.cpp 52.706s, vehicle-commands.cpp 52.557s.
- First TU finished only at 19:36:22.903Z (~109s after start), so at the 60s trigger the worker was still compiling normally. The attempt is a real retry (postmortem why: "Retry after the 19:32 preflight failure; also restores a peer truth-layer compile error in vehicle-system.cpp"), not a no-op.
- Resource sidecar captured: 261 samples, mean host CPU 93.353%, peak 100%, minimum available memory 461,099,008 bytes (~439.7 MB). Context only; I do not attribute the 280s to host pressure.

ACCEPTANCE CHECK
- Carries wait_id, stage, reason, elapsed, budget, request ID, evidence: PASS with caveats. evidence.build_id = 2026-12-02T11:50:21.385428Z is the stale latest_successful_build_id, not this attempt; the actual attempt id is recoverable only by matching the build-timings start (19:34:33.583Z) to the wait start. evidence.generation is null because game_build_generation is set after completion; the attempt was generation 992.
- Exactly one reviewer wake for this occurrence: PASS. Only .dev/agent-wake/requests/wake-b3753a773943.json exists for this issue (queued 19:35:35.331Z). attempts=2 and the 19:44:12Z retry are internal adapter-launch retries (codex exited -> opencode fallback), not duplicate wakes; this session is the 19:49:30Z launch.
- One issue for this wait_id: PASS (occurrences []).
- Proof expectation "dev-loop wait event + issue record + reviewer wake record": PARTIAL. Issue record and the single wake request exist. No dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake row is retained for this wait_id/issue in any logs/**/dev-loop/events.jsonl; a repo scan for the wait_id and issue id returns only docs + coord/wake ledgers. Prior root journal 20261203_191550 ends 19:17:27.878Z and the next root run 20261203_193622_01 starts 19:36:22, so the 19:35 wait fell in the inter-run gap; the daemon that recorded it predates the current daemon (pid 19608, started 19:39:29). Most likely variant: events_path None / no active root run, so record_runtime_event returns early (dev-loop.py:2351-2353) and check_wait_budget's rows (dev-loop.py:3938-3948) are dropped. That mechanism is inference; no "unable to record" line was captured for this window. Same class as issue-6e2d7b91e7d9 (duplicate record issue-0498cbef4ef3); occurrence appended there.

RECOMMENDATION (report only; no source edit, no claim)
- Replace the flat 60s trigger with the measured/progress-aware rule already proposed on issue-e044a931c54b / issue-7d3dcfd7433b: flag only after no stage/timeline advance for N seconds plus a measured per-class budget. A 280s normal incremental build cannot be distinguished from a stall by a 60s flat threshold. Changing WAIT_ISSUE_SECONDS / the spec rule is a shared-authority decision, so I did not edit it and am not claiming this occurrence's cause is fixed.
- Persist a fallback wait journal (create_shared_events_path or a dedicated .dev wait journal) when events_path is empty, so the journal half of the proof survives the inter-run gap (owner issue-6e2d7b91e7d9).
- Populate evidence.build_id with the active attempt id (and generation when available) instead of latest_successful_build_id, so each friction issue pins its own attempt.

CONFIDENCE
- High: attempt identity, success/280s duration, first-TU-after-60s, exactly-once wake, missing journal rows.
- Medium: the events_path-None mechanism and the exact dropped write (not directly captured).
- No runtime/behavior proof applies to this observability/friction record. No source edited, no build/test started, no fix or closure claimed by this reviewer.

## Context

### 2026-12-03T19:58:05.599Z — build-wait-reviewer

related_build: game-dll-20261203T193433583333Z-7e4fff
risk: Ill-conditioned for capturing the wait event: the dev-loop that fired this wait was between active runs, so dev-loop.wait.over_budget and dev-loop.wait.reviewer-wake were not written to any retained journal.
