# issue-a9b80334b9e4: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Agent suggestion

### 2026-12-05T16:47:18.071Z — juggernaut-horde-performance

Resource observation for wait `game-dll-build:2026-12-05T16:39:50.310Z` / request `build-request-dee291640040`, attempt `game-dll-20261205T163950510825Z-b9519e`, generation 1045. Direct host samples during compilation: 2026-12-05 16:44:49.392–16:44:53.249 UTC (3.86 s), 12 logical CPUs, total CPU samples 98.1% and 85.0%, free RAM 768 MB at sample end; a cc1plus.exe compiler process PID 4488 used 713.7 MB working set. The dev-loop build worker was PID 25484 running `devscripts/game_build_worker.py`; observer at 16:42:06Z reported 98.2% host CPU, 1.5 GB free RAM, and worker capacity reduced to one. No other build attempt was active. Directly observed runtime competitor was visible dev-loop run `20261205_162814`: client PID 28944 and authoritative server PID 22420, exact live journal mode Vehicle Arena - Rocket League Free Play / `vehicle_freeplay`, map `rl_arena`, zero NPCs; client event at 16:45:24.214Z recorded 175.83 FPS, 144 Hz display, focus=0 (frame cap was not present in the old event); server event at 16:46:00.797Z recorded 60.039 Hz, 61 ticks, zero dropped steps. Journals: `logs/2026-12-05/20261205_162814/client-01/events.jsonl` and `logs/2026-12-05/20261205_162814/server-01/events.jsonl`; run manifest pins old EXE SHA `a1d0757fd664182576b6f7b6f3b15949f7200247c297084e1b07aeb18cab016a` and DLL generation 1044. Follow-up direct sample at 16:46:40.966–16:46:43.667Z had CPU 35.7%/30.3% and free RAM 2.89 GB; server PID 22420 was 10.9%/9.3% of one logical CPU (0.91%/0.78% of 12-core machine capacity). This indicates temporary resource pressure during the build and then recovery; the attribution of all host CPU to the build or this visible pair is unknown. Build remains the only active build; do not start another. Candidate Horde runtime is NOT TESTED by this unrelated Vehicle Freeplay run.

## Agent suggestion

### 2026-12-05T16:53:55.442Z — juggernaut-horde-performance

Build postmortem for request `build-request-dee291640040`, attempt `game-dll-20261205T163950510825Z-b9519e`, generation 1045 is terminal SUCCESS (exit 0, zero compile errors; revision `55b8546d1430e18a8dcae61bd626eb736a26da435759d1eebce83db78243746`). The measured largest compile was `src/mapeditor/map-editor.cpp` at 101.237 s; total compile 218.828 s, six translation units compiled / 724 skipped, object scan 47.407 s, link 7.422 s, total worker 280.781 s / attempt 334.532 s. Resource summary reports mean host CPU 92.507%, peak 100%, minimum available RAM 446 MB; jobs=2. Suggestion from the build report: investigate compile cost and object scan/cache freshness; the batch also experienced worker reduction to one and 84.5 s maximum TU queue wait. This is recorded as build friction, not as the cause of the Horde runtime failure. I will use the published generation 1045 for the planned pinned visible diagnostic and avoid another DLL request until a new source change is justified; this reuses the cache and avoids repeating the measured compile. Link to Horde diagnosis issue `issue-8bfc1ca56222` and existing build-stage investigation `issue-136d4553ff92`. Full summary/postmortem: `.dev/build-timings/game-dll-20261205T163950510825Z-b9519e.json`; resource samples: `.dev/build-timings/game-dll-20261205T163950510825Z-b9519e.resource.jsonl`.

## Agent suggestion

### 2026-12-05T16:55:58.548Z — juggernaut-horde-performance

Coordination brain_check recorded `build-resource-sampling:game-dll-20261205T163950510825Z-b9519e` as a completed sampling gap for this attempt. The missing fields are `matched_prebuild_resource_baseline`, `host_commit_charge_and_limit`, and `client_mode_independent_confirmation`; resource artifact is `.dev/build-timings/game-dll-20261205T163950510825Z-b9519e.resource.json`. Runtime alignment did directly observe server mode `vehicle_freeplay` from the paired server journal, run `20261205_162814`, but the independent client-mode status was stale/unreported and `mode_match=false`. We have direct time-aligned snapshots during the compile, but no matched prebuild baseline or host commit-charge/limit; pressure-to-build causality remains unknown. Gap is logged once here for responsible agent juggernaut-horde-performance.

## Review (true-positive-progressing-build; wait-record-identity-stale; reviewer-wake-delivered-late; duplicate-class-tracked-elsewhere)

### 2026-12-05T17:18:09.614Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Independent bounded review of wait over-budget issue-a9b80334b9e4 (build-wait-reviewer, read-only; no source edited, no build/run started, no fix claimed, no proof recorded).

