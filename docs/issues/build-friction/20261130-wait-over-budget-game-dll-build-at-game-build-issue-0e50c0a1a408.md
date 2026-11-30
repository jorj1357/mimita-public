# issue-0e50c0a1a408: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-real-build-over-budget-budget-too-low-and-dedup-unfixed)

### 2026-11-30T05:47:46.601Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Bounded independent review by build-wait-reviewer (wake-f5340c80d280) at 2026-11-30T05:5xZ. Read-only: no source edit, no build/test started or claimed by this agent, no fix or closure claimed.

ACCEPTANCE / PROOF-EXPECTATION CHECK (observability/friction record, not a behavior claim)
- wait_id game-dll-build:2026-11-30T05:28:40.311Z, stage game_build, budget 60.0s, elapsed 60.866s all present in the issue evidence.
- request_ids [build-request-044b26bcb7f9] present; no run id (none was running). build_id present but see observability gap below.
- Wake exactly-once: .dev/agent-wake/events.jsonl has ONE wake.queued for wake-f5340c80d280 (05:29:41.622Z). The later codex->opencode "wake.retry" (05:31:43Z) and re-claim (05:40:57Z) are the same wake id, not a second queue. Acceptance satisfied.
- readiness ready=true, missing=[]. reproduction/expected/acceptance/paths/proof-expectation are complete; nothing was missing to fill.

ROOT CAUSE - FIRST DIVERGENCE (this is a REAL build, not a no-op)
- The wait fired while the genuine attempt game-dll-20261130T052840387370Z-bbf0c1 was compiling. Sources: .dev/build-timings/game-dll-20261130T052840387370Z-bbf0c1.json and .jsonl.
- Attempt bbf0c1: generation 925, started 05:28:40.387Z, completed 05:30:05.444Z, success=true, total_seconds=85.057. compiled=3, compile_seconds=62.855, link_seconds=7.376.
- changed_paths: src/physics/physical-entity.cpp, src/vehicles/vehicle-test-driver.cpp. slowest_compiles: physical-entity.cpp 46.945s, vehicle-test-driver.cpp 15.085s.
- postmortem: peak_host_cpu_percent=100.0, mean=79.41, minimum_available_memory_mb=679.0, queue_wait_max=46.949s, queue_wait_mean=15.65s.
- The 60.866s wait is therefore correct: a two-TU rebuild legitimately took 85.06s; compile alone (62.9s, one TU 46.9s) already exceeds the 60s budget before link/publish.
- Distinct from issue-d220df93f7cb: that review proved a NO-OP performed the full manifest/source snapshot pipeline. Here the build did real compile+link work, so the no-op short-circuit recommendation does not apply to this occurrence.

RECURRENCE / DUPLICATE-NOISE EVIDENCE (the documented risk is now measured)
- Three near-identical issues were auto-created in an 11-minute window, one per build attempt (each attempt has a new started_utc -> new wait_id -> new issue, so per-wait_id dedup cannot coalesce them):
  * issue-0e50c0a1a408 wait 05:28:40.311Z, request build-request-044b26bcb7f9 -> attempt bbf0c1 gen 925, total 85.06s, min free mem 679MB.
  * issue-e6f6fd819ff3 wait 05:30:42.245Z, request build-request-572e17189c53 -> attempt a4b4bb gen 926, total 335.35s, compiled=19, compile 320.3s (headers weapon-pose.h, map-editor.h), min free mem 147MB (!).
  * issue-c8cf1f07407f wait 05:39:50.792Z, request build-request-f0ced823ec66 -> attempt d42eda, build.completed 05:45:20.760Z, elapsed 329.863s, exit_code 0.
- dev-loop --status during this window: lifecycle=game_building, "BUILD JOBS: 2 jobs cpu=93% ram_mb=1857.3 policy=auto host-saturated-aggressive-jobs". Concurrent builds/tests under host saturation are inflating compile time and memory pressure (min free 147MB on a4b4bb).
- This is the same class as issue-7d3dcfd7433b (whose 2026-11-29 review verdict is "wait-issue-dedup-unfixed") and the many in_review "Wait over budget: game-dll-build" issues. Recorded as an occurrence of the existing class; NO duplicate umbrella issue created.

OBSERVABILITY GAP (why a reviewer cannot identify the attempt from the issue alone)
- In dev-loop.py check_wait_budget() (game-dll-build branch, ~L3907-3923): "build_id" = self.latest_build (the published EXE build id 2026-11-29T23:30:59.272025Z, constant across all three issues), and "generation" = self.game_build_generation, which LAGS the in-flight attempt (0e50 records 924 while 925 was building) or is null (c8cf generation=None).
- Only wait_id/started_utc and request_ids actually link to the attempt. Suggest also recording the in-flight attempt id (e.g. game-dll-<ts>-<hash>/generation at fire time) in the wait evidence so reviewers do not have to grep .dev/build-timings.

RECOMMENDATIONS (owner build-coordinator / issue-7d3dcfd7433b; no fix claimed here)
1. The 60s WAIT_ISSUE_SECONDS budget is below the real p50/p95 of multi-TU DLL builds on this host (observed 85s, 335s, 330s). Either raise/scope the game-dll-build budget to a measured build SLO, or coalesce consecutive over-budget waits of the same kind into occurrences of one open class issue instead of one issue per attempt.
2. Record the in-flight attempt id/generation in wait evidence (see observability gap).
3. Address host saturation: avoid running two competing build jobs / concurrent test runs on the critical build path (peak CPU 100%, min free memory 147MB); this is the dominant inflator of compile time here.
4. Separately tracked: reviewer wake dispatch is delayed (~11 min queued->launched here) under issue-84c584957e65.

CONFIDENCE
- High: attempt identity/timings for bbf0c1, a4b4bb, d42eda; that the wait is a real over-budget compile, not a no-op; acceptance and exactly-once wake; the per-attempt issue multiplication and the build_id/generation lag.
- Medium: exact contribution of concurrent-job contention vs per-TU compile cost to the 60s crossing (resource sampling is host-level, no per-TU contention proof).
- No runtime/behavior proof applies to this friction record. No runtime was started or controlled by this review.
