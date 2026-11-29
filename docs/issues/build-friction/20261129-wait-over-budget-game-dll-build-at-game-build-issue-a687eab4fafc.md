# issue-a687eab4fafc: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (pass)

### 2026-11-29T04:45:39.652Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Build-wait review — build-wait-reviewer, wake-3cc843000007 (confidence 0.9).

RECORD COMPLETE: wait_id=game-dll-build:2026-11-29T04:30:29.913Z; stage=game_build; elapsed=67.087s (budget 60.0); request_ids=["2026-11-29T04:30:20.841Z-970e15f8:mode3:game"]; reproduction, expected behavior, acceptance, paths, proof expectation all present; issue readiness missing=[].

REVIEWER WAKE (acceptance item): queued exactly once. .dev/agent-wake/events.jsonl: wake.queued wake-3cc843000007 at 04:31:38.321Z; wake.claimed adapter=codex 04:31:40.734Z; wake.launched pid=21368 04:31:40.790Z. The codex adapter exited without completing; wake.retry switched to opencode 04:36:33.408Z (~4m53s gap) and this session launched as opencode pid 27372 at 04:39:12.310Z. The fallback retry is legitimate resilience, so "queued exactly once" holds; the ~5 min adapter gap is a separate wake-reliability friction, not a duplicate wake.

ACTUAL WAITED-ON BUILD (ground truth .dev/build-timings/game-dll-20261129T043030143151Z-e1be59.json): attempt e1be59, generation 880, success=true, completed 04:32:21.177Z. total_seconds=111.032 (worker_total 88.875); compile 77.265s, link 3.937s, object_scan 3.578s, publish 0.516s; compiled=5, skipped=650, jobs=3. Slowest TUs: src/vehicles/vehicle-system.cpp 43.387s, src/terminal/weapon-commands.cpp 33.302s, src/entities/player-animation.cpp 32.679s, src/entities/animation-procedural-solver.cpp 16.416s. Phase wall: changed_source_preflight 43.453s, compile 33.828s, link 5.391s.

WHY IT CROSSED 60s (direct observation): changed_source_preflight consumed 43.4s before compile began, then 5 TUs compiled. Only 1 of 5 was the intended changed source (src/vehicles/vehicle-system.cpp). The other 4 were the generated module-identity-provider plus 3 cache invalidations: animation-procedural-solver.cpp and player-animation.cpp for "missing or invalid dependency file", and weapon-commands.cpp for "dependency newer than object: src/entities/animation-procedural-solver.h". changed_paths=[vehicle-system.cpp], headers=[], so the delay was preflight plus dependency-file cache invalidation, not header fanout.

BUILD-vs-WAIT BUDGET INCONSISTENCY: the build-note declared expected_seconds=120 and the postmortem shows overrun_seconds=-8.968 (class "under"); the build met its own declared expectation yet still produced a wait-friction issue because the wait budget is a flat 60s. The same run 20261129_005539 produced 11 distinct game-dll-build/game_build waits over 60s (01:01:59, 01:15:53, 02:38:10, 02:57:10, 03:21:00, 03:35:51, 03:59:49, 04:04:39, 04:14:36, 04:30:29, 04:34:53). Each distinct wait_id maps to a distinct issue by design (build_friction._wait_issue keys on wait_id); no duplicate issue filed here.

KNOWN RECORD DEFECTS (already tracked, no duplicate filed):
1) evidence.reason is a mid-JSON tail: "64407.0,\"build_attempt_id\":\"game-dll-20261129T043030143151Z-e1be59\",...". It is the last 240 chars of the seq-652 [GAME_FILE] module-identity-provider row at 04:31:34.748Z, set by dev-loop.py:3130 detail=line.rstrip()[-240:], assigned :3160, read :3912. Tracked in issue-6e08d89b55e3; occurrence appended there.
2) Stale identity: evidence.build_id=2026-11-29T00:39:01.809092Z (EXE artifact via self.latest_build) and generation=879 (last publish) while the in-flight attempt was generation 880. Same tech-debt thread.

RESOURCE EVIDENCE (direct vs inference): sidecar .dev/build-timings/game-dll-20261129T043030143151Z-e1be59.resource.json status=captured, 89x1s samples, mean host CPU 77.647%, peak 100%, min available memory 58,621,952 B (55.9 MiB). gap_key build-resource-sampling:game-dll-20261129T043030143151Z-e1be59 is missing matched_prebuild_resource_baseline, host_commit_charge_and_limit, and journal_aligned_live_mode_workload_and_frame_tick_metrics. Because there is no matched pre-build baseline, I do NOT claim host pressure caused the >60s wait; the peak/min values are correlation-only. Gap appended to issue-b9edd402e658.

NEXT DISCRIMINATING CHECK: (a) why changed_source_preflight took 43.4s for one changed .cpp (issue-136d4553ff92); (b) why two TUs reported "missing or invalid dependency file" and one a newer header dependency when changed_headers=[] — a cache-dependency freshness inconsistency worth comparing against issue-c89d18d3b52b and issue-4ad4db42be02; (c) whether the wait budget should key on the attempt build-note expected_seconds (120s here) rather than a flat 60s. No source change made; reason/identity fixes remain owned by issue-6e08d89b55e3; preflight/cache follow-ups cross-linked.
