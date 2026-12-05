# issue-4b88c88eba3a: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-expected-long-build)

### 2026-12-04T04:10:45.272Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Review of over-budget wait game-dll-build:2026-12-04T03:28:51.341Z (attempt game-dll-20261204T032851426666Z-452936). Confirmed expected-long-build, not a stalled or duplicate wait. Journal logs/2026-12-04/20261204_030120/dev-loop/events.jsonl: dev-loop.wait.over_budget line 105 at 2026-12-04T03:29:54.670Z created=true for issue-4b88c88eba3a; dev-loop.wait.reviewer-wake line 104 at 03:29:54.669Z queued=true adapter=codex; game-build.result line 108 at 03:32:03.152Z status=ok generation 1019, worker total 190.647s; game-generation.ready line 109 at 03:32:06.215Z duration 193.922s. Build timings .dev/build-timings/game-dll-20261204T032851426666Z-452936.json: started 03:28:51.426Z, completed 03:32:05.260Z, total 193.833s, compile 95.74s, link 27.85s, object_scan 44.546s, jobs=1; slowest TU src/npc/recast-navigation.cpp 90.193s; postmortem budget 180s over by 13.833s; resource mean host CPU 91.07 percent, peak 99.87 percent, min free memory 514.9 MB. The 60s threshold fired while the build was genuinely compiling. Issue fields: wait_id, stage game_build, elapsed 60.864s, budget 60.0s, request_ids [build-request-15944b12b628], evidence present; reason is a readable [GAME BUILD] summary, so the truncated-reason defect issue-6e08d89b55e3 does NOT recur here. Gaps: evidence.build_id is the stale latest_successful_build_id 2026-12-03T23:03:43.407242Z and generation is null; the in-flight attempt id and generation 1019 are not carried (stale-identity occurrence recorded on issue-6e08d89b55e3). Reviewer wake: exactly one wake.queued for wake-eefbfe48c310 at 03:29:53.284Z, but two wake.launched events: codex pid 28176 at 03:29:54.628Z then wake.retry at 03:46:07.967Z (previous adapter process exited) and opencode pid 27992 at 04:03:55.337Z; queue-to-final-launch 2042.05s (~34m02s) vs the <=300s target. Exactly-once queue held, one-launch target did not; occurrence recorded on issue-84c584957e65. No duplicate wait issue exists for this wait_id. No source fix claimed; the dispatch and stale-identity fixes belong to their existing tracking issues.

## Context

### 2026-12-04T04:13:11.969Z — build-wait-reviewer

related_build: game-dll-20261204T032851426666Z-452936
related_run: 20261204_030120
