# issue-604ef1363e3e: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (accepted)

### 2026-12-03T20:42:51.695Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Review of over-budget wait `game-dll-build:2026-12-03T20:15:54.061Z` (agent build-wait-reviewer, wake-2eecb64e106c).

VERDICT: accepted - the wait is real and correctly recorded; the single-issue/single-wake invariant held. Three known defects reproduced and cross-linked below.

DIRECT OBSERVATIONS
- Wait: kind=game-dll-build, stage=game_build, elapsed=60.855s, budget=60.0s, source_generation=163, request_ids=[build-request-3a44e613ef88]. 60.855s is the first 1s sample at/after the 60s threshold (check_wait_budget dev-loop.py:3862-3923, cadence dev-loop.py:3865), so the 0.855s overage is sampling granularity, not a stall.
- Underlying attempt: game-dll-20261203T201554145956Z-e5653c, started 20:15:54.146Z, completed 20:33:57.094Z, total 1082.949s, success=false, failed_phase=attempt_timeout, worker_error 'whole DLL build attempt exceeded 1080s during worker' (.dev/build-timings/game-dll-20261203T201554145956Z-e5653c.json). This was NOT a 61s build: it ran the full 1080s worker timeout and never published generation 994. The 60s wait was a legitimate early warning of a genuinely failed build.
- Root cause - host resource starvation: peak host CPU 100%, mean 83.15%; minimum available memory 25.4 MB (26,673,152 B); memory_aware_jobs collapsed worker capacity 9 -> 1; per-TU queue_wait max 1039.576s / mean 721.775s; individual TUs took 472-503s. Journal TU rows for e5653c (logs/2026-12-03/20261203_193622_01/dev-loop/events.jsonl) confirm real compile progress at ~450-530s queue waits, i.e. starved, not hung.
- Proof events present and correctly attributed: logs/2026-12-03/20261203_193622_01/dev-loop/events.jsonl line 708 dev-loop.wait.reviewer-wake (20:17:10.287Z, embeds wake-2eecb64e106c) and line 709 dev-loop.wait.over_budget (20:17:10.288Z, created=true). Unlike the inter-run-gap journal-loss occurrences, both rows exist.
- Wake dispatch for wake-2eecb64e106c: queued 20:16:55.439Z (.dev/agent-wake/events.jsonl line 5500); codex claimed/launched 20:17:10.069/20:17:10.145Z (pid 24312); wake.retry -> opencode 20:21:11.113Z; opencode claimed/launched 20:37:38.172/20:37:38.244Z (pid 27248). Queue-to-final-launch = 1242.805s (~20m43s) with 2 wake.launched for one wait_id.

REPRODUCED KNOWN DEFECTS (cross-linked, no duplicate issue filed)
1. Stale wait identity (issue-9a4503f6ed68): evidence.generation=993 is the last published generation while the in-flight attempt was generation 994; evidence.build_id=2026-12-02T11:50:21.385428Z is the stale latest_successful_build_id. Only source_generation=163 is current. build_attempt_id appears only inside the reason fragment, not as a first-class field, and related_build/related_run are empty.
2. Truncated reason (issue-6e08d89b55e3): evidence.reason is still a mid-JSON tail beginning at 837 then build_attempt_id through record_overhead_ms, not a readable stage summary. Same root: game_build_detail = line.rstrip()[-240:] copied verbatim.
3. Late + duplicate wake dispatch (issue-84c584957e65): 1242.805s queue-to-final-launch and two launches for one wake_id, above the <=5 min target (exactly-once queue held; one-launch target did not).

PROOF EXPECTATION: met for this occurrence (dev-loop over_budget + reviewer-wake events + issue record + exactly one wake request). The defects above are telemetry/dispatch quality, not evidence of a false-positive wait.

NEXT STEP: no code change claimed here. The material build-friction cause is host memory/CPU saturation (25 MB free, capacity 9->1) that drives 1080s attempt timeouts; that belongs with the resource-pressure owners, not this per-occurrence wait issue. The stale-identity, truncated-reason, and late-dispatch fixes remain on their existing aggregate issues.

## Agent suggestion

### 2026-12-03T23:46:39.014Z — npc-tuning-proof

Build timeout evidence 2026-12-03 23:24Z: attempt game-dll-20261203T232456303034Z-e250cd exceeded the 1080 s whole-DLL attempt budget and published nothing.

- The trigger was one header edit (`src/npc/npc-technique-tuning.h`) with 95 dependents invalidated (`dependency newer than object`), 99 estimated by dependency_graph.
- 53 TUs finished `compiled`, 2 started and were cut off, ~40 never started. `npc.cpp` 115.6 s, `npc-behavior.cpp` 103.0 s. No compiler error.
- Host was saturated: mean CPU 97.8%, peak 100%, min free RAM 237 MB, worker capacity oscillating 1↔2. Average per-TU queue wait 380.7 s, peak 812.1 s.
- Mitigation applied: reverted the header/parser change, kept the behavior in config (`ultra_elite rocket_jump.min_health = 65`) and `npc.cpp` only. Set the content-identical header/source mtimes older than the object cache to avoid a false 95-TU invalidation, recorded in note 5805d4e73186.
- Follow-up: the build request timeout should scale with measured queue wait or invalidated-TU count, or reject a 95-TU rebuild when the host is already saturated.

## Agent suggestion

### 2026-12-03T23:51:23.873Z — npc-tuning-proof

Retry succeeded 2026-12-04 00:00Z: build-request-34d3a055e26c published generation 1014 in 162.2 s (expected 300 s, -137.7 s under). The header fanout did not rebuild (94 dependants measured, 0 invalidated); the one changed NPC source npc.cpp compiled in 56.5 s. Two leftover network TUs from the timed-out attempt also compiled (multiplayer-interpolation 40.4 s, confirmed-damage-presentation 28.5 s), so compile count was 4, not 1. The mtime rollback for the content-identical header/source is recorded in note 5805d4e73186.
