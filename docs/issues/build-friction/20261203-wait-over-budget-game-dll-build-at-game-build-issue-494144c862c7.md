# issue-494144c862c7: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Context

### 2026-12-03T21:05:19.935Z — build-wait-reviewer

related_build: game-dll-20261203T203619387583Z-f311cf

## Review (confirmed-evidence-gaps)

### 2026-12-03T21:05:51.997Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Wait occurred and is genuine; evidence/identity fields are defective.

Reviewed issue-494144c862c7: wait_id game-dll-build:2026-12-03T20:36:19.379Z, kind game-dll-build, stage game_build, elapsed 60.368s, budget 60s, request build-request-c3baf72b1313. The waited-on attempt is game-dll-20261203T203619387583Z-f311cf (intended generation 996) per .dev/build-timings/game-dll-20261203T203619387583Z-f311cf.json: started 2026-12-03T20:36:19.387Z, completed 20:42:37.984Z, total 378.612s, compile 373.415s, compiled 80 / skipped 527 of 665 sources, jobs fell to 1, peak host CPU 100%, min free memory 179.1 MB, mean CPU 84.75%, max per-TU queue wait 321.292s. It failed at compile in src/network/server-gamemode.cpp:3378 (DisasterDefinition does not name a type). Real >60s build under memory starvation and a large header recompile, not a no-op, so the expected behavior (one visible issue + one automatic reviewer wake) is met.

Evidence-quality gaps (not fixed here; already owned):
1. evidence.reason is the last 240 chars of a [GAME_FILE] worker JSON row (starts 45357.181,...), not a readable stage. Root: dev-loop.py _record_game_build_output detail=line.rstrip()[-240:] copied by check_wait_budget reason=self.game_build_detail. Tracked in issue-6e08d89b55e3 (occurrence appended).
2. evidence.build_id=2026-12-02T11:50:21.385428Z is the last published EXE via self.latest_build, not the DLL attempt; evidence.generation=null though the attempt is gen 993. Also tracked in issue-6e08d89b55e3 (stale build-identity extension). The acceptance build/run IDs clause is only partially met; no run_id exists in retained journals for this wait.
3. The dev-loop.wait.over_budget and reviewer-wake runtime events for this exact wait were not found in retained logs/2026-12-03 run journals (unknown, not zero); the build-timings JSON is the durable record. Cf issue-0d975cbad110.

Wake: wake-acc7b82490a1 was queued exactly once at 2026-12-03T20:37:20.644Z. codex primary claimed/launched 20:37:38.274/.330 (pid 13300) then exited; wake.retry at 20:48:29.544 switched to opencode, which only claimed/launched 20:59:27.430/.472 (pid 23748). Wait-start to usable opencode about 23m08s; queue to usable about 22m07s, exceeding the <=5 min target. This is the same codex-primary-fails/fallback-late pattern as issue-84c584957e65 (occurrence appended), not a fresh duplicate-launch/idempotency defect.

No source fix claimed here. Recommend fixing reason/identity in issue-6e08d89b55e3 and wake dispatch in issue-84c584957e65 rather than this occurrence issue. State left in_review; no duplicate issue filed.