ISSUE COMPLETENESS
issue readiness reports ready=true, score 10, missing=[]; reproduction, expected_behavior, acceptance, paths, proof_expectation, risk, human_quote and evidence are all present and adequate. No field needed completion. This review adds evidence only; the per-wait record is the issue itself.

WAIT FACTS (this occurrence)
wait_id game-dll-build:2026-12-05T16:39:50.310Z; kind game-dll-build; stage game_build; elapsed 60.801s vs budget 60.0s; request build-request-dee291640040; issue created 16:40:52.155Z. Dev-loop journal: logs/2026-12-05/20261205_162814/dev-loop/events.jsonl lines 51-52 (dev-loop.wait.over_budget created=true, dev-loop.wait.reviewer-wake queued=true).

IN-FLIGHT BUILD IDENTITY (corrected; evidence fields stale)
Waited-on attempt is game-dll-20261205T163950510825Z-b9519e -> generation 1045, revision 55b8546d1430e18a8dcae61bd626eb736a26da435759d1eebce83db78243746d, SUCCESS, published 16:45:24.976Z (events.jsonl line 60). The wait record evidence.build_id=2026-12-04T23:02:41.343781Z is the prior EXE artifact and evidence.generation=1044 is the prior published DLL, not the in-flight 1045 - the known identity lag in check_wait_budget (self.latest_build / self.game_build_generation set on completion) tracked on issue-7d3dcfd7433b. The reason field was readable this time (reason carried the [GAME BUILD] revision banner with sources=729 jobs=2 cache=...7c60d17ffcf193fb seeded=0 policy=auto); the older JSON-tail corruption did not reproduce.

TRUE POSITIVE, NOT A STALL
Attempt completed with no_op=false. Measured: total 334.579s, worker 280.781s, compile 218.828s (6 compiled / 724 skipped of 729), object scan 47.407s, link 7.422s, publish 0.703s, validation 3.031s, queue_wait_max 84.547s. Slowest TUs: src/mapeditor/map-editor.cpp 101.237s, src/luau/luau-code-editor.cpp 38.95s, module-identity-provider 31.675s, src/mapeditor/map-editor-projects.cpp 18.694s, src/perf/perf.cpp 17.976s. Postmortem expected_seconds=45.0, overrun 289.532s, class over-5x. Because a single changed TU (map-editor.cpp, 101s) and total compile (218.8s) both far exceed the flat 60s WAIT_ISSUE_SECONDS, the wait crossing is deterministic for this workload, not evidence of a stuck worker.

RESOURCES (correlation only)
Mean host CPU 92.51 percent, peak 100 percent, minimum available memory 446 MB. Worker capacity reduced 2 to 1 at 16:41:33.594Z (reason host_saturated_aggressive_jobs); available RAM fell to ~446 MB mid-compile. Direct time-aligned samples and the visible vehicle_freeplay pair are recorded in the two sibling suggestions above; this is context, not a proven cause of the crossing.

REVIEWER WAKE (exactly once, but delivered late)
Exactly one wake.queued for this wait: wake-892a8f9faeb4 at 16:40:55.418Z (.dev/agent-wake/events.jsonl lines 6027-6035). codex claimed/launched 16:41:07.835Z/16:41:07.918Z but did not deliver a session; the scheduler retried to opencode at 17:13:16.798Z and opencode claimed/launched 17:13:18.439Z/17:13:18.496Z (this review session). Queue-to-final-launch ~1943s (~32.4 min), reproducing the late-dispatch class tracked on issue-84c584957e65. Acceptance of one queued wake holds; delivery latency does not.

RECURRENCE (no duplicate issue created)
A second game-dll wait at 17:14:13.700Z (elapsed 60.052s, generation null, request build-request-9ddf7237be42) auto-created a separate issue-c32599df5cbd ~34 min after this one (events.jsonl lines 126-127). build_friction._wait_issue dedupes only on exact wait_id, so consecutive progressing waits each produce one high-priority issue - the duplicate-volume behavior already tracked on umbrella issue-7d3dcfd7433b. Recorded here as an occurrence, not a new issue.

ARTIFACTS
.dev/build-timings/game-dll-20261205T163950510825Z-b9519e.json (+ .resource.json, .jsonl); logs/2026-12-05/20261205_162814/dev-loop/events.jsonl lines 39/51/52/60/126/127; .dev/agent-wake/events.jsonl lines 6027-6035.

NEXT OWNER ASKS (unchanged; not claimed here): (1) record the in-flight attempt id + target generation + run_id in the wait record instead of self.latest_build/last-published generation (issues 7d3dcfd7433b / 6e08d89b55e3); (2) progress/stage-gated or p100-TU budget and dedupe by (kind, stage, active attempt) to stop one issue+wake per progressing wait (7d3dcfd7433b); (3) reliable adapter delivery so over-budget wakes are not delayed by a non-dispatching codex primary (84c584957e65).
