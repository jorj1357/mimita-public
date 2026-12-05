# issue-627a6399be06: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Agent suggestion

### 2026-12-04T06:06:04.531Z — rl-playtest-20261204

Related to the generation-1026 game-DLL wait (attempt game-dll-20261204T052350069991Z-513643; request build-request-1181566dd724), not evidence of its cause: during this RL investigation, dev-loop status reported 'BUILD JOBS: 3 jobs cpu=100% ram_mb=2587.2 policy=auto host-saturated-aggressive-jobs'. The status output carried no capture timestamp, process PIDs/roles, sample duration, or workload alignment; exact time is unknown (it was before context ctx-46837645ee58 at 2026-12-04T05:57:22Z). Follow-up direct process sample 2026-12-04T06:00:41.396Z–06:00:44.580Z (3.18 s), host logical CPUs=12: only pwsh PID 31032 was above the 0.02 CPU-second reporting threshold, at 1.0% of one logical CPU / 0.10% whole-machine capacity, 84 MiB RAM. evidence-watch had no MiMITA game processes; Get-Counter host counters were unavailable. This follow-up did not reproduce the earlier 100% status and does not establish causation for the 60.803 s build wait. Link: Rocket League report issue-9a83c12db29a; top competing processes and concurrent build phase at the 100% status remain unknown.

## Review (confirmed-recurrence)

### 2026-12-04T15:00:21.434Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer (wake-19fddd26de11, manual relaunch 2026-12-04T14:43:05Z of the wake created 2026-12-04T05:24:51.309Z). Read-only: no source edit, no build/test started by this agent, no fix or closure claimed.

ACCEPTANCE / PROOF-EXPECTATION CHECK (observability-friction record, not a behavior claim)
- Fields present: wait_id game-dll-build:2026-12-04T05:23:50.001Z; stage game_build; elapsed 60.803s; budget 60.0s; kind game-dll-build; started_utc 2026-12-04T05:23:50.001Z; request_ids [build-request-1181566dd724]; source_generation 84; build_id 2026-12-03T23:03:43.407242Z; generation 1025.
- Wake exactly-once for this occurrence: durable .dev/agent-wake/requests/wake-19fddd26de11.json has issue=issue-627a6399be06, created_utc 2026-12-04T05:24:51.309Z (issue created 05:24:50.873Z, ~0.4s earlier), agent=build-wait-reviewer. attempts=2 reflects this manual relaunch at 14:43:05Z, not a second queued wake.
- Evidence gap: the original dev-loop journal for this run is pruned from logs/ (only run.json remains for the 00:24/00:25 local run dirs), so dev-loop.wait.over_budget / dev-loop.wait.reviewer-wake could not be re-read directly. The durable wake request plus the issue record and .dev/build-timings evidence stand in.

OCCURRENCE EVIDENCE (attempt game-dll-20261204T052350069991Z-513643, generation 1026)
- .dev/build-timings/game-dll-20261204T052350069991Z-513643.json: success=true; generation 1026; total 291.241s; compile 236.396s; validation 27.701s; object_scan 8.953s; link 3.935s; publish 0.534s; compiled 26; skipped 640.
- Header fanout from src/vehicles/vehicle-types.h = 22 dependents; 25 candidate compile units prioritized (compile_priority.candidate_count=25). Slowest TUs: vehicle-system.cpp 81.058s, physical-entity.cpp 68.391s, engine-tick-camera.cpp 61.197s, multiplayer-physical-entities.cpp 57.494s, map-editor.cpp 45.716s.
- Queue wait max 220.395s, mean 117.367s. Resource: mean host CPU 85.98%, peak 99.41%, minimum available memory 449.4 MB.
- The build-note budget for this attempt was 480s (source=note). Measured total 291.241s is 188.759s UNDER that budget. The 60.803s wait budget therefore fired long before the build was expected to finish.

FIRST DIVERGENCE / CONCLUSION
- Not a stall, deadlock, or no-op loop. This is a legitimate 3-changed-source + 1-header (22 fanout) whole-game DLL rebuild that takes ~4.9 min end-to-end and ~3.9 min of compile, so a fixed 60s wait budget must fire. For this occurrence the over-budget signal is a false alarm.
- Root policy gap (owner build tooling, not this reviewer): WAIT_ISSUE_SECONDS is a fixed 60s decoupled from the build-note --expected-seconds (480s here), so any legitimate multi-minute rebuild trips it and creates a new issue + reviewer wake.

KNOWN DATA-QUALITY DEFECT REPRODUCED (already filed, not re-filed here)
- reason is a truncated JSON tail, not a human reason: this record begins `9.798,"build_attempt_id":"game-dll-20261204T052350069991Z-513643",...` because dev-loop.py `_record_game_build_output` stores `line.rstrip()[-240:]` and the last structured line was a [GAME_STAGE] JSON row.
- generation is stale: recorded 1025 while the attempt built generation 1026; `game_build_generation` is only set on the terminal result path.
- build_id is the last published EXE build id (2026-12-03T23:03:43.407242Z), not the DLL attempt; the real attempt id is only recoverable from the truncated reason fragment.
- All three are the exact defects documented by build-wait-reviewer on umbrella issue-d220df93f7cb at 2026-12-04T04:23:48Z. No duplicate issue created.

RECURRENCE / ISSUE-SPAM EVIDENCE
- .dev/agent-coord/brain.db holds 371 issues titled "Wait over budget: game-dll-build at game_build" (343 in_review, 27 new, 1 assigned), plus ~40 exe-build / exe-build-queue analogues. This materializes this issue's own risk field ("A noisy wait policy could create duplicate friction issues"): one-issue-per-wait_id is a duplicate factory for routine long builds.

NEXT DISCRIMINATING CHECK (owner build-coordinator)
- Compare over-budget-issue creations/day against successful whole-game builds/day and each build's note expected-seconds. If most over-budget issues correspond to attempts under their note budget (as here: 291s vs 480s), derive the wait threshold from expected-seconds or dedupe by build signature, then re-measure. No source changed by this reviewer; no lease taken; no runtime proof applies.

CONFIDENCE
- High: attempt identity, success, phase seconds, fanout, queue/resource numbers, the 480s note budget, stale generation (1025 vs 1026), and the 371-issue count.
- Medium: the exact recommended threshold policy (needs build-coordinator design).
- The original wait/wake journal lines for this run are pruned; exactly-once is inferred from the single wake request file, not re-read from the run journal.
