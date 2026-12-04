# issue-2f0b0bc0859e: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed)

### 2026-12-03T21:59:16.688Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewed wait_id game-dll-build:2026-12-03T21:30:47.009Z. VERDICT: real wait, record complete, reviewer wake deduped to exactly once.

Direct evidence:
- The wait maps to build attempt game-dll-20261203T213047026620Z-6d0bb1 (generation 1004, revision e27d370c7194dfb80f4e230205fd07020c3f5534dfe0c47bda19431e9a4bba13, request build-request-6574bb61e546). .dev/build-timings/game-dll-20261203T213047026620Z-6d0bb1.json: started_utc 2026-12-03T21:30:47.026Z, completed_utc 2026-12-03T21:35:10.711Z, total_seconds 263.684. The 60.0s budget crossing at 21:31:47 (elapsed 60.506s) is therefore correct, not spurious.
- Acceptance is satisfied: the issue carries wait_id, stage=game_build, reason, elapsed=60.506s, build_id 2026-12-03T21:14:40.778409Z (pinned EXE artifact; .dev/builds/2026-12-03T21-14-40.778409Z/build-identity.json, executable mimita.exe), request_ids [build-request-6574bb61e546], and the full evidence JSON.
- Reviewer wake exactly-once: only .dev/agent-wake/requests/wake-cb8a1bcbf9ff.json references this issue (agent build-wait-reviewer, created 2026-12-03T21:31:48.974Z, ~1.3s after coord.issue.opened seq 33493 at 21:31:47.699Z). A recursive search of docs/issues found no duplicate issue for this wait_id.

Cause (direct evidence, not inference): the build was compile-dominated, 234.3s of the 263.7s total. src/network/server-npcs.cpp compiled in 148.4s and the module identity provider in 85.2s; 7 jobs ran on a saturated host (postmortem: peak host CPU 100.0%, minimum free RAM 1261 MB). That is build latency/resource pressure already owned by the C++ edit-to-live latency and host-resource issues, so this build-friction issue needs no source fix. No occurrence was added because this wait_id/stage has not recurred.

Unknowns: per-attempt worker-capacity samples were not cross-checked against concurrent run mode/workload, and runtime_alignment in the resource summary was 'unavailable'. Confidence is high for wait validity and wake dedupe, medium for attributing the delay solely to compile+host saturation.
